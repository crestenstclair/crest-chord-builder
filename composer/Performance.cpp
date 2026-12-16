#include "Performance.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

namespace crest::composer {
namespace {

using Bytes = std::vector<std::uint8_t>;
constexpr int maxSketchTicks = 16384 * performancePPQ;
constexpr int maxSourceTick = 0x0fffffff; // maximum four-byte SMF delta
constexpr std::size_t maxRenderNotes = 262144, maxTemplateNotes = 65536;

void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

void checkClock(double bpm, int beatsPerBar) {
    require(std::isfinite(bpm) && bpm >= 4 && bpm <= 1000, "Tempo must be 4 to 1000 BPM");
    timeSignature(beatsPerBar);
}

enum class VoicingOrder { LowToHigh, AsPlayed, FixedKeys };

std::vector<int> checkedVoicing(const std::vector<int>& pitches, VoicingOrder order) {
    require(pitches.size() <= 128, "Too many voices in a slot");
    for (int p : pitches) require(p >= 0 && p < 128, "Pitches must be MIDI numbers");
    if (order != VoicingOrder::LowToHigh) return pitches;
    auto voices = pitches;
    std::sort(voices.begin(), voices.end());
    voices.erase(std::unique(voices.begin(), voices.end()), voices.end());
    return voices;
}

struct SlotWindow {
    const std::vector<int>& voices;
    int start, end;
    std::vector<PerformanceNote>& notes;

