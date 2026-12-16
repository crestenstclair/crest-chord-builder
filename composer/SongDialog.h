#pragma once
#include "StudioChrome.h"

namespace crest {
class SongDialog final : public juce::Component {
  public:
    enum class Mode { create, edit };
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
    enum class Section { harmony, banners, themes };
    void showSection(Section);
    void updateGallery();
    void preview();
    void submit();
    juce::Rectangle<int> panel() const;
    StudioLook look;
    Mode mode = Mode::create;
    Section section = Section::harmony;
    Book draft;
    juce::TextEditor name, tempo;
    juce::ComboBox themes, banners;
    juce::TextButton previous{"<"}, next{">"}, light{"Light"}, random{"Random title"}, shuffle{"Random banner"}, close{"Close"},
        slower{"-"}, faster{"+"}, cancel{"Cancel"}, create{"Create song"};
    juce::TextButton harmonyTab{"Key & scale"}, bannersTab{"Banners"}, themesTab{"Themes"};
    juce::ToggleButton host{"Host BPM"};
    std::array<juce::TextButton, 12> keys;
    std::array<juce::TextButton, 8> scales;
    std::array<juce::TextButton, 3> octaves;
    std::array<juce::TextButton, composer::meters.size()> meters;
    juce::OwnedArray<ArtworkButton> tiles;
};
} // namespace crest
