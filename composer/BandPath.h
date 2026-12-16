#pragma once
#include "MotionFilter.h"
#include "WorkspaceStyle.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace crest::motion {
// A prefix is a valid selection in its own right. Only the next level's
// children depend on it; no fixed number of folders or columns is required.
class BandPath final : public juce::Component {
  public:
    std::function<void(juce::StringArray)> onSelect;
    void show(const LocalBank &bank, const juce::StringArray &path) {
        selected = path;
        Filter prefix;
        int depth = 0;
        while (depth <= path.size()) {
            auto values = children(bank, prefix);
            if (values.isEmpty()) break;
            if (depth == int(levels.size())) addLevel(depth);
            auto &box = *levels[size_t(depth)];
            box.clear(juce::dontSendNotification);
            box.addItem("All " + title(depth).toLowerCase(), 1);
            box.addItemList(values, 2);
            box.setSelectedId(values.indexOf(path[depth]) + 2, juce::dontSendNotification);
            prefix.path.add(path[depth++]);
        }
        levels.resize(size_t(depth));
        setSize(getWidth(), depth * rowHeight);
        resized();
        repaint();
    }
    void resized() override {
        for (int i = 0; i < int(levels.size()); ++i)
            levels[size_t(i)]->setBounds(2, rowHeight * i + 19, getWidth() - 4, 32);
    }
    void paint(juce::Graphics &g) override {
        for (int i = 0; i < int(levels.size()); ++i)
            studio::theme(*this).caption(g, title(i).toUpperCase(), {2, i * rowHeight, getWidth() - 4, 18});
    }
  private:
    static constexpr int rowHeight = 58;
    static juce::String title(int depth) {
        static const juce::StringArray names{"Bands", "Songs", "Parts", "Sections", "Instruments"};
        return depth < names.size() ? names[depth] : "Folders " + juce::String(depth - 4);
    }
    static juce::StringArray children(const LocalBank &bank, const Filter &prefix) {
        juce::StringArray values;
        for (const auto &motion : bank.motions)
            if (prefix.inPath(motion) && motion.path.size() > prefix.path.size())
                values.addIfNotAlreadyThere(motion.path[prefix.path.size()]);
        if (prefix.path.size() != 4) values.sortNatural();
        return values;
    }
    void addLevel(int depth) {
        auto &box = *levels.emplace_back(std::make_unique<juce::ComboBox>());
        box.setComponentID("bank.level." + juce::String(depth));
        box.setName(title(depth));
        box.onChange = [this, depth] {
            const auto &level = *levels[size_t(depth)];
            auto next = selected;
            next.removeRange(depth, next.size() - depth);
            if (level.getSelectedId() > 1) next.add(level.getText());
            if (onSelect) onSelect(next);
        };
        addAndMakeVisible(box);
    }
    juce::StringArray selected;
    std::vector<std::unique_ptr<juce::ComboBox>> levels;
};
} // namespace crest::motion