    void play(int startTick, int endTick, int pitch, int velocity) const {
        if (startTick >= end) return;
        require(notes.size() < maxRenderNotes, "Performance exceeds the rendered note limit");
        notes.push_back({startTick, std::clamp(endTick, startTick + 1, end), pitch, velocity});
    }
};

bool byOnsetAndPitch(const PerformanceNote& a, const PerformanceNote& b) {
    return std::tie(a.startTick, a.pitch) < std::tie(b.startTick, b.pitch);
}

// Several mapped fingers can land on the same key. Simultaneous attacks fuse;
// a later attack releases the previous voice first, just as a keyboard would.
void reconcileKeys(std::vector<PerformanceNote>& notes) {
    std::sort(notes.begin(), notes.end(), byOnsetAndPitch);
    std::array<int, 128> last{};
    last.fill(-1);
    std::size_t count = 0;
    for (const auto note : notes) {
        int& index = last[note.pitch];
        if (index >= 0) {
            auto& prior = notes[static_cast<std::size_t>(index)];
            if (prior.startTick == note.startTick) {
                prior.endTick = std::max(prior.endTick, note.endTick);
                prior.velocity = std::max(prior.velocity, note.velocity);
                continue;
            }
            prior.endTick = std::min(prior.endTick, note.startTick);
        }
        index = static_cast<int>(count);
        notes[count++] = note;
    }
    notes.resize(count);
}

template <typename PlaySlot>
PerformanceRender renderSlots(const std::vector<PerformanceSlot>& slots, double bpm,
                              int beatsPerBar, VoicingOrder order, PlaySlot playSlot) {
    checkClock(bpm, beatsPerBar);
    PerformanceRender result{{}, 0, bpm, beatsPerBar, {}};
    double exactEnd = 0;
    int runStart = 0;
    for (std::size_t i = 0; i < slots.size(); ++i) {
        const auto& slot = slots[i];
        require(std::isfinite(slot.beats) && slot.beats > 0, "Slot length must be positive and finite");
        exactEnd += slot.beats * performancePPQ;
        require(exactEnd <= maxSketchTicks, "Sketch exceeds 16384 quarter notes");
        const int end = static_cast<int>(std::lround(exactEnd));
        require(end > result.totalTicks, "Slot length is shorter than the MIDI resolution");
        result.slotStarts.push_back(result.totalTicks);
        const auto voices = checkedVoicing(slot.pitches, order);
        // Consecutive chords form one uninterrupted window for recorded parts.
        // Keep the slot markers for the playhead without reattacking held notes.
        const bool continues = order == VoicingOrder::FixedKeys && i + 1 < slots.size() && !slots[i + 1].pitches.empty();
        if (voices.empty()) runStart = end;
        else if (!continues) {
            playSlot(SlotWindow{voices, runStart, end, result.notes});
            runStart = end;
        }
        result.totalTicks = end;
    }
    reconcileKeys(result.notes);
    return result;
}

enum Voice { bass, lower, middle, penultimate, top, chord, upperPair, edges, downstroke, upstroke, pause };
struct Gesture {
    double beat, gate; // quarter notes from local downbeat / held for
    Voice voice;
    int velocity;
};
using Score = std::vector<Gesture>;
using ScoreForBar = std::function<Score(int quarters, bool answer)>;

// Each score is a single local measure. The end-relative pickups below fall
// on beat 3 in a waltz and beat 4 in common time; they are never time-stretched.
Score felt(int meter, bool answer) {
    return {{0, meter - 0.35, bass, 79}, {0.16, 0.85, middle, 61},
            {0.37, meter - 1.0, top, answer ? 74 : 69}, {meter - 0.72, 0.45, lower, 60}};
}
Score bell(int meter, bool answer) {
    return {{0, 0.72, chord, 103}, {1.5, 0.19, upperPair, 67},
            {meter - 1.0, 0.64, edges, answer ? 97 : 92}, {meter - 0.25, 0.12, middle, 54}};
}
Score switchback(int meter, bool answer) {
    Score s;
    constexpr Voice path[] = {bass, lower, top, middle, lower, penultimate, top, middle};
    constexpr int accents[] = {91, 62, 76, 67, 84, 65, 79, 57};
    for (int i = 0; i < meter * 2; ++i) {
        const int step = i % std::size(path);
        const int voice = answer && step > 0 ? int(std::size(path)) - step : step;
        s.push_back({i * 0.5 + (i % 2 ? 0.035 : 0.0), i % 2 ? 0.34 : 0.46, path[voice], accents[step]});
    }
    return s;
}
Score rain(int meter, bool answer) {
    Score s;
    constexpr Voice descent[] = {top, middle, lower, penultimate, middle, bass};
    for (int i = 0; i < meter * 3; ++i)
        s.push_back({i / 3.0, i % 3 == 2 ? 0.24 : 0.61, descent[(i + (answer ? 3 : 0)) % 6],
                     87 - (i % 3) * 9 - i / 3});
    return s;
}
Score shutters(int meter, bool answer) {
    return {{0, 0.23, bass, 102}, {0.75, 0.14, upperPair, 75}, {1.5, 0.31, chord, 93},
            {meter - 0.75, 0.15, upperPair, 69}, {meter - 0.5, 0.21, edges, answer ? 99 : 85}};
}
Score afterbeat(int meter, bool) {
    Score s{{0, 0.71, bass, 92}};
    for (int beat = 0; beat < meter; ++beat)
        s.push_back({beat + 0.58, beat == meter - 1 ? 0.12 : 0.27, chord, beat % 2 ? 88 : 72});
    return s;
}
Score keel(int meter, bool answer) {
    return {{0, 1.36, bass, 101}, {1.5, 0.29, bass, 72},
            {meter - 1.0, 0.62, lower, 87}, {meter - 0.25, 0.17, answer ? lower : bass, 62}};
}
Score skyline(int meter, bool answer) {
    if (answer) return {{0, 0.86, penultimate, 81}, {1, 0.43, middle, 75},
                        {1.5, meter - 1.83, top, 93}};
    return {{0.5, 0.45, middle, 72}, {1, 0.73, penultimate, 84},
            {meter - 1.0, 0.47, top, 96}, {meter - 0.5, 0.32, penultimate, 76}};
}
Score dialogue(int meter, bool answer) {
    if (answer) return {{0, 0.75, top, 89}, {0.75, 0.19, penultimate, 73},
                        {1, meter - 1.38, edges, 85}};
    return {{0, meter - 0.64, bass, 81}, {0.5, 0.27, lower, 62}, {0.83, 0.48, middle, 75},
            {meter - 1.0, 0.71, top, 92}, {meter - 0.25, 0.17, penultimate, 66}};
}
Score reedBrush(int meter, bool answer) {
    return {{0, 1.31, downstroke, 91}, {1.5, 0.33, upstroke, 72},
            {meter - 1.0, 0.76, downstroke, answer ? 98 : 86},
            {meter - 0.5, 0.29, upstroke, 66}};
}
Score wideBrush(int meter, bool) {
    return {{0, 0.78, bass, 94}, {0.67, meter - 1.04, upstroke, 76},
            {meter - 0.67, 0.51, downstroke, 84}};
}

// Repeat a picking or comping figure to the bar line. Gate is measured in
// steps, so a value above one lets adjacent strings ring over each other.
ScoreForBar figure(int stepsPerQuarter, double gate, std::vector<Voice> call, std::vector<Voice> reply = {}) {
    return [=](int quarters, bool answer) {
        const auto& pattern = answer && !reply.empty() ? reply : call;
        Score result;
        for (int step = 0; step < quarters * stepsPerQuarter; ++step) {
            const auto voice = pattern[step % pattern.size()];
            if (voice == pause) continue;
            const int velocity = step == 0 ? 98 : step % stepsPerQuarter == 0 ? 86 : step % 2 ? 67 : 76;
            result.push_back({double(step) / stepsPerQuarter, gate / stepsPerQuarter, voice, velocity});
        }
        return result;
    };
}

struct Preset { PerformanceInfo info; ScoreForBar score; };
const std::vector<Preset>& presets() {
    static const std::vector<Preset> list{
        {{"block", "Chords", "Block chords"}, nullptr},
        {{"slow-felt", "Slow articulations", "Felt lantern"}, felt},
        {{"accent-bell", "Accents", "Bell and echo"}, bell},
        {{"arp-switchback", "Arpeggios", "Switchback eights"}, switchback},
        {{"arp-rain", "Arpeggios", "Triplet rain"}, rain},
        {{"rhythm-shutters", "Rhythms", "Shutter cuts"}, shutters},
        {{"rhythm-afterbeat", "Rhythms", "Late afterbeat"}, afterbeat},
        {{"bass-keel", "Basslines", "Keel steps"}, keel},
        {{"melody-skyline", "Melodies", "Skyline reply"}, skyline},
        {{"phrase-dialogue", "Phrases", "Window dialogue"}, dialogue},
        {{"strum-reed", "Strums", "Reed brush"}, reedBrush},
        {{"strum-wide", "Strums", "Thumb and fan"}, wideBrush},
        {{"chord-breathe", "Chords", "Breathing room"}, figure(2, 2.75, {chord,pause,pause,upperPair,pause,pause,edges,pause})},
        {{"chord-half", "Chords", "Half lights"}, figure(1, 1.82, {edges,pause,chord,pause}, {chord,pause,upperPair,pause})},
        {{"slow-veil", "Slow articulations", "Silk veil"}, figure(2, 6, {bass,lower,middle,top,pause,pause,pause,pause})},
        {{"slow-swell", "Slow articulations", "Tide swell"}, figure(2, 3.9, {bass,pause,upperPair,pause,lower,pause,top,pause})},
        {{"accent-clave", "Accents", "Three plus three"}, figure(2, .76, {chord,pause,pause,edges,pause,pause,upperPair,pause})},
        {{"accent-knock", "Accents", "Double knock"}, figure(4, .8, {edges,chord,pause,pause,pause,pause,upperPair,pause})},
        {{"arp-lift", "Arpeggios", "Ladder up"}, figure(2, 1.45, {bass,lower,penultimate,top})},
        {{"arp-orbit", "Arpeggios", "Orbit"}, figure(2, 1.9, {bass,middle,top,middle}, {bass,top,lower,top})},
        {{"arp-prism", "Arpeggios", "Prism"}, figure(4, 1.2, {bass,top,lower,top,middle,top,penultimate,lower})},
        {{"arp-current", "Arpeggios", "Undercurrent"}, figure(3, 2.3, {bass,middle,top,lower,top,middle})},
        {{"rhythm-islands", "Rhythms", "Islands"}, figure(4, 1.6, {bass,pause,pause,upperPair,pause,pause,chord,pause})},
        {{"rhythm-skip", "Rhythms", "Skipping stones"}, figure(3, .88, {chord,pause,upperPair,bass,pause,edges})},
        {{"rhythm-dub", "Rhythms", "Dub space"}, figure(2, .42, {pause,chord,pause,upperPair})},
        {{"rhythm-pocket", "Rhythms", "Pocket shuffle"}, figure(4, 1.1, {bass,pause,top,pause,chord,pause,pause,lower})},
        {{"bass-step", "Basslines", "Stepping out"}, figure(1, .82, {bass,lower,middle,lower}, {bass,lower,penultimate,middle})},
        {{"bass-pulse", "Basslines", "Running pulse"}, figure(2, .69, {bass,bass,bass,lower,bass,lower,bass,middle})},
        {{"bass-drag", "Basslines", "Long shadow"}, figure(3, 2.4, {bass,pause,pause,pause,pause,lower})},
        {{"melody-lark", "Melodies", "Lark"}, figure(2, 1.6, {middle,pause,top,penultimate,top,pause,pause,middle})},
        {{"melody-turn", "Melodies", "Turnaround"}, figure(3, 1.2, {top,penultimate,top,middle,pause,pause}, {lower,middle,top,penultimate,pause,pause})},
        {{"phrase-harbour", "Phrases", "Harbour call"}, figure(2, 1.8, {bass,pause,edges,pause,top,middle,pause,pause}, {upperPair,pause,lower,middle,bass,pause,pause,pause})},
        {{"phrase-trace", "Phrases", "Afterimage"}, figure(2, 1.35, {top,pause,middle,lower,edges,pause,pause,top}, {middle,top,pause,lower,chord,pause,pause,pause})},
        {{"strum-coast", "Strums", "Coast road"}, figure(2, 1.48, {downstroke,pause,downstroke,upstroke,pause,upstroke,downstroke,upstroke})},
        {{"strum-chop", "Strums", "Short chop"}, figure(4, .88, {pause,pause,upstroke,pause,downstroke,pause,pause,upstroke})},
        {{"strum-pendulum", "Strums", "Pendulum"}, figure(3, 1.9, {bass,pause,upstroke,downstroke,pause,upstroke})}};
    return list;
}

int beatTicks(double beat) { return static_cast<int>(std::lround(beat * performancePPQ)); }

bool usesVoice(Voice voice, int index, int count) {
    switch (voice) {
        case bass: return index == 0;
        case lower: return index == std::min(1, count - 1);
        case middle: return index == (count - 1) / 2;
        case penultimate: return index == std::max(0, count - 2);
        case top: return index == count - 1;
        case upperPair: return index >= count - 2;
        case edges: return index == 0 || index == count - 1;
        default: return true;
    }
}

void playGesture(const SlotWindow& slot, int downbeat, int barEnd, const Gesture& g) {
    const int count = static_cast<int>(slot.voices.size());
    const bool brushed = g.voice == downstroke || g.voice == upstroke;
    // Compact voicings speak string-by-string. Wide ones still fit the stroke.
    const int spread = std::min(68, (count - 1) * (g.voice == upstroke ? 9 : 15));
    const int onset = downbeat + beatTicks(g.beat);
    for (int i = 0; i < count; ++i) {
        if (!usesVoice(g.voice, i, count)) continue;
        const int finger = g.voice == upstroke ? count - 1 - i : i;
        const int delay = brushed ? spread * finger / std::max(1, count - 1) : 0;
        const int attenuation = brushed ? std::min(16, finger * 3) : 0;
        slot.play(onset + delay, std::min(barEnd, onset + beatTicks(g.gate)),
                  slot.voices[i], g.velocity - attenuation);
    }
}

void playPreset(const SlotWindow& slot, const ScoreForBar& score, int meter) {
    if (!score) {
        for (int pitch : slot.voices) slot.play(slot.start, slot.end, pitch, 88);
        return;
    }
    const int quarters = timeSignature(meter).quarters();
    const int barTicks = quarters * performancePPQ;
    const Score call = score(quarters, false), reply = score(quarters, true);
    auto playBar = [&](int tick, const Score& bar) {
        for (const auto& gesture : bar) playGesture(slot, tick, tick + barTicks, gesture);
    };
    for (int tick = slot.start; tick < slot.end; tick += barTicks)
        playBar(tick, (tick / barTicks) % 2 == 0 ? call : reply);
}

void checkSelector(const PerformanceTemplate& source) {
    if (source.mapping == TemplateMapping::Drums) {
        require(source.pitchCount == 128, "Expected raw drum keys");
        return;
    }
    if (source.mapping == TemplateMapping::Ranked) {
        require(source.sourcePitches.empty() && source.octaveDiff == -1, "Ranked MIDI cannot carry indexed mapping fields");
        return;
    }
    require(source.mapping == TemplateMapping::Performances || source.mapping == TemplateMapping::Rhythms,
            "Unknown template selector");
    require(source.octaveDiff >= -128 && source.octaveDiff <= 127, "Invalid selector octave difference");
    require(source.pitchCount <= 127 && source.sourcePitches.size() == static_cast<std::size_t>(source.pitchCount),
            "Invalid selector palette length");
    std::array<bool, 128> seen{};
    for (int p : source.sourcePitches) {
        require(p >= 0 && p < 128 && !seen[p], "Expected distinct MIDI keys in the selector palette");
        seen[p] = true;
    }
}

void checkTemplate(const PerformanceTemplate& source) {
    require(source.ticksPerQuarter > 0 && source.ticksPerQuarter <= 32767, "Invalid source PPQ");
    require(source.loopTicks > 0 && source.loopTicks <= maxSourceTick, "Invalid MIDI template length");
    require(source.pitchCount >= 1 && source.pitchCount <= 128, "Invalid template pitch count");
    checkSelector(source);
    require(!source.notes.empty() && source.notes.size() <= maxTemplateNotes, "Invalid template note count");
    for (const auto& note : source.notes) {
        bool validGate = note.endTick > note.startTick || (source.mapping != TemplateMapping::Ranked && note.endTick == note.startTick);
        require(note.startTick >= 0 && validGate && note.endTick <= source.loopTicks,
                "Invalid MIDI template note range");
        require(note.pitchRank >= 0 && note.pitchRank < source.pitchCount && note.velocity > 0 && note.velocity < 128,
                "Invalid MIDI template note");
    }
}

int mappedVoice(int rank, int pitchCount, int voiceCount) {
    if (pitchCount == 1) return 0;
    return ((rank * (voiceCount - 1)) * 2 + pitchCount - 1) / (2 * (pitchCount - 1));
}

// Entry i lists every destination for raw source index i. Rhythm extension
// can clone a hit; dropping a pitch leaves that entry empty without shifting
// the following indices. The lookup is built once per slot, never per tick.
using Targets = std::vector<std::vector<int>>;

void addShiftedPitch(std::vector<int>& targets, int pitch, int octaveDiff) {
    const auto shifted = static_cast<std::uint8_t>(pitch + 12 * (octaveDiff + 1));
    // The selector stores a byte. Crest's MIDI boundary cannot emit 128..255.
    if (shifted < 128) targets.push_back(shifted);
}

using OctaveGroups = std::vector<std::vector<int>>;

OctaveGroups sourceOctaves(const std::vector<int>& palette) {
    std::array<int, 12> byClass{};
    byClass.fill(-1);
    OctaveGroups groups;
    for (int pitch : palette) {
        int& group = byClass[pitch % 12];
        if (group < 0) {
            group = static_cast<int>(groups.size());
            groups.emplace_back();
        }
        groups[group].push_back((pitch - palette.front()) / 12); // signed truncation, also for unsorted sources
    }
    return groups;
}

void absorbOccurrences(std::vector<int>& octaves, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i) {
        if (octaves.back() <= 7) octaves.push_back(octaves.back() + 1);
        else if (octaves.front() >= -1) octaves.push_back(octaves.front() - 1);
    }
}

void fitGroups(OctaveGroups& groups, std::size_t voiceCount) {
    if (groups.size() <= voiceCount) return;
    if (voiceCount > 2) {
        for (std::size_t j = voiceCount; j < groups.size(); ++j)
            absorbOccurrences(groups[j % voiceCount], groups[j].size());
    }
    groups.resize(voiceCount);
}

std::vector<int> classesAsPlayed(const std::vector<int>& chord) {
    std::vector<int> classes;
    std::array<bool,12> seen{};
    for (int p : chord) {
        if (!seen[p % 12]) classes.push_back(p % 12);
        seen[p % 12] = true;
    }
    return classes;
}

void appendOctaves(std::vector<int>& generated, int basePitch, const std::vector<int>& octaves) {
    for (int octave : octaves) generated.push_back(static_cast<std::uint8_t>(basePitch + 12 * octave));
}

Targets performanceTargets(const PerformanceTemplate& source, const std::vector<int>& chord) {
    const auto classes = classesAsPlayed(chord);
    auto groups = sourceOctaves(source.sourcePitches);
    fitGroups(groups, classes.size());
    std::vector<int> generated;
    const int base = chord.front() / 12;
    int wrap = 0;
    for (std::size_t i = 0; i < groups.size(); ++i) {
        if (classes[i] < classes.front()) wrap = 1; // latched even if the next class is higher
        appendOctaves(generated, 12 * (base + wrap) + classes[i], groups[i]);
    }
    std::sort(generated.begin(), generated.end());
    Targets targets(source.pitchCount);
    for (std::size_t i = 0; i < generated.size(); ++i) addShiftedPitch(targets[i], generated[i], source.octaveDiff);
    return targets;
}

struct RhythmVoice { int sourcePitch, originalIndex; };

std::vector<RhythmVoice> rhythmVoices(const std::vector<int>& palette, std::size_t width) {
    std::array<bool,128> present{};
    std::vector<RhythmVoice> voices;
    for (int pitch : palette) {
        present[pitch] = true;
        voices.push_back({pitch, static_cast<int>(voices.size())});
    }
    if (voices.size() >= width) return voices; // ordinary lookup uses exact incoming order
    for (std::size_t i = 0; i < voices.size() && voices.size() < width; ++i) {
        const int next = voices[i].sourcePitch + 12;
        if (next >= 128 || present[next]) continue;
        present[next] = true;
        voices.push_back({next, voices[i].originalIndex}); // appended voices may themselves be extended
    }
    std::sort(voices.begin(), voices.end(), [](auto a, auto b) { return a.sourcePitch < b.sourcePitch; });
    return voices;
}

Targets pitchTargets(const PerformanceTemplate& source, const std::vector<int>& chord) {
    if (source.mapping == TemplateMapping::Performances) return performanceTargets(source, chord);
    Targets targets(source.pitchCount);
    if (source.mapping == TemplateMapping::Drums) {
        for (int key = 0; key < 128; ++key) targets[key].push_back(key);
    } else if (source.mapping == TemplateMapping::Rhythms) {
        const auto voices = rhythmVoices(source.sourcePitches, chord.size());
        for (std::size_t i = 0; i < std::min(voices.size(), chord.size()); ++i)
            addShiftedPitch(targets[voices[i].originalIndex], chord[i], source.octaveDiff);
    } else {
        for (int i = 0; i < source.pitchCount; ++i)
            targets[i].push_back(chord[mappedVoice(i, source.pitchCount, static_cast<int>(chord.size()))]);
    }
    return targets;
}

std::int64_t sourceToRenderTick(std::int64_t tick, int sourcePPQ) {
    return (tick * performancePPQ + sourcePPQ / 2) / sourcePPQ;
}

struct MappedHit { const TemplateNote& note; const std::vector<int>& pitches; };

std::vector<MappedHit> audibleHits(const PerformanceTemplate& source, const Targets& targets, int duration) {
    std::vector<MappedHit> hits;
    for (const auto& n : source.notes) {
        if (sourceToRenderTick(n.startTick, source.ticksPerQuarter) >= duration) break;
        if (n.endTick != n.startTick && !targets[n.pitchRank].empty()) hits.push_back({n, targets[n.pitchRank]});
    }
    return hits;
}

void strikeTargets(const SlotWindow& slot, const MappedHit& hit, int start, int end) {
    for (int pitch : hit.pitches) slot.play(start, end, pitch, hit.note.velocity);
}

void playLoop(const SlotWindow& slot, const std::vector<MappedHit>& hits, int ppq, int origin, std::int64_t sourceStart) {
    for (const auto& hit : hits) {
        const auto start = origin + sourceToRenderTick(sourceStart + hit.note.startTick, ppq);
        if (start >= slot.end) break;
        const auto end = origin + sourceToRenderTick(sourceStart + hit.note.endTick, ppq);
        if (start < slot.start && end <= slot.start) continue;
        strikeTargets(slot, hit, static_cast<int>(std::max<std::int64_t>(start, slot.start)),
                      static_cast<int>(std::min<std::int64_t>(end, slot.end)));
    }
}

void playTemplate(const SlotWindow& slot, const PerformanceTemplate& source) {
    // Phrases and drum grooves keep their place across chord changes and rests.
    const bool continuous = source.mapping == TemplateMapping::Performances || source.mapping == TemplateMapping::Drums;
    const int origin = continuous ? 0 : slot.start;
    const int duration = slot.end - origin;
    const auto targets = pitchTargets(source, slot.voices);
    const auto hits = audibleHits(source, targets, duration);
    if (hits.empty()) return;
    const auto elapsed = std::int64_t(slot.start - origin) * source.ticksPerQuarter / performancePPQ;
    for (auto start = elapsed / source.loopTicks * source.loopTicks;
         sourceToRenderTick(start, source.ticksPerQuarter) < duration; start += source.loopTicks)
        playLoop(slot, hits, source.ticksPerQuarter, origin, start);
}

} // namespace

