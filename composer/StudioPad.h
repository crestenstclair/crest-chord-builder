#pragma once
#include "ChordDrag.h"
#include "WorkspaceStyle.h"

namespace crest {
class StudioPad final : public juce::TextButton, public juce::DragAndDropTarget {
  public:
    enum class Kind { Empty, Append, Chord, Rest };
    enum class Role { slot, degree, destination };
    Role role = Role::slot;
    void setPlaying(bool value) {
        if (playing != value) { playing = value; repaint(); }
    }
    bool isPlaying() const { return playing; }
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
        using namespace studio;
        auto b = getLocalBounds();
        auto fill = playing ? lime : role == Role::degree && active ? lavender : role == Role::destination && active ? plum : role == Role::slot ? cell : band;
        if (hot || down) fill = fill.brighter(.12f);
        surface(g, b, fill, over || hasKeyboardFocus(false) || (active && role == Role::slot) ? lime : role == Role::slot ? line : fill);
        if (role == Role::slot) {
            g.setColour(lavender.withAlpha(kind == Kind::Empty ? .3f : .9f));
            g.fillRoundedRectangle(1.f, 6.f, 3.f, float(b.getHeight()-12), 1.5f);
        }
        b.reduce(10, 4);
        const auto fg = playing || (active && role == Role::degree) ? dark : studio::text;
        g.setColour(fg); g.setFont(sans(role == Role::destination ? 16.f : 22.f, true));
        auto label = getButtonText();
        if (kind==Kind::Chord) label=label.replace("b",juce::String::fromUTF8("♭")).replace("#",juce::String::fromUTF8("♯"));
        g.drawFittedText(kind == Kind::Empty && role == Role::destination ? juce::String::fromUTF8("–") : label,
                         b.removeFromTop(b.getHeight() * 6 / 10), juce::Justification::centredLeft, 1);
        g.setFont(mono()); g.setColour(fg.withAlpha(.85f)); g.drawText(role==Role::degree ? subtitle : subtitle.toUpperCase(), b, juce::Justification::centredLeft);
    }

  private:
    Kind kind = Kind::Empty;
    bool active = false, over = false, dragged = false, playing = false;
    juce::String subtitle;
    std::optional<harmony::Chord> chord;
};
} // namespace crest
