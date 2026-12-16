#pragma once

#include "Harmony.h"
#include "GuitarGrip.h"
#include "Performance.h"
#include <array>
#include <juce_core/juce_core.h>

namespace crest {
constexpr int sketchCount = 7, slotLimit = 8, maxTemplateBytes = 128 * 1024;
constexpr int mainLane = sketchCount, laneCount = sketchCount + 1;
struct Slot {
    harmony::Chord chord; // empty pitches represent an explicit rest
    int quarterBars = 4;
    std::optional<guitar::Grip> guitarGrip; // reference sheet only; playback uses chord.pitches
};
struct Sketch {
    juce::String name;
    harmony::Scale scale;
    std::vector<Slot> slots;
    std::string performance = "block";
    juce::String templateName;
    std::vector<uint8_t> templateMidi;
    bool perform = true, groupVoices = false;
    int speed = 1, swing = 50; // 0=half, 1=normal, 2=double; swing midpoint %
    bool midiDrums = false;
    juce::String midiPath; // Bands recording path ("." for root); empty for chord templates
    bool playsBand() const { return perform && performance == "import" && midiPath.isNotEmpty(); }
    bool hasContent() const { return !slots.empty() || playsBand(); }
};
struct Appearance {
    int theme = 0, scene = 0;
    bool light = false;
    bool operator==(const Appearance &) const = default;
};
struct Book {
    Book();
    std::array<Sketch, laneCount> sketches;
    juce::String title = "Untitled";
    Appearance appearance;
    int active = 0, bpm = 90, meter = 4;
    bool hostTempo = true;
    int bound = -1;
    juce::String colorSettings; // Preserve legacy Colors settings for older readers.
};

struct ModeInfo {
    const char *name;
    const char *guitarId;
    harmony::Mode mode;
};
const std::array<ModeInfo, 8> &modes();
juce::String assignedPerformanceName(const Sketch &);
juce::String performanceName(const Sketch &);
composer::PerformanceRender render(const Sketch &, double bpm, int meter);
juce::String encode(const Book &);
Book decode(const juce::String &); // validates the entire snapshot or throws
} // namespace crest