const std::vector<PerformanceInfo>& performanceCatalog() {
    static const auto catalog = [] {
        std::vector<PerformanceInfo> result;
        for (const auto& preset : presets()) result.push_back(preset.info);
        return result;
    }();
    return catalog;
}

PerformanceRender renderPerformance(const std::vector<PerformanceSlot>& slots,
                                    const std::string& performanceId, double bpm, int beatsPerBar) {
    const auto& list = presets();
    auto entry = std::find_if(list.begin(), list.end(), [&](const auto& p) { return p.info.id == performanceId; });
    require(entry != list.end(), "Unknown performance ID");
    return renderSlots(slots, bpm, beatsPerBar, VoicingOrder::LowToHigh,
                       [&](const SlotWindow& slot) { playPreset(slot, entry->score, beatsPerBar); });
}

PerformanceRender renderPerformance(const std::vector<PerformanceSlot>& slots,
                                    const PerformanceTemplate& source, double bpm, int beatsPerBar) {
    checkTemplate(source);
    const auto order = source.mapping == TemplateMapping::Ranked ? VoicingOrder::LowToHigh : VoicingOrder::AsPlayed;
    const auto byStart = [](const auto& a, const auto& b) { return a.startTick < b.startTick; };
    if (!std::is_sorted(source.notes.begin(), source.notes.end(), byStart)) {
        auto sorted = source;
        std::sort(sorted.notes.begin(), sorted.notes.end(), byStart);
        return renderPerformance(slots, sorted, bpm, beatsPerBar);
    }
    auto clip = renderSlots(slots, bpm, beatsPerBar, order, [&](const SlotWindow& slot) { playTemplate(slot, source); });
    clip.drums = source.mapping == TemplateMapping::Drums;
    return clip;
}

