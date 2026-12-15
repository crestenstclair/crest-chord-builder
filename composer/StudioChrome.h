#pragma once
#include "StudioPad.h"
namespace crest {
class StudioLook final : public juce::LookAndFeel_V4 {
  public:
    StudioLook() {
        using namespace juce;
        setColour(TextButton::buttonColourId, studio::cell);
        setColour(TextButton::textColourOffId, studio::text);
        setColour(TextButton::textColourOnId, studio::dark);
        setColour(ComboBox::backgroundColourId, studio::cell);
        setColour(ComboBox::textColourId, studio::text);
        setColour(ComboBox::outlineColourId, studio::line);
        setColour(PopupMenu::backgroundColourId, studio::panel);
        setColour(PopupMenu::highlightedBackgroundColourId, studio::plum);
        setColour(PopupMenu::textColourId, studio::text);
    }
    juce::Font getTextButtonFont(juce::TextButton &, int h) override {
        return studio::sans(juce::jmin(16.f, h * .66f));
    }
    juce::Font getComboBoxFont(juce::ComboBox &) override { return studio::sans(15); }
    void drawButtonBackground(juce::Graphics &g, juce::Button &b, const juce::Colour &base, bool hot,
                              bool down) override {
        auto fill = b.getToggleState() ? studio::lime : base;
        if (hot || down)
            fill = fill.brighter(.13f);
        if (!b.isEnabled())
            fill = fill.interpolatedWith(studio::bg, .4f);
        studio::surface(g, b.getLocalBounds(), fill, b.hasKeyboardFocus(false) ? studio::lavender : studio::line);
    }
    void drawToggleButton(juce::Graphics &g, juce::ToggleButton &b, bool hot, bool) override {
        studio::surface(g, b.getLocalBounds(), hot ? studio::panel : studio::cell,
                        b.hasKeyboardFocus(false) ? studio::lavender : studio::line);
        g.setFont(studio::sans(15));
        g.setColour(studio::text);
        auto label = b.getButtonText();
        if (b.getToggleState() && !label.startsWith("Host BPM"))
            label += juce::String::fromUTF8(" ✓");
        g.drawFittedText(label, b.getLocalBounds().reduced(5, 1), juce::Justification::centred, 1);
    }
};
enum class Page { sketch, guitarChords, playGuitar };
class PageTab final : public juce::TextButton {
  public:
    PageTab(Page target, const juce::String &label) : TextButton(label), page(target) {}
    const Page page;
};
} // namespace crest
