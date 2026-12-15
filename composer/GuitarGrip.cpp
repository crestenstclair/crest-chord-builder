#include "GuitarGrip.h"
#include "VoicingTones.h"
#include <algorithm>
#include <bit>
#include <compare>

namespace crest::guitar {
bool validGrip(const Grip &grip) {
    return grip != silentGrip && std::ranges::all_of(grip, [](int f) { return f >= -1 && f <= lastFret; });
}
std::vector<int> soundingPitches(const Grip &grip) {
    std::vector<int> pitches;
    for (size_t i = 0; i < grip.size(); ++i)
        if (grip[i] >= 0) pitches.push_back(standardTuning[i] + grip[i]);
    std::sort(pitches.begin(), pitches.end());
    return pitches;
}
namespace {
// At most four fingers, counting one lowest-fret barre. An open or skipped string
// breaks the barre: we cannot rely on the player muting a note under that finger.
bool reachable(const Grip &grip) {
    const auto fingers = std::ranges::count_if(grip, [](int f) { return f > 0; });
    if (fingers <= 4) return true;
    int lowest = lastFret + 1;
    for (int f : grip) if (f > 0) lowest = std::min(lowest, f);
    int barred = 0;
    for (int f : grip) {
        if (f <= 0) barred = 0;
        if (f == lowest && fingers - ++barred + 1 <= 4) return true;
    }
    return false;
}
bool placeNotes(const std::vector<int> &notes, size_t index, int position, Grip &grip) {
    if (index == notes.size()) return reachable(grip);
    for (size_t s = 0; s < grip.size(); ++s) {
        const int fret = notes[index] - standardTuning[s];
        if (grip[s] != -1 || (fret != 0 && (fret < position || fret >= position + 4))) continue;
        grip[s] = fret;
        if (placeNotes(notes, index + 1, position, grip)) return true;
        grip[s] = -1;
    }
    return false;
}
// Spell the chord, keep an already-complete drawing, then prefer a compact,
// strummable hand position. Compare string counts within that comfort band.
struct RankedGrip {
    int missingTones;
    bool extendsPins;
    int difficulty, strings;
    bool alternateBass;
    int effort, highestFret;
    Grip frets;
    auto operator<=>(const RankedGrip &) const = default;
};
RankedGrip rankGrip(const Grip &grip, int missing, bool alternateBass, const Grip &pins) {
    int strings = 0, fretted = 0, high = 0, low = lastFret, internalMutes = 0, gap = 0;
    for (int f : grip) {
        if (f < 0) { gap += int(strings != 0); continue; }
        ++strings;
        internalMutes += gap;
        gap = 0;
        if (f > 0) { ++fretted; high = std::max(high, f); low = std::min(low, f); }
    }
    const int span = fretted ? high - low : 0;
    const int position = !fretted || low <= 4 ? 0 : low <= 8 ? 1 : 2;
    const int difficulty = position + (internalMutes ? 2 : 0) + (span == 3 && low <= 4 ? 1 : 0);
    return {missing, pins != silentGrip && grip != pins, difficulty, strings, alternateBass,
            12 * internalMutes + 3 * span + high + fretted, high, grip};
}
struct PositionSearch {
    harmony::VoicingTones tones;
    int bass, position;
    const Grip &pins;
    bool allowInversions;
    std::vector<RankedGrip> &results;
    std::array<std::optional<RankedGrip>, standardTuning.size() + 1> bestByStringCount{};
    Grip draft = silentGrip;

    void collect() {
        place(0, 0, 128);
        for (const auto &best : bestByStringCount) if (best) results.push_back(*best);
    }

    void place(size_t string, int played, int lowest) {
        if (std::popcount(unsigned(tones.required & ~played)) > int(draft.size() - string)) return;
        if (string == draft.size()) {
            if ((lowest % 12 == bass || allowInversions) && reachable(draft))
                rank(lowest % 12, played);
            return;
        }
        const int pin = pins[string];
        if (pin >= 0) {
            if (pin == 0 || (position <= pin && pin < position + 4)) tryFret(string, pin, played, lowest);
            return;
        }
        draft[string] = -1;
        place(string + 1, played, lowest);
        tryFret(string, 0, played, lowest);
        for (int f = position; f < position + 4; ++f) tryFret(string, f, played, lowest);
    }
    void tryFret(size_t string, int fret, int played, int lowest) {
        const int note = standardTuning[string] + fret, bit = harmony::pitchBit(note);
        if (!(tones.allowed & bit)) return;
        draft[string] = fret;
        place(string + 1, played | bit, std::min(note, lowest));
    }
    void rank(int bassClass, int played) {
        const auto candidate = rankGrip(draft, std::popcount(unsigned(tones.allowed & ~played)), bassClass != bass, pins);
        if (pins != silentGrip) { results.push_back(candidate); return; }
        // For the unpinned menu, retain a representative of each density in each hand position.
        auto &best = bestByStringCount[candidate.strings];
        if (!best || candidate < *best) best = candidate;
    }
};
}
std::optional<Grip> exactGrip(const std::vector<int> &pitches) {
    if (pitches.empty() || pitches.size() > standardTuning.size()) return {};
    Grip grip = silentGrip;
    for (int position = 1; position <= lastFret - 3; ++position)
        if (placeNotes(pitches, 0, position, grip)) return grip;
    return {};
}
namespace {
std::vector<Grip> searchGrips(const harmony::Chord &chord, const Grip &pins) {
    const auto tones = harmony::VoicingTones::forChord(chord.pitches, chord.root);
    if (!tones.required || std::popcount(unsigned(tones.required)) > int(standardTuning.size())) return {};
    const int bass = chord.pitches.front() % 12;
    std::vector<RankedGrip> ranked;
    for (int pos = 1; pos <= lastFret - 3; ++pos) {
        PositionSearch search{tones, bass, pos, pins, bass == chord.root % 12, ranked};
        search.collect();
    }
    if (pins == silentGrip)
        if (auto exact = exactGrip(chord.pitches)) ranked.push_back(rankGrip(*exact, 0, false, pins));
    std::sort(ranked.begin(), ranked.end());
    ranked.erase(std::unique(ranked.begin(), ranked.end()), ranked.end());
    std::vector<Grip> result;
    result.reserve(ranked.size());
    for (const auto &candidate : ranked) result.push_back(candidate.frets);
    return result;
}
}
std::vector<Grip> suggestedGrips(const harmony::Chord &chord) {
    return searchGrips(chord, silentGrip);
}
std::vector<Grip> matchingGrips(const harmony::Chord &chord, const Grip &pins) {
    if (!validGrip(pins)) return {};
    return searchGrips(chord, pins);
}
}