namespace {

void putBigEndian(Bytes& bytes, std::uint32_t value, int width) {
    for (int shift = (width - 1) * 8; shift >= 0; shift -= 8)
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
}

void putDelta(Bytes& bytes, int ticks) {
    int shift = 0;
    while ((ticks >> shift) > 127) shift += 7;
    for (; shift >= 0; shift -= 7)
        bytes.push_back(static_cast<std::uint8_t>(((ticks >> shift) & 127) | (shift ? 128 : 0)));
}

struct MidiEdge { int tick, velocity, pitch; };

std::vector<MidiEdge> keyEdges(const PerformanceRender& render) {
    require(render.notes.size() <= maxRenderNotes, "Too many render notes");
    std::vector<MidiEdge> edges;
    edges.reserve(render.notes.size() * 2);
    for (const auto& n : render.notes) {
        require(n.startTick >= 0 && n.endTick <= render.totalTicks && n.startTick < n.endTick, "Invalid rendered note range");
        require(n.pitch >= 0 && n.pitch <= 127 && n.velocity > 0 && n.velocity <= 127, "Invalid rendered key or velocity");
        edges.push_back({n.startTick, n.velocity, n.pitch});
        edges.push_back({n.endTick, 0, n.pitch});
    }
    std::sort(edges.begin(), edges.end(), [](auto a, auto b) {
        // All note-offs before all attacks at a boundary, including same-key retriggers.
        return std::make_tuple(a.tick, a.velocity != 0, a.pitch) < std::make_tuple(b.tick, b.velocity != 0, b.pitch);
    });
    return edges;
}

Bytes encodeTrack(const PerformanceRender& render) {
    Bytes data{0, 0xff, 0x51, 3};
    putBigEndian(data, static_cast<std::uint32_t>(std::lround(60000000.0 / render.bpm)), 3);
    const auto signature = timeSignature(render.beatsPerBar);
    const bool compound = signature.denominator == 8;
    data.insert(data.end(), {0, 0xff, 0x58, 4, static_cast<std::uint8_t>(signature.numerator),
                             static_cast<std::uint8_t>(compound ? 3 : 2),
                             static_cast<std::uint8_t>(compound ? 36 : 24), 8});
    int cursor = 0;
    std::array<bool, 128> active{};
    for (const auto& e : keyEdges(render)) {
        const bool attack = e.velocity != 0;
        require(attack != active[e.pitch], "Overlapping same-key notes cannot be encoded on one channel");
        active[e.pitch] = attack;
        putDelta(data, e.tick - cursor);
        data.push_back((attack ? 0x90 : 0x80) | (render.drums ? 9 : 0));
        data.push_back(static_cast<std::uint8_t>(e.pitch));
        data.push_back(static_cast<std::uint8_t>(e.velocity));
        cursor = e.tick;
    }
    putDelta(data, render.totalTicks - cursor);
    data.insert(data.end(), {0xff, 0x2f, 0});
    return data;
}

// A cursor cannot read beyond its own chunk even if a corrupt delta, SysEx,
// or meta-event claims bytes from the following track.
class Reader {
public:
    explicit Reader(const Bytes& bytes) : bytes_(bytes), limit_(bytes.size()) {}
    bool empty() const { return pos_ == limit_; }
    std::size_t remaining() const { return limit_ - pos_; }
    bool consumePrefix(std::string_view prefix) {
        if (remaining() < prefix.size() || !std::equal(prefix.begin(), prefix.end(), bytes_.begin() + pos_)) return false;
        pos_ += prefix.size();
        return true;
    }
    std::uint8_t byte() {
        require(!empty(), "Truncated MIDI data");
        return bytes_[pos_++];
    }
    int dataByte() {
        int next = byte();
        require(next <= 127, "Invalid MIDI data byte");
        return next;
    }
    std::uint32_t bigEndian(int width) {
        std::uint32_t value = 0;
        for (int i = 0; i < width; ++i) value = (value << 8) | byte();
        return value;
    }
    int variableLength() {
        int value = 0;
        for (int i = 0; i < 4; ++i) {
            int next = byte();
            value = (value << 7) | (next & 127);
            if (!(next & 128)) return value;
        }
        throw std::invalid_argument("Invalid MIDI variable-length quantity");
    }
    void expectTag(const char* tag) {
        for (int i = 0; i < 4; ++i) require(byte() == tag[i], "Expected a standard MIDI file chunk");
    }
    Reader take(std::uint32_t length) {
        require(length <= limit_ - pos_, "Truncated MIDI chunk or payload");
        Reader part = *this;
        pos_ += length;
        part.limit_ = pos_;
        return part;
    }
private:
    const Bytes& bytes_;
    std::size_t pos_ = 0, limit_;
};

// The standard track stays independently playable. The indexed payload is
// authoritative for these families (the fallback track can contain 1-tick
// notes in place of zero gates and does not carry the raw palette order).
void readMapping(Reader payload, int tick, std::optional<PerformanceTemplate>& mapping) {
    if (!payload.consumePrefix("CRESTMAP1")) return; // unrelated sequencer metadata
    require(!mapping && tick == 0, "Expected exactly one CRESTMAP1 event at tick zero");
    PerformanceTemplate result;
    int family = payload.byte();
    require(family == 1 || family == 2, "Unknown CRESTMAP1 family");
    result.mapping = family == 1 ? TemplateMapping::Performances : TemplateMapping::Rhythms;
    int octaveByte = payload.byte();
    result.octaveDiff = octaveByte < 128 ? octaveByte : octaveByte - 256;
    result.pitchCount = payload.dataByte();
    require(result.pitchCount > 0, "CRESTMAP1 has an empty palette");
    for (int i = 0; i < result.pitchCount; ++i) result.sourcePitches.push_back(payload.dataByte());
    const auto count = payload.bigEndian(4);
    require(count > 0 && count <= maxTemplateNotes && payload.remaining() == count * 10,
            "Invalid CRESTMAP1 event count or payload length");
    result.notes.reserve(count);
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto start = payload.bigEndian(4), duration = payload.bigEndian(4);
        require(start <= maxSourceTick && duration <= maxSourceTick - start, "Invalid CRESTMAP1 event tick range");
        result.notes.push_back({static_cast<int>(start), static_cast<int>(start + duration), payload.dataByte(), payload.dataByte()});
    }
    mapping = std::move(result); // validate indices, velocity and ranges against EOT after reading the tracks
}

