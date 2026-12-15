#pragma once
#include "GuitarCard.h"

namespace crest {
class PlayGuitarPage final : public juce::Component {
public:
    PlayGuitarPage();
    void open(const Book &, int preferredSlot);
    std::function<void(const guitar::Grip &, const juce::String &)> onAudition;
    void paint(juce::Graphics &) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress &) override;
private:
    struct Row : juce::Component {
        Row(const Sketch &, int lane);
        juce::String name;
        harmony::Scale scale;
        juce::OwnedArray<GuitarCard> cards;
        int columns = 4;
        void paint(juce::Graphics &) override;
        void resized() override;
    };
    struct Entry { Row *row; GuitarCard *card; };
    juce::Component body;
    juce::Viewport scroll;
    juce::OwnedArray<Row> rows;
    std::vector<Entry> order;
    int selected = -1;
    harmony::Scale scale;
    harmony::ModalView mode = harmony::relativeMode(scale, scale.tonic);
    guitar::Grip grip = guitar::silentGrip;
    guitar::LabelMode labels = guitar::LabelMode::intervals;
    juce::Rectangle<int> board;
    juce::Label context;
    juce::TextButton previous{"Previous"}, next{"Next"}, notes{"Note names"}, intervals{"Intervals"};
    void useLabels(guitar::LabelMode);
    void select(int index, bool sound);
    void revealSelection();
    void addSheet(const Sketch &, int lane);
};
}
