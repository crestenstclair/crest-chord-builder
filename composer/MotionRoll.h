#pragma once
#include "Performance.h"
#include <juce_graphics/juce_graphics.h>

namespace crest::motion {
// Rendered pitches and gates, normalised to the full cycle including trailing silence.
class Roll {
  public:
    static Roll performed(const composer::PerformanceRender &clip) {
        Roll roll;
        roll.length = clip.totalTicks;
        for (const auto &note : clip.notes) {
            roll.low = std::min(roll.low, note.pitch);
            roll.high = std::max(roll.high, note.pitch);
            roll.notes.push_back({double(note.startTick), double(note.endTick), note.pitch});
        }
        return roll;
    }
    bool available() const { return length > 0 && !notes.empty(); }
    void draw(juce::Graphics &g, juce::Rectangle<float> box, juce::Colour colour) const {
        if (!available())
            return;
        const auto scaleX = box.getWidth() / length;
        const auto scaleY = (box.getHeight() - 2.f) / float(std::max(1, high - low));
        g.setColour(colour);
        for (const auto &n : notes) {
            float x = box.getX() + float(n.start * scaleX);
            float y = high == low ? box.getCentreY() - 1.f : box.getY() + float(high - n.pitch) * scaleY;
            g.fillRect(x, y, std::max(1.f, float((n.end - n.start) * scaleX)), 1.65f);
        }
    }

  private:
    struct Note { double start, end; int pitch; };
    std::vector<Note> notes;
    double length = 0.;
    int low = 127, high = 0;
};
} // namespace crest::motion
