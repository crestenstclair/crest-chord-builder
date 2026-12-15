#pragma once
#include "GuitarSheet.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace crest {
// Shared slot diagram for editing one sheet and practising the whole book.
struct GuitarCard : juce::TextButton {
    harmony::Chord source;
    std::optional<guitar::Grip> saved;
    std::vector<guitar::Grip> alternatives;
    guitar::SheetChord sheet;
    guitar::LabelMode labels = guitar::LabelMode::intervals;
    int number = 0, quarterBars = 4;
    bool occupied = false, selected = false;
    void update(const Slot *, bool active);
    void paintButton(juce::Graphics &, bool hot, bool down) override;
};
}
