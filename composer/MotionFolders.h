#pragma once
#include "MotionColumn.h"

namespace crest::motion {
struct Result {
    size_t index;
    bool preset = false;
    bool operator==(const Result &) const = default;
};

// ListBox only draws visible rows. A folder keeps the results of the entire
// subtree, including files placed directly beside its child folders.
class Folders final : private juce::ListBoxModel, public juce::ListBox {
    struct Node {
        juce::String name;
        int parent, depth;
        std::vector<int> children;
        std::vector<Result> items;
        bool open = false;
    };
    std::vector<Node> nodes;
    std::vector<int> visible;
    int selected = 0;
    bool replacing = false;

  public:
    Folders() : ListBox("Folders") {
        styleList(*this, "bank.folders");
        reset();
        setModel(this);
    }
    ~Folders() override { setModel(nullptr); }
    std::function<void()> onSelect;
    const std::vector<Result> &items() const { return nodes[size_t(selected)].items; }
    juce::StringArray path() const {
        juce::StringArray names;
        for (int i = selected; i; i = nodes[size_t(i)].parent) names.insert(0, nodes[size_t(i)].name);
        return names;
    }
    void reset() {
        nodes.clear();
        nodes.push_back({"All folders", 0, 0, {}, {}, true});
        selected = 0;
        visible = {0};
    }
    void addFolder(const juce::String &name) { child(0, name); }
    void add(const juce::StringArray &names, Result item) {
        // A pattern can be listed under several tags. Count it once at the root.
        auto &all = nodes.front().items;
        if (all.empty() || all.back() != item) all.push_back(item);
        int parent = 0;
        for (const auto &name : names) {
            parent = child(parent, name);
            nodes[size_t(parent)].items.push_back(item);
        }
    }
    void show(const juce::StringArray &initial) {
        for (auto &node : nodes)
            std::sort(node.children.begin(), node.children.end(), [this](int a, int b) {
                const auto &first = nodes[size_t(a)].name, &second = nodes[size_t(b)].name;
                if (first == "Performances" || second == "Performances") return second != "Performances";
                return first.compareNatural(second) < 0;
            });
        int id = 0;
        for (const auto &name : initial) {
            const int next = findChild(id, name);
            if (next < 0) break;
            nodes[size_t(id)].open = true;
            id = next;
        }
        choose(id, true);
    }
    bool keyPressed(const juce::KeyPress &key) override {
        auto &node = nodes[size_t(selected)];
        if (key == juce::KeyPress::leftKey) {
            if (selected && node.open) choose(selected, false);
            else choose(node.parent, true);
        } else if (key == juce::KeyPress::rightKey) {
            if (!node.children.empty()) choose(node.open ? node.children.front() : selected, true);
        } else return ListBox::keyPressed(key);
        return true;
    }
  private:
    int findChild(int parent, const juce::String &name) const {
        for (int i : nodes[size_t(parent)].children)
            if (nodes[size_t(i)].name == name) return i;
        return -1;
    }
    int child(int parent, const juce::String &name) {
        const int existing = findChild(parent, name);
        if (existing >= 0) return existing;
        const auto id = int(nodes.size());
        nodes[size_t(parent)].children.push_back(id);
        nodes.push_back({name, parent, nodes[size_t(parent)].depth + 1, {}, {}});
        return id;
    }
    void flatten() {
        visible.clear();
        std::vector<int> stack{0};
        while (!stack.empty()) {
            const auto id = stack.back();
            stack.pop_back();
            visible.push_back(id);
            const auto &node = nodes[size_t(id)];
            if (node.open) stack.insert(stack.end(), node.children.rbegin(), node.children.rend());
        }
    }
    void choose(int id, bool expand) {
        juce::ScopedValueSetter<bool> block(replacing, true);
        selected = id;
        auto &node = nodes[size_t(id)];
        node.open = !id || (expand && !node.children.empty());
        flatten();
        updateContent();
        const auto row = int(std::find(visible.begin(), visible.end(), id) - visible.begin());
        selectRow(row);
        if (node.open && row + 1 < getNumRows()) scrollToEnsureRowIsOnscreen(row + 1);
        scrollToEnsureRowIsOnscreen(row);
        repaint();
        if (onSelect) onSelect();
    }
    int getNumRows() override { return int(visible.size()); }
    juce::String getNameForRow(int row) override {
        if (!juce::isPositiveAndBelow(row, getNumRows())) return {};
        return nodes[size_t(visible[size_t(row)])].name;
    }
    juce::String getTooltipForRow(int row) override { return getNameForRow(row); }
    void selectedRowsChanged(int row) override {
        if (replacing || !juce::isPositiveAndBelow(row, getNumRows())) return;
        const auto id = visible[size_t(row)];
        // Mouse selection is handled by listBoxItemClicked so re-click can fold.
        if (!isMouseButtonDown(true)) choose(id, true);
    }
    void listBoxItemClicked(int row, const juce::MouseEvent &event) override {
        if (!juce::isPositiveAndBelow(row, getNumRows()) || event.getNumberOfClicks() > 1) return;
        const auto id = visible[size_t(row)];
        const auto &node = nodes[size_t(id)];
        const bool fold = node.open && (selected == id || event.x < indent(node, getWidth()) + 22);
        choose(id, !fold);
    }
    static int indent(const Node &node, int width) {
        return juce::jmin(width / 3, juce::jmax(0, node.depth - 1) * 15) + 4;
    }
    void paintListBoxItem(int row, juce::Graphics &g, int w, int h, bool active) override {
        if (!juce::isPositiveAndBelow(row, getNumRows())) return;
        const auto &ui = studio::theme(*this);
        const auto &node = nodes[size_t(visible[size_t(row)])];
        g.setColour(active ? ui.tint : ui.cell);
        g.fillRoundedRectangle(0, 1, float(w), float(h - 3), 4);
        auto box = juce::Rectangle<int>(w, h).withTrimmedLeft(indent(node, w)).withTrimmedRight(6);
        g.setFont(studio::icons(17));
        g.setColour(active || node.open ? ui.accent : ui.dim);
        auto arrow = box.removeFromLeft(18);
        if (node.depth && !node.children.empty())
            g.drawText(juce::String::charToString(node.open ? 0xe5cf : 0xe5cc), arrow, juce::Justification::centred, false);
        g.setFont(studio::icons(19));
        g.drawText(juce::String::charToString(node.open || active ? 0xe2c8 : 0xe2c7),
                   box.removeFromLeft(22), juce::Justification::centred);
        g.setFont(studio::mono(13));
        g.setColour(ui.dim);
        g.drawText(juce::String(int(node.items.size())), box.removeFromRight(36), juce::Justification::centredRight);
        g.setFont(studio::sans(16, active));
        g.setColour(active ? ui.accent : ui.text);
        g.drawText(node.name, box.withTrimmedLeft(4), juce::Justification::centredLeft);
    }
};
} // namespace crest::motion
