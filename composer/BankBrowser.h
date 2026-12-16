#pragma once
#include "MotionColumn.h"
#include "MotionFilter.h"
#include "MotionRoll.h"
#include "Sketch.h"

namespace crest {
class BankBrowser final : public juce::Component, private juce::ListBoxModel {
  public:
    explicit BankBrowser(const LocalBank &);
    ~BankBrowser() override;
    std::function<void()> onClose;
    std::function<void(const BankMotion &, bool previewOnly)> onMotion;
    std::function<void(const std::string &, bool previewOnly)> onPreset;
    void showMotions(const Sketch &playable, int meter);
    void resized() override;
    void paint(juce::Graphics &) override;
    bool keyPressed(const juce::KeyPress &) override;

  private:
    class Row;
    void rebuildBranches();
    void rebuildGroups();
    void rebuildItems();
    void updateHeadings();
    juce::String emptyMessage() const;
    void toggleHeart(int row);
    void use(int row, bool previewOnly);
    int getNumRows() override { return int(matches.size()); }
    juce::String getNameForRow(int) override;
    void paintListBoxItem(int, juce::Graphics &, int, int, bool) override {}
    juce::Component *refreshComponentForRow(int, bool, juce::Component *) override;
    void returnKeyPressed(int row) override { use(row, false); }
    void selectedRowsChanged(int) override { repaint(); }

    const LocalBank &bank;
    motion::Catalogue catalogue;
    bool builtIn() const { return filter.category == "Built-in"; }
    std::vector<composer::PerformanceInfo> presets;
    std::vector<motion::Roll> rolls;
    motion::Filter filter;
    juce::String targetName;
    std::vector<int> matches;
    motion::Column categories{"bank.categories"}, branches{"bank.families"}, groups{"bank.groups"};
    juce::ListBox results;
    juce::TextEditor query;
    juce::Label heading, count, hint, empty;
    std::array<juce::Label, 4> headers;
    std::array<juce::Rectangle<int>,4> wells;
    juce::TextButton favourite{juce::String::fromUTF8("♡ Favourite")};
    juce::TextButton close{"Close"}, apply{"Use in sketch"}, preview{"Audition"};
    juce::TextButton block{"Block chords"};
};
} // namespace crest
