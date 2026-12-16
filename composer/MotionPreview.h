#pragma once
#include "MotionRoll.h"
#include "PreviewHarmony.h"
#include "Sketch.h"
#include "WorkspaceStyle.h"

namespace crest::motion {
struct Preview {
    composer::PerformanceRender clip;
    juce::StringArray names;
    bool original = false, estimated = false;

    static Preview forSketch(const Sketch &lane, int meter, const std::vector<uint8_t> &guitarMidi = {}) {
        Preview preview;
        preview.original = lane.playsBand();
        if (preview.original) {
            preview.clip = composer::previewBandMidi(lane.templateMidi, lane.midiDrums);
            for (const auto &name : composer::labelBandPreview(preview.clip, guitarMidi)) preview.names.add(name);
            preview.estimated = !preview.names.isEmpty();
            if (!preview.estimated) preview.names.add(lane.templateName);
        } else {
            // The host tempo is read when playback starts, not when browsing.
            preview.clip = render(lane, 120, meter);
            for (const auto &slot : lane.slots)
                preview.names.add(slot.chord.pitches.empty() ? "Rest" : juce::String(slot.chord.name));
        }
        return preview;
    }
};

class PreviewName final : public juce::TextButton {
  public:
    void paintButton(juce::Graphics &g, bool over, bool) override {
        const auto &ui = studio::theme(*this);
        g.setFont(studio::sans(24, true));
        g.setColour(over || hasKeyboardFocus(false) ? ui.text : ui.accent);
        g.drawText(getButtonText(), getLocalBounds(), juce::Justification::centredLeft);
    }
};

class PreviewRoll final : public juce::Button {
  public:
    PreviewRoll() : Button("Play full performance") {
        setComponentID("bank.roll");
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }
    Preview selection;
    void display(Preview value) {
        selection = std::move(value);
        roll = Roll::performed(selection.clip);
        setEnabled(roll.available());
        setTooltip("Play the full performance from the beginning");
        setPosition(-1, -1);
        repaint();
    }
    void setPosition(int slot, int tick) {
        if (slot == active && tick == cursor) return;
        active = slot;
        cursor = tick;
        repaint();
    }
    void paintButton(juce::Graphics &g, bool over, bool) override {
        const auto &ui = studio::theme(*this);
        ui.surface(g, getLocalBounds(), ui.panel, over || hasKeyboardFocus(false) ? ui.accent : ui.line);
        if (!roll.available()) return;
        auto area = getLocalBounds().reduced(2);
        if (!selection.original || selection.estimated) drawChords(g, area.removeFromTop(26), ui);
        g.setColour(ui.line);
        for (int i = 1; i < 16; ++i)
            g.drawVerticalLine(area.getX() + area.getWidth() * i / 16, float(area.getY()), float(area.getBottom()));
        for (int tick : selection.clip.slotStarts)
            g.drawVerticalLine(xAt(tick, area), float(area.getY()), float(area.getBottom()));
        roll.draw(g, area.reduced(0, 6).toFloat(), ui.accent);
        if (cursor < 0) return;
        g.setColour(ui.peach);
        g.fillRect(xAt(cursor, area), area.getY(), 2, area.getHeight());
    }

  private:
    Roll roll;
    int active = -1, cursor = -1;
    int xAt(int tick, juce::Rectangle<int> area) const {
        return area.getX() + juce::roundToInt(double(tick) / selection.clip.totalTicks * area.getWidth());
    }
    void drawChords(juce::Graphics &g, juce::Rectangle<int> strip, const studio::Theme &ui) const {
        const int count = selection.names.size();
        const auto &clip = selection.clip;
        // Long transcriptions page with playback; the note roll spans the full part.
        const int capacity = juce::jmax(1, strip.getWidth() / 78);
        const int first = juce::jmax(0, active) / capacity * capacity;
        const int last = juce::jmin(first + capacity, count);
        const auto boundary = [&](int i) { return i == count ? clip.totalTicks : clip.slotStarts[size_t(i)]; };
        const int start = boundary(first), length = boundary(last) - start;
        if (length <= 0) return;
        int left = strip.getX();
        for (int i = first; i < last; ++i) {
            const int ideal = strip.getX() + juce::roundToInt(double(boundary(i + 1) - start) / length * strip.getWidth());
            const int right = i + 1 == last ? strip.getRight()
                : juce::jlimit(left + 54, strip.getRight() - 54 * (last - i - 1), ideal);
            juce::Rectangle<int> cell(left, strip.getY(), right - left - 1, strip.getHeight());
            g.setColour(i == active ? ui.fill : ui.cell);
            g.fillRect(cell);
            g.setColour(i == active ? ui.onFill : ui.text);
            g.setFont(studio::sans(16, true));
            g.drawFittedText(selection.names[i], cell.reduced(3, 0), juce::Justification::centred, 1, .72f);
            left = right;
        }
    }
};
} // namespace crest::motion
