#pragma once
#include "ChordDrag.h"
#include "Palette.h"
#include "StudioPad.h"

namespace crest::palette_ui {
using harmony::Chord;
using juce::Colour;
using juce::Graphics;
using juce::Justification;
using juce::String;
using juce::TextButton;
using MaybeChord = std::optional<Chord>;
inline String pitchList(const std::vector<int> &pitches) {
    juce::StringArray result;
    for (auto n : pitches)
        result.add(String(harmony::noteName(n)) + String(n / 12 - 1));
    return result.joinIntoString(" ");
}

class Chip : public TextButton {
  public:
    enum Style { plain, pill, menu, tab };
    enum Icon { none, left, right, play, close };
    Chip(String label = {}, Style s = plain, Icon glyph = none) : TextButton(label), style(s), icon(glyph) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    bool active = false;
    bool tint = false;
    void paintButton(Graphics &g, bool hot, bool down) override {
        auto area = getLocalBounds().toFloat().reduced(.5f);
        bool item = style == menu;
        const auto &ui = studio::theme(*this);
        float radius = 3.f;
        auto fill = active ? ui.tint : ui.cell;
        if (hot || down)
            fill = fill.brighter(down ? .2f : .12f);
        if (style != plain || hot || down) {
            g.setColour(fill);
            g.fillRoundedRectangle(area, radius);
        }
        if (style != plain || hasKeyboardFocus(false)) {
            g.setColour(hasKeyboardFocus(false) ? ui.text : (active ? ui.accent : ui.line));
            g.drawRoundedRectangle(area, radius, 1.f);
        }
        g.setColour(!isEnabled() ? ui.dim.withAlpha(.48f)
                    : active ? ui.accent : ui.text);
        if (icon != none) {
            drawIcon(g, area.getCentre());
            return;
        }
        g.setFont(studio::sans(style == tab ? 15.f : 14.f, active));
        g.drawFittedText(getButtonText(), getLocalBounds().reduced(item ? 9 : 2, 1),
                         item ? Justification::centredLeft : Justification::centred, 1, .78f);
    }

