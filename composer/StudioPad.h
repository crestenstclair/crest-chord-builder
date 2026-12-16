#pragma once
#include "ChordDrag.h"
#include "WorkspaceStyle.h"

namespace crest {
class StudioPad final : public juce::TextButton, public juce::DragAndDropTarget {
  public:
    enum class Kind { Empty, Append, Chord, Rest };
    enum class Role { slot, degree, destination };
    Role role = Role::slot;
    bool alternate = false;
    void setPlaying(bool value) {
        if (playing != value) { playing = value; repaint(); }
    }
    bool isPlaying() const { return playing; }
    juce::Colour ink() const {
        const auto &ui = studio::theme(*this);
        if (playing || (active && role == Role::slot)) return ui.onFill;
        return active || role == Role::slot ? (alternate ? ui.peach : ui.accent) : ui.text;
    }
    void display(Kind type, juce::String title, juce::String sub, bool focused,
                 const harmony::Chord *sound = nullptr) {
        kind = type;
        active = focused;
        subtitle = std::move(sub);
        chord = sound ? std::optional(*sound) : std::nullopt;
        setButtonText(title);
        repaint();
    }
    std::function<void(const harmony::Chord &)> onDrop;
    void mouseDown(const juce::MouseEvent &e) override {
        dragged = false;
        TextButton::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent &e) override {
        if (chord && !dragged && e.getDistanceFromDragStart() > 5) {
            dragged = true;
            beginChordDrag(*this, *chord);
        }
    }
    void mouseUp(const juce::MouseEvent &e) override {
        if (dragged) {
            setState(buttonNormal);
            return;
        }
        TextButton::mouseUp(e);
    }
    bool isInterestedInDragSource(const SourceDetails &source) override {
        return bool(onDrop) && bool(draggedChord(source.description));
    }
    void itemDragEnter(const SourceDetails &) override {
        over = true;
        repaint();
    }
    void itemDragExit(const SourceDetails &) override {
        over = false;
        repaint();
    }
    void itemDropped(const SourceDetails &source) override {
        over = false;
        repaint();
        if (auto c = draggedChord(source.description); c && onDrop)
            onDrop(*c);
    }
    void paintButton(juce::Graphics &g, bool hot, bool down) override {
        const auto &ui = studio::theme(*this);
        auto b = getLocalBounds();
        const bool blank = kind == Kind::Empty || kind == Kind::Append;
        const bool filled = playing || (active && role == Role::slot && !blank);
        const auto tint = alternate ? ui.warm : ui.tint;
        const auto accent = alternate ? ui.peach : ui.accent;
        const auto body = filled ? ui.fill : active || (role == Role::slot && !blank) ? tint
                                : role == Role::slot ? ui.cell : ui.panel;
        const auto edge = hot || down || over || hasKeyboardFocus(false) || active ? accent
                        : role == Role::slot && blank ? ui.line : body;
        ui.surface(g, b, body, edge);
        if (playing && active && role == Role::slot) {
            g.setColour(ui.onFill);
            g.drawRoundedRectangle(b.toFloat().reduced(2), 2, 1.5f);
        }
        if (blank) {
            g.setColour(kind == Kind::Empty ? ui.dim.withAlpha(.45f) : ui.dim);
            g.setFont(studio::mono(22));
            g.drawText(kind == Kind::Empty ? juce::String::fromUTF8("·") : "+", b, juce::Justification::centred);
            return;
        }
        b.reduce(10, 5);
        auto fg = ink();
        g.setColour(fg);
        if (role == Role::degree) {
            ui.caption(g, subtitle, b.removeFromRight(33), active ? accent : ui.dim, juce::Justification::centredRight);
            g.setColour(fg);
            g.setFont(studio::sans(21, true));
            g.drawFittedText(getButtonText(), b, juce::Justification::centredLeft, 1);
            return;
        }
        if (role == Role::slot) {
            auto glyph = b.removeFromRight(42).withTrimmedTop(20);
            if (chord) for (int pitch : chord->pitches) {
                if (glyph.getHeight() < 3) break;
                g.fillRect(glyph.getRight() - 25 + pitch % 12, glyph.removeFromBottom(3).getY(), 13, 2);
            }
        }
        g.setFont(studio::sans(18, true));
        g.drawFittedText(getButtonText(), b.removeFromTop(b.getHeight() * 6 / 10), juce::Justification::centredLeft, 1);
        ui.caption(g, subtitle, b, fg);
    }

  private:
    Kind kind = Kind::Empty;
    bool active = false, over = false, dragged = false, playing = false;
    juce::String subtitle;
    std::optional<harmony::Chord> chord;
};
} // namespace crest
