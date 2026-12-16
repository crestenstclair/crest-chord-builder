#pragma once
#include "Harmony.h"
#include "Performance.h"
#include <algorithm>
#include <bit>
#include <span>

namespace crest::composer {
namespace preview {
struct Change {
    int tick;
    std::string name;
};

using Notes = std::span<const PerformanceNote>;

inline Notes before(Notes notes, int tick) {
    const auto end = std::lower_bound(notes.begin(), notes.end(), tick,
        [](const auto &note, int limit) { return note.startTick < limit; });
    return {notes.begin(), end};
}

inline std::string voicing(Notes notes, int minimumTones) {
    std::vector<int> pitches;
    unsigned tones = 0;
    for (const auto &note : notes) {
        pitches.push_back(note.pitch);
        tones |= 1u << (note.pitch % 12);
    }
    if (std::popcount(tones) < minimumTones) return {};
    auto chord = harmony::describeGrip(std::move(pitches), {});
    // Unrecognised grips are spelled as a list of notes, not a chord symbol.
    return chord.name.find(" + ") == std::string::npos ? chord.name : "";
}

// Passing notes can obscure a broken chord. Only suggest a triad when all
// three tones occur and together account for most of the phrase's duration.
inline std::string underlyingTriad(Notes notes) {
    std::array<int64_t, 12> weight{};
    int64_t total = 0;
    for (const auto &n : notes) {
        weight[n.pitch % 12] += n.endTick - n.startTick;
        total += n.endTick - n.startTick;
    }
    int64_t best = total * 2 / 3;
    std::string name;
    for (int root = 0; root < 12; ++root) {
        const auto fifth = weight[(root + 7) % 12];
        const auto minor = weight[(root + 3) % 12], major = weight[(root + 4) % 12];
        const auto third = std::max(minor, major);
        const auto score = weight[root] + third + fifth;
        if (!weight[root] || !fifth || !third || score <= best) continue;
        name = harmony::noteName(root) + (minor > major ? "m" : "");
        best = score;
    }
    return name;
}

inline void append(std::vector<Change> &changes, int tick, std::string name) {
    if (!name.empty() && (changes.empty() || changes.back().name != name))
        changes.push_back({tick, std::move(name)});
}

// A part may alternate between strummed chords and single-note arpeggios.
// Decide locally so one strum doesn't suppress a whole section of arpeggios.
inline bool addStrums(std::vector<Change> &changes, Notes notes) {
    bool found = false;
    while (!notes.empty()) {
        const auto tick = notes.front().startTick;
        auto strum = before(notes, tick + performancePPQ / 8);
        notes = notes.subspan(strum.size());
        if (strum.size() < 2) continue;
        auto name = voicing(strum, 2);
        if (name.empty()) continue;
        append(changes, tick, std::move(name));
        found = true;
    }
    return found;
}

inline std::vector<Change> changes(Notes notes) {
    constexpr int span = performancePPQ * 2;
    std::vector<Change> result;
    while (!notes.empty()) {
        const int tick = notes.front().startTick, end = (tick / span + 1) * span;
        auto phrase = before(notes, end);
        if (!addStrums(result, phrase) && phrase.size() >= 3) {
            auto name = voicing(phrase, 3);
            if (name.empty()) name = underlyingTriad(before(notes, end + span));
            append(result, tick, std::move(name));
        }
        notes = notes.subspan(phrase.size());
    }
    return result;
}
} // namespace preview

// Synchronized parts share the guitar's harmony, even while the listener
// solos a drum or bass part. The selected track always owns the audio.
inline std::vector<std::string> labelBandPreview(PerformanceRender &clip,
                                                const std::vector<uint8_t> &guitarMidi = {}) {
    PerformanceRender guitar;
    if (!guitarMidi.empty()) guitar = previewBandMidi(guitarMidi, false);
    const bool synced = guitar.totalTicks == clip.totalTicks && guitar.bpm == clip.bpm;
    const auto &guide = synced ? guitar : clip;
    if (guide.drums) return {};
    auto changes = preview::changes(guide.notes);
    if (changes.empty()) return {};
    std::vector<std::string> names;
    clip.slotStarts.clear();
    if (changes.front().tick > 0) {
        clip.slotStarts.push_back(0);
        names.push_back(changes.front().tick == guide.notes.front().startTick ? "Rest" : "—");
    }
    for (auto &change : changes) {
        clip.slotStarts.push_back(change.tick);
        names.push_back(std::move(change.name));
    }
    return names;
}
} // namespace crest::composer
