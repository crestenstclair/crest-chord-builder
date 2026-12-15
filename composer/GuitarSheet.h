#pragma once
#include "Sketch.h"
#include <juce_graphics/juce_graphics.h>

namespace crest::studio { struct Theme; }
namespace crest::guitar {
enum class LabelMode { notes, intervals };
struct SheetChord {
    juce::String name;
    std::optional<Grip> grip;
    bool rest = false;
    int root = 0;
};
SheetChord sheetChord(const Slot &, const std::vector<Grip> &alternatives);
juce::String fretText(const Grip &);
juce::String scaleTitle(harmony::Scale);
std::array<juce::String, 6> stringLabels(const Grip &, int chordRoot, LabelMode);
void drawGrip(juce::Graphics &, juce::Rectangle<int>, const Grip &, int chordRoot, LabelMode, juce::Colour ink);

// The first column labels the string, the final row labels the frets. Hit testing
// shares the drawing geometry, including when the window is scrolled to fret 24.
struct NeckMap {
    juce::Rectangle<float> bounds;
    int firstFret;
    int fretCount = 13;
    juce::Rectangle<float> cell(int string, int fret) const;
    std::optional<std::pair<int, int>> positionAt(juce::Point<float>) const;
    void draw(juce::Graphics &, const harmony::ModalView &, const Grip &, LabelMode, const studio::Theme *screen) const;
};
juce::MemoryBlock sheetPdf(const Sketch &, int firstFret, LabelMode);
}
