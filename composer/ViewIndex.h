#pragma once
#include "WorkspaceStyle.h"

namespace crest {
class ViewIndex final : public juce::Component {
  public:
    using Action = std::pair<juce::String, std::function<void()>>;
    ViewIndex() {
        setFocusContainerType(FocusContainerType::keyboardFocusContainer);
        addAndMakeVisible(back);
        back.onClick = [this] { setVisible(false); };
    }
    void addGroup(juce::String title, int icon, std::initializer_list<Action> actions) {
        groups.push_back({std::move(title), icon, {}});
        auto &group = groups.back();
        for (auto &[name, action] : actions) {
            auto button = std::make_unique<juce::TextButton>(name);
            button->onClick = [this, run = action] { setVisible(false); run(); };
            addAndMakeVisible(*button);
            group.items.push_back(std::move(button));
        }
    }
    void addToggle(juce::String label, bool &visible, std::function<void()> run) {
        auto button = std::make_unique<juce::TextButton>("Show " + label);
        button->onClick = [this, item = button.get(), label, &visible, run] {
            setVisible(false);
            visible = !visible;
            item->setButtonText((visible ? "Hide " : "Show ") + label);
            run();
        };
        addAndMakeVisible(*button);
        groups.back().items.push_back(std::move(button));
    }
    void open() {
        setVisible(true);
        toFront(false);
        if (isShowing()) enterModalState(true);
    }
    bool keyPressed(const juce::KeyPress &key) override {
        if (key != juce::KeyPress::escapeKey) return false;
        setVisible(false);
        return true;
    }
    void resized() override {
        if (groups.empty()) return;
        auto area = panel().reduced(24);
        back.setBounds(area.removeFromTop(38).removeFromRight(94));
        area.removeFromTop(22);
        const int width = (area.getWidth() + 16) / int(groups.size());
        for (auto &group : groups) {
            group.well = area.removeFromLeft(width - 16);
            area.removeFromLeft(16);
            auto rows = group.well.reduced(12).withTrimmedTop(66);
            for (auto &item : group.items) {
                item->setBounds(rows.removeFromTop(58));
                rows.removeFromTop(9);
            }
        }
    }
    void paint(juce::Graphics &g) override {
        const auto &ui = studio::theme(*this);
        g.fillAll(ui.bg.withAlpha(.8f));
        ui.surface(g, panel(), ui.bg);
        g.setColour(ui.text);
        g.setFont(studio::pixel(36));
        g.drawText("All views", panel().reduced(24).removeFromTop(38), juce::Justification::centredLeft);
        bool warm = false;
        for (const auto &group : groups) {
            ui.surface(g, group.well);
            auto head = group.well.reduced(16, 0).removeFromTop(66);
            g.setColour(ui.line);
            g.fillRect(head.removeFromBottom(1));
            g.setColour(warm ? ui.peach : ui.accent);
            g.setFont(studio::icons(26));
            g.drawText(juce::String::charToString(group.icon), head.removeFromLeft(39), juce::Justification::centredLeft);
            g.setColour(ui.text);
            g.setFont(studio::pixel(27));
            g.drawFittedText(group.title, head, juce::Justification::centredLeft, 1);
            warm = !warm;
        }
    }

  private:
    struct Group {
        juce::String title;
        int icon;
        std::vector<std::unique_ptr<juce::TextButton>> items;
        juce::Rectangle<int> well;
    };
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre(1384, 466); }
    std::vector<Group> groups;
    juce::TextButton back{"Back"};
};
} // namespace crest
