#pragma once
#include "GuitarSheet.h"
#include "WorkspaceStyle.h"

namespace crest {
// The workshop owns an unsaved draft. Only Apply may send a chord back to the book.
class ChordWorkshop final : public juce::Component {
  public:
    ChordWorkshop();
    void open(harmony::Scale, const harmony::Chord &, std::optional<guitar::Grip>, juce::String lane, int slot,
              bool replacing);
    void setScale(harmony::Scale s) { scale = s; refresh(false); }
    std::function<void()> onBack;
    std::function<void(const harmony::Chord &)> onPreview;
    std::function<void(const harmony::Chord &, std::optional<guitar::Grip>)> onApply;
    void paint(juce::Graphics &) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent &) override;

  private:
    struct Variant : juce::TextButton {
        int degree, row, semitone;
        bool inKey = false;
        Variant(int d, int r, int pc, const char *text)
            : TextButton(juce::String::fromUTF8(text)), degree(d), row(r), semitone(pc) {}
        void paintButton(juce::Graphics &, bool, bool) override;
    };
    juce::OwnedArray<Variant> variants;
    std::array<juce::TextButton, 12> roots;
    std::array<juce::TextButton, 7> qualities;
    std::array<juce::TextButton, 13> basses;
    juce::TextButton scaleTab{"Scale"}, neckTab{"Fretboard"}, clear{"Clear"}, back{"Back to Sketch"}, apply;
    juce::Rectangle<int> identity, controls, edit, footer, neckBounds;
    harmony::Scale scale;
    harmony::Chord chord;
    int root = 50, bass = -1;
    std::array<int, 7> steps{};
    std::optional<guitar::Grip> grip;
    juce::String context;
    bool fretboard = false;
    void readFormula();
    void realize();
    void refresh(bool audition);
    void setQuality(int);
    void setView(bool);
    void layoutChoices();
    juce::Rectangle<int> variantCell(int column, int row) const;
};
} // namespace crest
