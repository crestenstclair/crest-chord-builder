#pragma once
#include "Sketch.h"
#include "StudioPad.h"

namespace crest {
class SketchGrid final : public juce::Component {
  public:
    SketchGrid();
    void update(const Book &, int slot);
    void showPlayingSlot(int lane, int slot);
    void resized() override;
    void paint(juce::Graphics &) override;
    std::function<void(int, int)> onCell, onEdit, onRemove, onOctave;
    std::function<void(int)> onPlay, onPerformance, onBind, onFocus, onCopy, onToMain, onRename, onClear;
    std::function<void(int, int, const harmony::Chord &)> onDrop;

  private:
    struct LaneAction : juce::TextButton {
        using TextButton::TextButton;
        juce::Font type = studio::sans(16);
        juce::Justification align = juce::Justification::centredLeft;
        void paintButton(juce::Graphics &g,bool hot,bool) override {
            if(hot || hasKeyboardFocus(false)) studio::theme(*this).surface(g,getLocalBounds());
            g.setColour(findColour(textColourOffId).withMultipliedAlpha(isEnabled()?1.f:.5f));g.setFont(type);
            g.drawFittedText(getButtonText(),getLocalBounds().reduced(2,0),align,1);
        }
    };
    struct SlotAction : juce::TextButton {
        StudioPad *pad = nullptr;
        void paintButton(juce::Graphics &, bool, bool) override;
    };
    struct Row {
        LaneAction name, performance, down{juce::String::fromUTF8("−")}, up{"+"}, play{juce::String::charToString(0xe037)};
        juce::TextButton bind{"Bind"}, more{"..."};
        std::array<StudioPad, slotLimit> pads;
        std::array<SlotAction, slotLimit> edit, remove;
    };
    void setup(Row &, int);
    void menu(int);
    std::array<Row, sketchCount> rows;
    int active = 0, meter = 4;
    int playingLane = -1, playingSlot = -1;
};
} // namespace crest