struct MidiSource {
    int ppq = 0, length = 0;
    std::vector<PerformanceNote> notes;
    std::optional<PerformanceTemplate> mapping;
    std::map<int, int> tempos; // tick -> microseconds per quarter
};

// Notes are paired within each track/channel. Matching repeated key attacks
// FIFO retains their individual durations until mapping resolves collisions.
class TrackReader {
public:
    TrackReader(Reader data, MidiSource& source, bool drums, bool band)
        : data_(data), source_(source), drums_(drums), band_(band) {}

    int parse() {
        while (!data_.empty()) {
            const int delta = data_.variableLength();
            require(delta <= maxSourceTick - tick_, "Template track is too long");
            tick_ += delta;
            int status = data_.byte();
            if (status == 0xff) {
                if (metaEvent()) return tick_;
            } else if (status == 0xf0 || status == 0xf7) {
                running_ = 0;
                data_.take(data_.variableLength());
            } else channelEvent(status);
        }
        throw std::invalid_argument("MIDI track is missing End of Track");
    }
private:
    Reader data_;
    MidiSource& source_;
    bool drums_, band_;
    std::map<int, std::deque<std::size_t>> held_;
    int tick_ = 0, running_ = 0;

    bool metaEvent() {
        running_ = 0;
        int type = data_.dataByte(), length = data_.variableLength();
        auto payload = data_.take(length);
        if (!drums_ && !band_ && type == 0x7f) readMapping(payload, tick_, source_.mapping);
        if (band_ && type == 0x51 && length == 3) {
            const int tempo = static_cast<int>(payload.bigEndian(3));
            if (tempo > 0) source_.tempos[tick_] = tempo;
        }
        if (type != 0x2f) return false;
        require(length == 0 && data_.empty(), "Malformed End of Track event");
        require(held_.empty(), "MIDI template contains notes without note-offs");
        return true;
    }
    void channelEvent(int first) {
        if (first >= 128) {
            require(first <= 0xef, "Unsupported MIDI system event");
            running_ = first;
            first = data_.dataByte();
        }
        require(running_ != 0, "MIDI running status has no preceding channel event");
        int type = running_ >> 4;
        if (type == 0xc || type == 0xd) return; // one data byte only
        int second = data_.dataByte();
        if ((!drums_ && (running_ & 15) == 9) || (type != 8 && type != 9)) return;
        int key = (running_ & 15) * 128 + first;
        if (type == 9 && second > 0) {
            require(source_.notes.size() < maxTemplateNotes, "MIDI template exceeds 65536 note attacks");
            held_[key].push_back(source_.notes.size());
            source_.notes.push_back({tick_, tick_, first, second});
        } else {
            const auto held = held_.find(key);
            if (held == held_.end()) return; // stray release before the clip's first attack
            source_.notes[held->second.front()].endTick = tick_;
            held->second.pop_front();
            if (held->second.empty()) held_.erase(held);
        }
    }
};

