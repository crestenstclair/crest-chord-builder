#pragma once
#include "Sketch.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace crest::studio {
juce::Font sans(float height, bool bold = false);
juce::Font mono(float height = 12.f);
juce::Font pixel(float height);
juce::Font icons(float height);
juce::StringArray themeNames();
juce::StringArray sceneNames();
Appearance checked(Appearance);
int firstScene(int theme);
int cycleScene(int scene, int delta);
juce::String randomTitle(const juce::String &current);
inline juce::String index(int number) { return juce::String(number).paddedLeft('0', 2); }
inline void primary(juce::Button &b) { b.getProperties().set("primary", true); }

// Each editor and each draft preview owns a palette through its LookAndFeel.
struct Theme {
    juce::Colour bg, panel, cell, line, text, dim, accent, fill, onFill, tint, hero, peach, warm, ivory, ebony, keyLabel;
    void load(Appearance);
    void panorama(juce::Graphics &, juce::Rectangle<int>) const;
    void caption(juce::Graphics &g, const juce::String &label, juce::Rectangle<int> r,
                 std::optional<juce::Colour> colour = {}, juce::Justification align = juce::Justification::centredLeft) const {
        g.setColour(colour.value_or(dim));
        g.setFont(mono(13));
        g.drawText(label, r, align, true);
    }
    void surface(juce::Graphics &g, juce::Rectangle<int> area, std::optional<juce::Colour> body = {},
                 std::optional<juce::Colour> edge = {}) const {
        auto r = area.toFloat().reduced(.5f);
        g.setColour(body.value_or(panel));
        g.fillRoundedRectangle(r, 3);
        g.setColour(edge.value_or(line));
        g.drawRoundedRectangle(r, 3, 1);
    }
    void heading(juce::Graphics &g, juce::Rectangle<int> area, const juce::String &eyebrow,
                 const juce::String &title) const {
        caption(g, eyebrow.toUpperCase(), area.removeFromTop(16), accent);
        g.setColour(text);
        g.setFont(pixel(35));
        g.drawText(title, area, juce::Justification::centredLeft);
    }

  private:
    std::vector<std::pair<juce::Colour, juce::Path>> artwork;
};
const Theme &theme(const juce::Component &);
} // namespace crest::studio
