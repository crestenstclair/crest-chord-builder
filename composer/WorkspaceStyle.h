#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace crest::studio {
inline const juce::Colour bg{0xff19191e}, band{0xff202024}, panel{0xff25252b}, cell{0xff1f1f24}, line{0xff424148},
    text{0xfff2efe6}, dim{0xffb8b6b6}, lime{0xffdeefa3}, lavender{0xffc8b6ef}, plum{0xff473a50}, dark{0xff27242c},
    mint{0xff9acdc1}, peach{0xffe6a992}, paper{0xffe4e5cf};
inline const auto aqua = lime, blue = plum, blueHi = lavender;
juce::Font sans(float height, bool bold = false);
juce::Font mono(float height = 12.f);
inline juce::String index(int number) { return juce::String(number).paddedLeft('0', 2); }
inline void caption(juce::Graphics &g, juce::String label, juce::Rectangle<int> r, juce::Colour colour = dim,
                    juce::Justification align = juce::Justification::centredLeft) {
    g.setColour(colour);
    g.setFont(mono());
    g.drawText(label, r, align, true);
}
inline void surface(juce::Graphics &g, juce::Rectangle<int> area, juce::Colour fill = panel, juce::Colour edge = line) {
    auto r = area.toFloat().reduced(.5f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, 6);
    g.setColour(edge);
    g.drawRoundedRectangle(r, 6, 1);
}
inline void heading(juce::Graphics &g, juce::Rectangle<int> area, const juce::String &eyebrow,
                    const juce::String &title) {
    caption(g, eyebrow.toUpperCase(), area.removeFromTop(16), lavender);
    g.setColour(text);
    g.setFont(sans(38, true));
    g.drawText(title, area, juce::Justification::centredLeft);
}
} // namespace crest::studio
