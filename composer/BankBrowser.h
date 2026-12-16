#pragma once
#include "BandPath.h"
#include "MotionColumn.h"
#include "MotionFilter.h"
#include "MotionRoll.h"
#include "Sketch.h"

namespace crest {
class BankBrowser final : public juce::Component, private juce::ListBoxModel {
  public:
    explicit BankBrowser(LocalBank);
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
    void chooseBands();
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
    void selectedRowsChanged(int row) override {
        favourite.setEnabled(juce::isPositiveAndBelow(row, getNumRows()) && !matches[size_t(row)].preset);
        repaint();
    }

    LocalBank bank;
    motion::Catalogue catalogue;
    bool builtIn() const { return filter.category == "Built-in"; }
    bool bands() const { return filter.category == "Bands"; }
    std::vector<composer::PerformanceInfo> presets;
    std::vector<motion::Roll> rolls;
    motion::Filter filter;
    juce::String targetName;
    struct Result {
        size_t index;
        bool preset = false;
    };
    std::vector<Result> matches;
    motion::BandPath bandPath;
    juce::Viewport bandViewport;
    juce::TextButton openBands{"Open Bands..."};
    std::unique_ptr<juce::FileChooser> folderChooser;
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
