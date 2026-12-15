#pragma once
#include "StudioChrome.h"

namespace crest {
class SongDialog final : public juce::Component {
  public:
    enum class Mode { create, gallery, themes };
    SongDialog();
    ~SongDialog() override;
    void open(const Book &, Mode);
    std::function<void(const Book &, bool)> onAccept;
    void resized() override;
    void paint(juce::Graphics &) override;
    bool keyPressed(const juce::KeyPress &) override;

  private:
    struct ArtworkButton : juce::TextButton {
        studio::Theme palette;
        Appearance view;
        void paintButton(juce::Graphics &, bool hot, bool down) override;
    };
    void updateGallery();
    void preview();
    void submit();
    juce::Rectangle<int> panel() const;
    StudioLook look;
    Mode mode = Mode::create;
    Book draft;
    juce::TextEditor name, tempo;
    juce::ComboBox themes, banners;
    juce::TextButton previous{"<"}, next{">"}, light{"Light"}, random{"Random title"}, close{"Close"},
        slower{"-"}, faster{"+"}, cancel{"Cancel"}, create{"Create song"};
    juce::ToggleButton host{"Host BPM"};
    std::array<juce::TextButton, 12> keys;
    std::array<juce::TextButton, 8> scales;
    std::array<juce::TextButton, composer::meters.size()> meters;
    juce::OwnedArray<ArtworkButton> tiles;
};
} // namespace crest