  private:
    void drawIcon(Graphics &g, juce::Point<float> mid) const {
        float x = mid.x, y = mid.y;
        juce::Path p;
        if (icon == play) {
            p.addTriangle(x - 3.5f, y - 5, x - 3.5f, y + 5, x + 5, y);
        } else if (icon == close) {
            p.startNewSubPath(x - 4, y - 4);
            p.lineTo(x + 4, y + 4);
            p.startNewSubPath(x + 4, y - 4);
            p.lineTo(x - 4, y + 4);
        } else {
            float d = icon == right ? 1.f : -1.f;
            p.startNewSubPath(x - 2 * d, y - 4);
            p.lineTo(x + 2 * d, y);
            p.lineTo(x - 2 * d, y + 4);
        }
        g.strokePath(p, juce::PathStrokeType(1.4f));
    }
    Style style;
    Icon icon;
};

class Card;
struct CardState {
    explicit CardState(Palette &parent) : owner(parent) {}
    Palette &owner;
    Card *selected = nullptr;
    Card *hovered = nullptr;
    void select(Card *);
    void hover(Card *);
    void clear() {
        select(nullptr);
        hover(nullptr);
    }
};

class Card : public TextButton {
  public:
    enum Style { tile, suggestion, bubble };
    void connect(CardState &events, Style appearance) {
        state = &events;
        style = appearance;
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        onClick = [this] {
            if (!sound)
                return;
            state->select(this);
            auto chord = *sound;
            if (state->owner.onChoose)
                state->owner.onChoose(chord);
        };
    }
    void display(MaybeChord chord, harmony::Scale scale, String sub = {}) {
        if (!sound || !chord || sound->pitches != chord->pitches || sound->root != chord->root ||
            sound->name != chord->name) {
            if (state->selected == this)
                state->select(nullptr);
            if (state->hovered == this)
                state->hover(nullptr);
        }
        sound = std::move(chord);
        setEnabled(bool(sound));
        setVisible(bool(sound));
        if (!sound)
            return;
        auto foreign = harmony::foreignNotes(scale, *sound);
        outside = int(foreign.size());
        auto label = String(sound->name);
        if (label.length() > 0 && String("ABCDEFG").containsChar(label[0]) &&
            label.substring(1).containsOnly("b#"))
            label += "maj";
        if (!label.contains("/") && sound->root % 12 != sound->pitches.front() % 12)
            label += "/" + String(harmony::noteName(sound->pitches.front()));
        setButtonText(label);
        subtitle = sub;
        String fit = outside == 0 ? "In scale" : "Outside scale: " + pitchList(foreign);
        setName(label + " - " + fit);
        setTooltip(label + "    " + pitchList(sound->pitches) + "\n" + fit +
                   "   /   Double-click to insert or drag to a slot");
        repaint();
    }
    void unavailable(const Chord &source, harmony::Scale scale, const String &filter) {
        display({}, scale);
        setButtonText(String(source.name));
        setTooltip("No " + filter + " shape available for " + String(source.name));
        setVisible(true);
    }
    MaybeChord sound;
    bool reference = false;
    void mouseEnter(const juce::MouseEvent &e) override {
        TextButton::mouseEnter(e);
        if (sound)
            state->hover(this);
    }
    void mouseExit(const juce::MouseEvent &e) override {
        TextButton::mouseExit(e);
        if (state->hovered == this)
            state->hover(nullptr);
    }
    void mouseDown(const juce::MouseEvent &e) override {
        consumed = false;
        TextButton::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent &e) override {
        if (sound && !consumed && e.getDistanceFromDragStart() >= 5) {
            consumed = true;
            beginChordDrag(*this, *sound);
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &) override {
        if (!sound)
            return;
        consumed = true;
        state->select(this);
        auto chord = *sound;
        if (state->owner.onInsert)
            state->owner.onInsert(chord);
    }
    void mouseUp(const juce::MouseEvent &e) override {
        if (consumed) {
            setState(buttonNormal);
            return;
        }
        TextButton::mouseUp(e);
    }
    void paintButton(Graphics &g, bool hot, bool down) override {
        bool chosen = state && state->selected == this;
        const auto &ui = studio::theme(*this);
        auto bounds = getLocalBounds().toFloat().reduced(1.f);
        if (!isEnabled()) {
            g.setColour(ui.line.withAlpha(.65f));
            g.drawRoundedRectangle(bounds, 4, 1);
            g.setColour(ui.dim.withAlpha(.7f));
            g.setFont(juce::FontOptions(12.f));
            auto area = getLocalBounds().reduced(3);
            g.drawText(getButtonText(), area.removeFromTop(area.getHeight() * 6 / 10),
                       Justification::centredBottom, true);
            g.setFont(juce::FontOptions(10.f));
            g.drawText("No shape", area, Justification::centredTop, true);
            return;
        }
        auto accent = outside ? ui.peach : ui.accent;
        ui.surface(g, getLocalBounds(), chosen ? ui.tint : outside ? ui.warm : ui.cell,
                   chosen || hot || down || hasKeyboardFocus(false) ? accent : ui.line);
        g.setColour(accent);g.fillRect(1,4,3,getHeight()-8);
        auto r=getLocalBounds().reduced(11,7);g.setFont(studio::sans(21,true));g.setColour(outside ? accent : ui.text);
        g.drawFittedText(getButtonText(),r.removeFromTop(r.getHeight()*42/100),Justification::centredLeft,1);
        ui.caption(g,pitchList(sound->pitches),r.removeFromTop(r.getHeight()/2));
        ui.caption(g,style==bubble?String("SUGGESTION"):outside?String::fromUTF8("OUTSIDE SCALE · ")+String(outside):String("IN SCALE"),r,accent);
    }

  private:
    CardState *state = nullptr;
    Style style = tile;
    int outside = 0;
    bool consumed = false;
    String subtitle;
};
inline void CardState::select(Card *pad) {
    auto *old = std::exchange(selected, pad);
    if (old)
        old->repaint();
    if (pad)
        pad->repaint();
}
inline void CardState::hover(Card *pad) {
    if (hovered == pad)
        return;
    hovered = pad;
    if (owner.onHover)
        owner.onHover(pad ? pad->sound : MaybeChord{});
}
} // namespace crest::palette_ui
