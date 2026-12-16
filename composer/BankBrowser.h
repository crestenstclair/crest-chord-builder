#pragma once
#include "MotionFilter.h"
#include "MotionFolders.h"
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
    void rebuildFolders(const juce::StringArray &initial = {});
    void addMotion(size_t index);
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
    std::vector<composer::PerformanceInfo> presets;
    std::vector<motion::Roll> rolls;
    motion::Filter filter;
    juce::String targetName;
    std::vector<motion::Result> matches;
    motion::Folders folders;
    juce::TextButton openBands{"Open Bands..."};
    std::unique_ptr<juce::FileChooser> folderChooser;
    motion::Column categories{"bank.categories"};
    juce::ListBox results;
    juce::TextEditor query;
    juce::Label heading, count, hint, empty;
    std::array<juce::Label, 3> headers;
    std::array<juce::Rectangle<int>,3> wells;
    juce::TextButton favourite{juce::String::fromUTF8("♡ Favourite")};
    juce::TextButton close{"Close"}, apply{"Use in sketch"}, preview{"Audition"};
    juce::TextButton block{"Block chords"};
};
} // namespace crest