PerformanceTemplate rankTemplate(std::vector<PerformanceNote>& notes, int ppq, int length) {
    notes.erase(std::remove_if(notes.begin(), notes.end(), [](auto n) { return n.startTick == n.endTick; }), notes.end());
    require(!notes.empty(), "MIDI template has no pitched notes of positive duration");
    std::array<bool, 128> used{};
    for (const auto& n : notes) used[n.pitch] = true;
    std::array<int, 128> ranks{};
    int count = 0;
    for (int pitch = 0; pitch < 128; ++pitch) if (used[pitch]) ranks[pitch] = count++;
    std::sort(notes.begin(), notes.end(), byOnsetAndPitch);
    PerformanceTemplate result{ppq, length, count, {}};
    result.notes.reserve(notes.size());
    for (const auto& n : notes) result.notes.push_back({n.startTick, n.endTick, ranks[n.pitch], n.velocity});
    return result;
}

} // namespace

std::vector<std::uint8_t> performanceMidi(const PerformanceRender& render) {
    checkClock(render.bpm, render.beatsPerBar);
    require(render.totalTicks >= 0 && render.totalTicks <= maxSketchTicks, "Invalid rendered sketch length");
    const auto track = encodeTrack(render);
    Bytes bytes{'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1};
    putBigEndian(bytes, performancePPQ, 2);
    bytes.insert(bytes.end(), {'M', 'T', 'r', 'k'});
    putBigEndian(bytes, static_cast<std::uint32_t>(track.size()), 4);
    bytes.insert(bytes.end(), track.begin(), track.end());
    return bytes;
}

namespace {
MidiSource readMidi(const Bytes& bytes, bool drums, bool band) {
    require(bytes.size() <= 4 * 1024 * 1024, "MIDI template exceeds 4 MiB");
    Reader file(bytes);
    file.expectTag("MThd");
    auto header = file.take(file.bigEndian(4));
    auto format = header.bigEndian(2), tracks = header.bigEndian(2), ppq = header.bigEndian(2);
    require(format <= 1, "Template must be a type 0 or type 1 MIDI file");
    require(tracks >= 1 && tracks <= 64 && (format != 0 || tracks == 1), "Invalid MIDI track count (maximum 64)");
    require(ppq >= 1 && ppq <= 32767, "Template requires quarter-note time, not SMPTE");
    MidiSource source;
    source.ppq = static_cast<int>(ppq);
    for (unsigned i = 0; i < tracks; ++i) {
        file.expectTag("MTrk");
        TrackReader track(file.take(file.bigEndian(4)), source, drums, band);
        source.length = std::max(source.length, track.parse());
    }
    require(file.empty(), "Unexpected bytes after MIDI tracks");
    if (band) {
        auto& notes = source.notes;
        notes.erase(std::remove_if(notes.begin(), notes.end(), [](auto n) { return n.startTick == n.endTick; }), notes.end());
        require(!notes.empty(), "Band MIDI has no playable notes");
        std::sort(notes.begin(), notes.end(), byOnsetAndPitch);
    }
    return source;
}

// Preserve elapsed time through tempo changes (including the short pickup
// before the first downbeat) on the audition scheduler's single clock.
struct TempoSpan { int tick, tempo; double elapsed; };
std::vector<TempoSpan> tempoSpans(const MidiSource& source) {
    std::vector<TempoSpan> spans{{0, 500000, 0.}};
    for (const auto& [tick, tempo] : source.tempos) {
        const auto& prev = spans.back();
        const double elapsed = prev.elapsed + (tick - prev.tick) * double(prev.tempo) / source.ppq;
        spans.push_back({tick, tempo, elapsed});
    }
    return spans;
}

void playBandCycle(const SlotWindow& window, const MidiSource& source, std::int64_t offset) {
    for (const auto& note : source.notes) {
        const auto start = sourceToRenderTick(offset + note.startTick, source.ppq);
        if (start >= window.end) break;
        const auto end = sourceToRenderTick(offset + note.endTick, source.ppq);
        if (start < window.start && end <= window.start) continue;
        window.play(std::max(window.start, int(start)), int(std::min<std::int64_t>(end, window.end)), note.pitch, note.velocity);
    }
}
} // namespace

PerformanceRender previewBandMidi(const Bytes& bytes, bool drums) {
    auto source = readMidi(bytes, drums, true);
    const auto spans = tempoSpans(source);
    const auto tickAt = [&](int tick) {
        const auto& span = *std::prev(std::upper_bound(spans.begin(), spans.end(), tick,
            [](int t, const TempoSpan& s) { return t < s.tick; }));
        const double elapsed = span.elapsed + (tick - span.tick) * double(span.tempo) / source.ppq;
        const double ticks = elapsed * performancePPQ / spans.back().tempo;
        require(ticks <= maxSketchTicks, "Band preview is too long");
        return int(std::lround(ticks));
    };
    const int end = std::max(1, tickAt(source.length));
    for (auto& note : source.notes) {
        note.startTick = std::min(tickAt(note.startTick), end - 1);
        note.endTick = std::max(tickAt(note.endTick), note.startTick + 1);
    }
    return {std::move(source.notes), end, 60000000. / spans.back().tempo, 4, {0}, drums};
}

PerformanceRender renderBandMidi(const Bytes& bytes, bool drums, const std::vector<PerformanceSlot>& slots,
                                 double bpm, int meter) {
    const auto source = readMidi(bytes, drums, true);
    if (slots.empty()) {
        // No chord is needed to play or export the complete recording.
        checkClock(bpm, meter);
        const auto end = sourceToRenderTick(source.length, source.ppq);
        require(end > 0 && end <= maxSketchTicks, "Invalid band part length");
        PerformanceRender clip{{}, int(end), bpm, meter, {0}, drums};
        playBandCycle({{}, 0, clip.totalTicks, clip.notes}, source, 0);
        reconcileKeys(clip.notes);
        return clip;
    }
    const auto play = [&](const SlotWindow& window) {
        const auto elapsed = std::int64_t(window.start) * source.ppq / performancePPQ;
        for (auto offset = elapsed / source.length * source.length;
             sourceToRenderTick(offset, source.ppq) < window.end; offset += source.length)
            playBandCycle(window, source, offset);
    };
    auto clip = renderSlots(slots, bpm, meter, VoicingOrder::FixedKeys, play);
    clip.drums = drums;
    return clip;
}

PerformanceTemplate importPerformanceMidi(const std::vector<std::uint8_t>& bytes, bool drums) {
    auto source = readMidi(bytes, drums, false);
    if (drums) {
        PerformanceTemplate kit{source.ppq, source.length, 128, {}, TemplateMapping::Drums};
        for (auto n : source.notes)
            if (n.endTick > n.startTick) kit.notes.push_back({n.startTick, n.endTick, n.pitch, n.velocity});
        checkTemplate(kit);
        return kit;
    }
    if (source.mapping) {
        source.mapping->ticksPerQuarter = source.ppq;
        source.mapping->loopTicks = source.length;
        checkTemplate(*source.mapping);
        return std::move(*source.mapping);
    }
    return rankTemplate(source.notes, source.ppq, source.length);
}

} // namespace crest::composer
