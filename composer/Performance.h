#pragma once

#include <cstdint>
#include <array>
#include <stdexcept>
#include <string>
#include <vector>

namespace crest::composer {

inline constexpr int performancePPQ = 480; // ticks per quarter note

// Keep the original numeric IDs for saved projects and host state. Duration
// and tempo are always expressed in quarter notes, including compound time.
struct Meter {
    int id, numerator, denominator;
    int quarters() const { return numerator * 4 / denominator; }
    std::string label() const { return std::to_string(numerator) + "/" + std::to_string(denominator); }
};
inline constexpr std::array<Meter, 4> meters{{{4,4,4}, {3,3,4}, {6,6,8}, {5,5,4}}};
inline Meter timeSignature(int id) {
    for (auto m : meters)
        if (m.id == id) return m;
    throw std::invalid_argument("Unsupported time signature");
}

struct PerformanceSlot {
    std::vector<int> pitches; // absolute MIDI numbers in voicing order; empty = rest
    double beats = 4.0;       // quarter notes; bars * timeSignature(meter).quarters()
};

struct PerformanceInfo {
    std::string id, family, name;
};

// Stable IDs for storage; first item is "block". Original performances only.
const std::vector<PerformanceInfo>& performanceCatalog();

struct PerformanceNote {
    int startTick, endTick; // half-open, relative to the start of the sketch
    int pitch, velocity;
};

struct PerformanceRender {
    std::vector<PerformanceNote> notes; // sorted by startTick, then pitch
    int totalTicks = 0;                 // includes trailing rests and release gaps
    double bpm = 120.0;
    int beatsPerBar = 4;                // saved meter ID; use timeSignature for timing
    std::vector<int> slotStarts;        // rendered tick of each chord or explicit rest
    bool drums = false;                 // export kit keys on MIDI channel 10
};

// Ordinary MIDI uses rank across the slot range; local bank metadata can
// request an indexed selector instead. All three retain source velocity.
enum class TemplateMapping { Ranked, Performances, Rhythms, Drums };
struct TemplateNote {
    // pitchRank is the unmodified source noteIndex for indexed selectors.
    int startTick, endTick, pitchRank, velocity;
};
struct PerformanceTemplate {
    int ticksPerQuarter = 480, loopTicks = 0, pitchCount = 0;
    std::vector<TemplateNote> notes;
    TemplateMapping mapping = TemplateMapping::Ranked;
    int octaveDiff = -1;
    std::vector<int> sourcePitches{}; // exact stored order for indexed selectors only
};

// All operations are deterministic, perform no file I/O, and throw
// std::invalid_argument for invalid/unsupported input. Pass the same render
// to the audition scheduler and to performanceMidi() for identical phrasing.
PerformanceRender renderPerformance(const std::vector<PerformanceSlot>& slots,
                                    const std::string& performanceId = "block",
                                    double bpm = 120.0, int beatsPerBar = 4);
PerformanceRender renderPerformance(const std::vector<PerformanceSlot>& slots,
                                    const PerformanceTemplate& performance,
                                    double bpm = 120.0, int beatsPerBar = 4);
std::vector<std::uint8_t> performanceMidi(const PerformanceRender& render);
PerformanceTemplate importPerformanceMidi(const std::vector<std::uint8_t>& bytes, bool drums = false);

// Bands are recordings of notes, not chord selectors. Audition the entire
// source at its own tempo; in a sketch use its slots as a clock and rest mask.
PerformanceRender previewBandMidi(const std::vector<std::uint8_t>& bytes, bool drums);
PerformanceRender renderBandMidi(const std::vector<std::uint8_t>& bytes, bool drums,
                                 const std::vector<PerformanceSlot>& slots, double bpm, int meter);

} // namespace crest::composer
