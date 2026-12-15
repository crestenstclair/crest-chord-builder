#pragma once
#include "GuitarSheet.h"
#include "WorkspaceStyle.h"
namespace crest {
class GripGallery final : public juce::Component {
  public:
    GripGallery();
    void open(const std::vector<guitar::Grip> &, const harmony::Chord &, guitar::LabelMode, int selected);
    std::function<void(int)> onChoose;
    std::function<void()> onBack;
    void paint(juce::Graphics &) override;
    void resized() override;

  private:
    struct Match : juce::TextButton {
        guitar::Grip grip{};
        juce::String title;
        guitar::LabelMode labels{};
        int root = 0, index = 0;
        bool selected = false;
        void paintButton(juce::Graphics &, bool, bool) override;
    };
    std::array<Match, 8> cards;
    juce::OwnedArray<juce::TextButton> pages;
    juce::TextButton back{"Back to editor"};
    std::vector<guitar::Grip> matches;
    harmony::Chord chord;
    guitar::LabelMode labels{};
    int currentPage = 0, selection = -1;
    void turn(int);
};
} // namespace crest
