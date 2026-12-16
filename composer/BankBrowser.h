#pragma once
#include "MotionFilter.h"
#include "MotionFolders.h"
#include "MotionPreview.h"

namespace crest {
class BankBrowser final : public juce::Component, private juce::ListBoxModel {
  public:
    explicit BankBrowser(LocalBank);
    ~BankBrowser() override;
    std::function<void()> onClose;
    std::function<void(const BankMotion &)> onMotion;
    std::function<void(const std::string &)> onPreset;
    std::function<uint32_t(motion::Preview &, bool sample)> onPreview;
    std::function<juce::File(const juce::String &, composer::PerformanceRender)> prepareDrag;
    std::function<void()> onStop;
    void updatePlayback(uint32_t id, int slot, double seconds);
    void showMotions(const Sketch &playable, int meter, const harmony::Chord &candidate = {});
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
    void assign(int row);
    void audition(bool sample);
    void stopPlayback();
    motion::Preview renderSelection(int row) const;
    int getNumRows() override { return int(matches.size()); }
    juce::String getNameForRow(int) override;
    void paintListBoxItem(int, juce::Graphics &, int, int, bool) override {}
    juce::Component *refreshComponentForRow(int, bool, juce::Component *) override;
    void returnKeyPressed(int row) override { assign(row); }
    void selectedRowsChanged(int row) override;

    LocalBank bank;
    motion::Catalogue catalogue;
    bool builtIn() const { return filter.category == "Built-in"; }
    std::vector<composer::PerformanceInfo> presets;
    harmony::Chord referenceChord;
    motion::Filter filter;
    Sketch destination;
    int previewMeter = 4;
    uint32_t playbackId = 0;
    motion::PreviewRoll timeline;
    motion::PreviewName selectionName;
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
    juce::TextButton close{"Close"}, apply{"Use in sketch"}, preview{"Play full"}, stop{"Stop"};
    juce::TextButton block{"Block chords"};
};
} // namespace crest
