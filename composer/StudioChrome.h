#pragma once
#include "StudioPad.h"
namespace crest {
class StudioLook final : public juce::LookAndFeel_V4, public studio::Theme {
  public:
    StudioLook() { apply({}); }
    void apply(Appearance view) {
        using namespace juce;
        load(view);
        setColour(TextButton::buttonColourId, cell);
        setColour(TextButton::textColourOffId, text);
        setColour(TextButton::textColourOnId, accent);
        setColour(ComboBox::backgroundColourId, bg);
        setColour(ComboBox::textColourId, text);
        setColour(ComboBox::arrowColourId, dim);
        setColour(ComboBox::outlineColourId, line);
        setColour(PopupMenu::backgroundColourId, panel);
        setColour(PopupMenu::highlightedBackgroundColourId, tint);
        setColour(PopupMenu::highlightedTextColourId, accent);
        setColour(PopupMenu::textColourId, text);
        setColour(Label::textColourId, text);
        setColour(Label::textWhenEditingColourId, text);
        setColour(Slider::textBoxTextColourId, text);
        setColour(Slider::textBoxOutlineColourId, line);
        setColour(TextEditor::backgroundColourId, bg);
        setColour(TextEditor::outlineColourId, line);
        setColour(TextEditor::focusedOutlineColourId, accent);
        setColour(TextEditor::textColourId, text);
        setColour(TextEditor::highlightColourId, tint);
        setColour(TextEditor::highlightedTextColourId, accent);
        setColour(CaretComponent::caretColourId, accent);
        setColour(ListBox::backgroundColourId, panel);
        setColour(ScrollBar::thumbColourId, dim.withAlpha(.42f));
    }
    juce::Font getTextButtonFont(juce::TextButton &, int h) override {
        return studio::sans(juce::jmin(16.f, h * .66f), true);
    }
    juce::Font getComboBoxFont(juce::ComboBox &) override { return studio::sans(15); }
    void drawButtonBackground(juce::Graphics &g, juce::Button &b, const juce::Colour &base, bool hot,
                              bool down) override {
        const bool main = b.getProperties()["primary"];
        auto body = main ? fill : b.getToggleState() ? tint : base;
        if (!b.isEnabled()) body = body.interpolatedWith(bg, .5f);
        const bool highlight = hot || down || b.hasKeyboardFocus(false) || b.getToggleState();
        surface(g, b.getLocalBounds(), body, highlight ? accent : main ? body : line);
    }
    void drawButtonText(juce::Graphics &g, juce::TextButton &b, bool, bool) override {
        const bool main = b.getProperties()["primary"];
        auto ink = main ? onFill : b.getToggleState() ? accent : text;
        g.setColour(ink.withMultipliedAlpha(b.isEnabled() ? 1.f : .5f));
        const int glyph = b.getProperties()["glyph"];
        g.setFont(glyph ? studio::icons(22) : getTextButtonFont(b, b.getHeight()));
        g.drawFittedText(glyph ? juce::String::charToString(glyph) : b.getButtonText(),
                         b.getLocalBounds().reduced(5, 0), juce::Justification::centred, 1);
    }
    void drawToggleButton(juce::Graphics &g, juce::ToggleButton &b, bool hot, bool) override {
        surface(g, b.getLocalBounds(), b.getToggleState() ? tint : bg,
                hot || b.hasKeyboardFocus(false) || b.getToggleState() ? accent : line);
        g.setFont(studio::sans(15));
        g.setColour(b.getToggleState() ? accent : text);
        auto label = b.getButtonText();
        if (label == "Keys lock" || label == "Voice grouping" || label == "Enable performance") {
            const int glyph = label == "Enable performance" ? 0xe8ac :
                              label == "Voice grouping" ? 0xe01d : b.getToggleState() ? 0xe897 : 0xe898;
            g.setFont(studio::icons(19));
            g.drawText(juce::String::charToString(glyph), b.getLocalBounds(), juce::Justification::centred);
            return;
        }
        if (b.getToggleState() && !label.startsWith("Host BPM"))
            label += juce::String::fromUTF8(" ✓");
        g.drawFittedText(label, b.getLocalBounds().reduced(5, 1), juce::Justification::centred, 1);
    }
};
enum class Page { sketch, guitarChords, playGuitar };
class PageTab final : public juce::TextButton {
  public:
    PageTab(Page target, const juce::String &label) : TextButton(label), page(target) {}
    void paintButton(juce::Graphics &g, bool hot, bool) override {
        const auto &ui = studio::theme(*this);
        const auto area = getLocalBounds();
        g.setColour(getToggleState() || hot || hasKeyboardFocus(false) ? ui.accent : ui.dim);
        g.setFont(studio::icons(19));
        g.drawText(juce::String::charToString(std::array{0xe9b0,0xe030,0xe405}[int(page)]),
                   area.withWidth(26), juce::Justification::centred);
        g.setFont(studio::sans(17, true));
        g.drawFittedText(getButtonText(), area.withTrimmedLeft(30), juce::Justification::centredLeft, 1);
        if (getToggleState()) g.fillRect(0, getHeight()-3, getWidth(), 3);
    }
    const Page page;
};
} // namespace crest
