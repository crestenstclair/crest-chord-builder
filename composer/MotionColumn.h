#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "WorkspaceStyle.h"

namespace crest::motion {
inline const auto chrome=studio::bg, surface=studio::cell, line=studio::line, text=studio::text,
    dim=studio::dim, teal=studio::lime, darkText=studio::dark, selectedRow=studio::plum;

inline void styleList(juce::ListBox &list, const juce::String &id) {
    list.setName(id);
    list.setComponentID(id);
    list.setColour(juce::ListBox::backgroundColourId, studio::panel);
    list.setColour(juce::ListBox::outlineColourId, line);
    list.setOutlineThickness(0);
    list.setRowHeight(35);
    list.setMultipleSelectionEnabled(false);
    list.getViewport()->setScrollBarThickness(6);
    list.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, dim.withAlpha(.42f));
}

class Column final : private juce::ListBoxModel, public juce::ListBox {
  public:
    explicit Column(const juce::String &id) : ListBox(id) { styleList(*this, id); setModel(this); }
    ~Column() override { setModel(nullptr); }
    juce::String setChoices(juce::StringArray values, const juce::String &preferred) {
        juce::ScopedValueSetter<bool> block(replacing, true);
        choices = std::move(values);
        updateContent();
        int row = choices.indexOf(preferred);
        if (row < 0) row = choices.isEmpty() ? -1 : 0;
        selectRow(row);
        if (row >= 0) scrollToEnsureRowIsOnscreen(row);
        repaint();
        return choices[row];
    }
    std::function<void(juce::String)> onSelect;
  private:
    int getNumRows() override { return choices.size(); }
    juce::String getNameForRow(int row) override { return choices[row]; }
    void selectedRowsChanged(int row) override {
        if (!replacing && juce::isPositiveAndBelow(row, choices.size()) && onSelect) onSelect(choices[row]);
    }
    void paintListBoxItem(int row, juce::Graphics &g, int w, int h, bool selected) override {
        g.setColour(selected ? teal : surface);
        g.fillRoundedRectangle(0,1,float(w),float(h-4),4);
        g.setColour(selected ? darkText : text);
        g.setFont(studio::sans(17));
        g.drawFittedText(choices[row], 11, 1, w - 24, h - 2, juce::Justification::centredLeft, 1, .88f);
    }
    bool replacing = false;
    juce::StringArray choices;
};
} // namespace crest::motion
