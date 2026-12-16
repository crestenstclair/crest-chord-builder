#include "BankBrowser.h"

using namespace juce;
namespace crest {
namespace {
class Heart final : public Button {
  public:
    Heart() : Button("Favourite") { setMouseCursor(MouseCursor::PointingHandCursor); }
    void paintButton(Graphics &g, bool over, bool) override {
        Path p;
        p.startNewSubPath(8, 14);
        p.cubicTo(5, 11.5f, .5f, 8, .5f, 5);
        p.cubicTo(.5f, .6f, 5.5f, -.6f, 8, 3.4f);
        p.cubicTo(10.5f, -.6f, 15.5f, .6f, 15.5f, 5);
        p.cubicTo(15.5f, 8, 11, 11.5f, 8, 14);
        p.closeSubPath();
        p.applyTransform(AffineTransform::translation(getWidth() / 2.f - 8, getHeight() / 2.f - 7));
        const auto &ui = studio::theme(*this);
        g.setColour(getToggleState() || over ? ui.accent : ui.dim);
        if (getToggleState()) g.fillPath(p);
        else g.strokePath(p, PathStrokeType(over ? 1.7f : 1.15f));
    }
};
void styleLabel(Label &label, float height, bool bold = false) {
    label.setFont(studio::sans(height, bold));
    label.setInterceptsMouseClicks(false, false);
}
} // namespace

// The ListBox recycles this component for visible rows only. Decode the new
// source at bind time; painting never opens files or parses MIDI.
class BankBrowser::Row final : public Component, public SettableTooltipClient {
  public:
    explicit Row(BankBrowser &owner) : browser(owner) {
        addAndMakeVisible(heart);
        heart.setComponentID("bank.heart");
        heart.onClick = [this] { browser.toggleHeart(row); };
        setMouseCursor(MouseCursor::PointingHandCursor);
    }
    void bind(int number, bool active) {
        row = number;
        selected = active;
        name = browser.getNameForRow(row);
        setName(name);
        const auto [index, preset] = browser.matches[size_t(row)];
        if (preset) {
            detail = browser.presets[index].family;
            source.clear();
            roll = browser.rolls[index];
            setTooltip(detail + " / " + name);
        } else {
            const auto &m = browser.bank.motions[index];
            if (source != m.id) {
                source = m.id;
                if (m.embedded.isEmpty()) roll = motion::Roll::read(m.midi);
                else {
                    MemoryInputStream stream(m.embedded, false);
                    roll = motion::Roll::read(stream);
                }
            }
            auto &tags = browser.catalogue.tags(m);
            detail = m.path.isEmpty() ? m.family + (m.group.isEmpty() ? String{} : " / " + m.group)
                                      : m.path.joinIntoString(" / ");
            setTooltip(detail + "\n" + tags.genres.joinIntoString(", ") + "  " + tags.moods.joinIntoString(", "));
            heart.setToggleState(browser.catalogue.isFavourite(m), dontSendNotification);
            heart.setName("Favourite " + m.name);
            heart.setTooltip(heart.getToggleState() ? "Remove from Favourites" : "Add to Favourites");
        }
        heart.setVisible(!preset);
        resized();
        repaint();
    }
    void resized() override { heart.setBounds(getLocalBounds().removeFromRight(32)); }
    void paint(Graphics &g) override {
        const auto &ui = studio::theme(*this);
        g.setColour(selected ? ui.tint : ui.cell);
        g.fillRoundedRectangle(getLocalBounds().toFloat().reduced(0,1),4);
        auto box = getLocalBounds().reduced(9, 2);
        box.removeFromRight(26);
        auto thumbnail = box.removeFromLeft(jmin(192, box.getWidth() / 4)).reduced(1, 3);
        g.setColour(ui.bg);g.fillRect(thumbnail);
        if (roll.available())
            roll.draw(g, thumbnail.reduced(6).toFloat(), ui.accent);
        else {
            g.setColour(ui.dim);
            g.setFont(11.f);
            g.drawText("No MIDI preview", thumbnail, Justification::centredLeft);
        }
        box.removeFromLeft(13);
        g.setColour(ui.text);
        g.setFont(studio::sans(18,true));
        g.drawText(name, box.removeFromTop(21), Justification::centredLeft);
        g.setColour(ui.dim);
        g.setFont(studio::mono());
        g.drawText(detail, box, Justification::centredLeft);
    }
    void mouseDown(const MouseEvent &) override {
        dragging = false;
        browser.results.selectRow(row);
        browser.results.grabKeyboardFocus();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (dragging || source.isEmpty() || e.getDistanceFromDragStart() < 6) return;
        dragging = true;
        const auto file = browser.bank.motions[browser.matches[size_t(row)].index].dragFile();
        if (!file.existsAsFile()) {
            browser.hint.setText("Source MIDI file is missing from the bank.", dontSendNotification);
            return;
        }
        if (!DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, this))
            browser.hint.setText("The host could not start the MIDI drag.", dontSendNotification);
    }
    void mouseUp(const MouseEvent &e) override {
        if (!dragging && e.getNumberOfClicks() == 1 && getLocalBounds().contains(e.getPosition()))
            browser.audition(true);
    }
    void mouseDoubleClick(const MouseEvent &) override { browser.assign(row); }

  private:
    BankBrowser &browser;
    int row = -1;
    bool selected = false, dragging = false;
    String name, detail;
    String source;
    motion::Roll roll;
    Heart heart;
};

BankBrowser::BankBrowser(LocalBank source) : bank(std::move(source)), catalogue(bank) {
    for (auto *c : std::initializer_list<Component*>{&categories, &folders, &results, &query, &heading,
                                                       &count, &hint, &empty, &close, &timeline, &preview, &stop, &apply,
                                                       &selectionName})
        addAndMakeVisible(*c);
    for (auto &h : headers) { addAndMakeVisible(h); styleLabel(h, 13.f, true); }
    heading.setFont(studio::pixel(36));
    heading.setBorderSize({});heading.setJustificationType(Justification::centredLeft);
    styleLabel(count, 17.f);
    styleLabel(hint, 12.f);
    styleLabel(empty, 14.f);
    empty.setJustificationType(Justification::centred);
    query.setComponentID("bank.search");
    query.setName("Search library");
    query.setFont(studio::mono(15));
    query.onTextChange = [this] { rebuildItems(); };
    query.onEscapeKey = [this] { if (query.isEmpty()) { if (onClose) onClose(); } else query.clear(); };
    motion::styleList(results, "bank.items");
    results.setRowHeight(43);
    results.setModel(this);
    close.onClick = [this] { if (onClose) onClose(); };
    studio::primary(apply);
    apply.onClick = [this] { assign(results.getSelectedRow()); };
    addChildComponent(block);
    addChildComponent(favourite); favourite.onClick=[this]{toggleHeart(results.getSelectedRow());};
    block.onClick = [this] { if (onPreset) onPreset("block"); };
    selectionName.setComponentID("bank.selection");
    selectionName.setMouseCursor(MouseCursor::PointingHandCursor);
    preview.onClick = timeline.onClick = selectionName.onClick = [this] { audition(false); };
    stop.setComponentID("bank.stop");
    stop.onClick = [this] { stopPlayback(); };
    folders.onSelect = [this] { rebuildItems(); };
    addAndMakeVisible(openBands);
    openBands.onClick = [this] { chooseBands(); };
    openBands.setTooltip("Choose a MIDI folder and browse all its subfolders");
    categories.onSelect = [this](String value) {
        query.setText({}, false);
        filter.category = value;
        if (value == "Favourites") catalogue.reloadFavourites();
        rebuildFolders(value == "Articulations" ? StringArray{"Passages"} : StringArray{});
    };
    setOpaque(true);
    setWantsKeyboardFocus(true);
}
BankBrowser::~BankBrowser() { results.setModel(nullptr); }
void BankBrowser::chooseBands() {
    folderChooser = std::make_unique<FileChooser>("Choose your Bands folder", File::getSpecialLocation(File::userMusicDirectory));
    folderChooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories,
        [self = Component::SafePointer<BankBrowser>(this)](const FileChooser &chooser) {
            const auto folder = chooser.getResult();
            if (!self || !self->isVisible() || folder == File{}) return;
            try {
                self->bank.loadBands(folder);
                self->categories.setChoices(motion::categories, "Bands");
                self->categories.onSelect("Bands");
                const auto preference = LocalBank::bandsPreference();
                if (preference.getParentDirectory().createDirectory().failed() || !preference.replaceWithText(folder.getFullPathName()))
                    self->hint.setText("Folder available for this session only.", dontSendNotification);
            } catch (const std::exception &e) {
                self->hint.setText(e.what(), dontSendNotification);
            }
        });
}
void BankBrowser::showMotions(const Sketch &playable, int meter) {
    destination = playable;
    destination.perform = true;
    previewMeter = meter;
    presets = composer::performanceCatalog();
    auto current = bank.motions.end();
    if (!playable.templateMidi.empty()) {
        current = std::find_if(bank.motions.begin(), bank.motions.end(), [&](const auto &m) {
            if (m.name != playable.templateName || m.drums() != playable.midiDrums) return false;
            if (playable.midiPath.isNotEmpty() && playable.midiPath != m.bandPath()) return false;
            try { return m.bytes() == playable.templateMidi; }
            catch (const std::exception &) { return false; }
        });
    }
    if (!playable.templateMidi.empty() && current == bank.motions.end())
        presets.push_back({"import", "Imported", playable.templateName.toStdString()});
    rolls.clear();
    auto previewLane = playable;
    previewLane.perform = true;
    for (const auto &preset : presets) {
        previewLane.performance = preset.id;
        try {
            rolls.push_back(motion::Roll::performed(render(previewLane, 120, meter)));
        } catch (const std::exception &) {
            rolls.emplace_back();
        }
    }
    apply.setButtonText(playable.name.isEmpty() ? "Use in sketch" : "Apply to " + playable.name);
    apply.setTooltip(apply.getButtonText());
    filter = {};
    query.setText({}, false);
    query.setTextToShowWhenEmpty("Search this collection...", studio::theme(*this).dim);
    catalogue.reloadFavourites();
    StringArray initial;
    if (playable.performance == "import" && current != bank.motions.end()) {
        filter.category = current->isBand() ? "Bands" : "Library";
        initial = filter.foldersFor(*current);
    } else if (bank.motions.empty()) {
        filter.category = "Built-in";
    }
    categories.setChoices(motion::categories, filter.category);
    rebuildFolders(initial);
    for (int row = 0; row < getNumRows(); ++row) {
        const auto [i, preset] = matches[size_t(row)];
        const bool assigned = preset ? presets[i].id == playable.performance
                                     : playable.performance == "import" && current != bank.motions.end() && &bank.motions[i] == &*current;
        if (assigned) { results.selectRow(row); break; }
    }
    resized();
}
void BankBrowser::addMotion(size_t i) {
    const auto &m = bank.motions[i];
    if (!filter.acceptsCategory(m, catalogue)) return;
    auto path = filter.foldersFor(m);
    if (!filter.byTag()) {
        folders.add(path, {i});
        return;
    }
    path.insert(0, {});
    for (const auto &tag : filter.tagsFor(catalogue.tags(m))) {
        path.set(0, tag);
        folders.add(path, {i});
    }
}
void BankBrowser::rebuildFolders(const StringArray &initial) {
    favourite.setVisible(!builtIn());
    block.setVisible(true);
    folders.reset();
    if (filter.category == "Articulations")
        for (const auto &name : motion::articulations) folders.addFolder(name);
    if (builtIn() || filter.category == "All")
        for (size_t i = 0; i < presets.size(); ++i) folders.add({String(presets[i].family)}, {i, true});
    if (!builtIn())
        for (size_t i = 0; i < bank.motions.size(); ++i) addMotion(i);
    folders.show(initial);
}
void BankBrowser::rebuildItems() {
    matches.clear();
    const auto term = query.getText().trim();
    for (const auto &item : folders.items()) {
        if (term.isNotEmpty() && item.preset) {
            const auto &p = presets[item.index];
            if (!String(p.name + " " + p.family).containsIgnoreCase(term)) continue;
        } else if (term.isNotEmpty() && !filter.matches(bank.motions[item.index], catalogue, term)) continue;
        matches.push_back(item);
    }
    if (!builtIn()) {
        const auto start = std::find_if(matches.begin(), matches.end(), [](auto item) { return !item.preset; });
        std::stable_sort(start, matches.end(), [this](motion::Result left, motion::Result right) {
            const auto &a = bank.motions[left.index], &b = bank.motions[right.index];
            if (a.family != b.family) {
                if (a.family == "Performances" || b.family == "Performances") return a.family == "Performances";
                return a.family < b.family;
            }
            if (a.isBand() && a.path != b.path)
                return std::lexicographical_compare(a.path.begin(), a.path.end(), b.path.begin(), b.path.end(),
                    [](const auto &x, const auto &y) { return x.compareNatural(y) < 0; });
            if (a.group != b.group) return a.group.compareNatural(b.group) < 0;
            return a.name.compareNatural(b.name) < 0;
        });
        if (start - matches.begin() > 1 && filter.category == "All" && folders.path().isEmpty() && term.isEmpty())
            std::rotate(matches.begin() + 1, start, matches.end());
    }
    results.updateContent();
    results.deselectAllRows();
    if (!matches.empty()) results.selectRow(0);
    results.repaint();
    count.setText(String(int(matches.size())) + " pattern"
                  + (matches.size() == 1 ? "" : "s"), dontSendNotification);
    empty.setText(matches.empty() ? emptyMessage() : String{}, dontSendNotification);
    empty.setVisible(matches.empty());
    if (matches.empty()) selectedRowsChanged(-1);
    updateHeadings();
    resized();repaint();
}
String BankBrowser::emptyMessage() const {
    if (filter.byTag() && !catalogue.hasTagIndex())
        return "No tags available.";
    const auto path = folders.path();
    if (filter.category == "Articulations" && !path.isEmpty() && path[0] != "Passages")
        return path[0] + " is a playback articulation.\nNo source MIDI template in this bank.";
    if (filter.category == "Favourites" && query.isEmpty())
        return "No favourites here yet.\nClick a heart beside a motion to keep it.";
    return "No matches. Try a different name or category.";
}
void BankBrowser::updateHeadings() {
    heading.setText("Performances", dontSendNotification);
    headers[0].setText("BROWSE", dontSendNotification);
    headers[1].setText("FOLDERS", dontSendNotification);
    auto path = folders.path();
    path.insert(0, filter.category);
    headers[2].setText(path.joinIntoString("  /  "), dontSendNotification);
}
String BankBrowser::getNameForRow(int row) {
    if (!isPositiveAndBelow(row, getNumRows())) return {};
    const auto [i, preset] = matches[size_t(row)];
    return preset ? String(presets[i].name) : bank.motions[i].name;
}
Component *BankBrowser::refreshComponentForRow(int row, bool active, Component *old) {
    std::unique_ptr<Row> cell(static_cast<Row *>(old));
    if (!isPositiveAndBelow(row, getNumRows())) return nullptr;
    if (!cell) cell = std::make_unique<Row>(*this);
    cell->bind(row, active);
    return cell.release();
}
void BankBrowser::toggleHeart(int row) {
    if (!isPositiveAndBelow(row, getNumRows()) || matches[size_t(row)].preset) return;
    if (!catalogue.toggleFavourite(bank.motions[matches[size_t(row)].index])) {
        hint.setText("Could not save favourites to the local bank.", dontSendNotification);
        return;
    }
    if (filter.category == "Favourites") rebuildFolders(folders.path());
    else results.updateContent();
}
motion::Preview BankBrowser::renderSelection(int row) const {
    const auto [index, preset] = matches[size_t(row)];
    if (!preset) {
        const auto &track = bank.motions[index];
        return motion::Preview::forSketch(track.assignedTo(destination), previewMeter, bank.matchingGuitar(track));
    }
    auto lane = destination;
    lane.performance = presets[index].id;
    return motion::Preview::forSketch(lane, previewMeter);
}
void BankBrowser::selectedRowsChanged(int row) {
    stopPlayback();
    const bool valid = isPositiveAndBelow(row, getNumRows());
    favourite.setEnabled(valid && !matches[size_t(row)].preset);
    String help = "Click a row for a 3s preview  |  Click the roll to play in full";
    try {
        timeline.display(valid ? renderSelection(row) : motion::Preview{});
        const auto &part = timeline.selection;
        if (part.original) {
            help = "Original MIDI  /  " + String(part.clip.bpm, 2) + " BPM";
            if (part.estimated) help += "  /  Estimated chords";
            help += "  |  Click the roll to play in full";
        }
    } catch (const std::exception &e) {
        timeline.display({});
        help = e.what();
    }
    hint.setText(help, dontSendNotification);
    selectionName.setButtonText(getNameForRow(row));
    selectionName.setTooltip("Play full performance: " + getNameForRow(row));
    selectionName.setEnabled(timeline.isEnabled());
    preview.setEnabled(timeline.isEnabled());
    apply.setEnabled(valid && timeline.selection.clip.totalTicks > 0);
    repaint();
}
void BankBrowser::audition(bool sample) {
    if (!timeline.isEnabled() || !onPreview) return;
    playbackId = onPreview(timeline.selection, sample);
}
void BankBrowser::stopPlayback() {
    if (playbackId && onStop) onStop();
    playbackId = 0;
    timeline.setPosition(-1, -1);
}
void BankBrowser::updatePlayback(uint32_t id, int slot, double seconds) {
    if (!id || id != playbackId) {
        timeline.setPosition(-1, -1);
        return;
    }
    const auto tick = roundToInt(seconds * timeline.selection.clip.bpm * composer::performancePPQ / 60.);
    timeline.setPosition(slot, tick);
}
void BankBrowser::assign(int row) {
    if (!isPositiveAndBelow(row, getNumRows())) return;
    const auto [i, preset] = matches[size_t(row)];
    if (preset) { if (onPreset) onPreset(presets[i].id); }
    else if (onMotion) onMotion(bank.motions[i]);
}
bool BankBrowser::keyPressed(const KeyPress &k) {
    if (k == KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    if (k == KeyPress::spaceKey) { audition(false); return true; }
    return false;
}
void BankBrowser::resized() {
    auto area = getLocalBounds();auto top=area.removeFromTop(59);
    close.setBounds(top.removeFromRight(61).withSizeKeepingCentre(61,34));
    openBands.setBounds(top.removeFromRight(148).withSizeKeepingCentre(130,34));
    heading.setBounds(top.removeFromLeft(248).withTrimmedTop(16));count.setBounds(top.withTrimmedTop(16));
    area.removeFromTop(12);auto search=area.removeFromTop(34);query.setBounds(search.removeFromLeft(340));
    hint.setBounds(search);hint.setJustificationType(Justification::centredRight);
    area.removeFromTop(12);auto foot=area.removeFromBottom(34);area.removeFromBottom(12);
    block.setBounds(foot.removeFromRight(120).reduced(2,0));
    apply.setBounds(foot.removeFromRight(165).reduced(2,0));
    stop.setBounds(foot.removeFromRight(66).reduced(2,0));
    preview.setBounds(foot.removeFromRight(96).reduced(2,0));
    if(!builtIn()) favourite.setBounds(foot.removeFromRight(110).reduced(2,0));
    selectionName.setBounds(foot.withTrimmedLeft(89).withTrimmedRight(8));
    timeline.setBounds(area.removeFromBottom(jlimit(82, 130, area.getHeight() / 5)));
    area.removeFromBottom(12);
    const int w = area.getWidth();
    int widths[]{w * 16 / 100, w * 32 / 100, w};
    ListBox *columns[]{&categories, &folders, &results};
    for (int i = 0; i < 3; ++i) {
        auto column = area.removeFromLeft(jmin(widths[i], area.getWidth()));
        if (i != 2) column.removeFromRight(12);
        auto *list = columns[i];
        if (i == 0) column.setHeight(jmin(column.getHeight(), 49 + list->getRowHeight() * list->getListBoxModel()->getNumRows()));
        wells[i]=column;column.reduce(14,12);
        headers[size_t(i)].setBounds(column.removeFromTop(22));
        columns[i]->setBounds(column);
        if (column.getHeight() > 0 && list->getSelectedRow() >= 0)
            list->scrollToEnsureRowIsOnscreen(list->getSelectedRow());
    }
    empty.setBounds(results.getBounds().reduced(12));
}
void BankBrowser::paint(Graphics &g) {
    const auto &ui = studio::theme(*this);
    g.fillAll(ui.bg);
    ui.caption(g,"PERFORMANCE BROWSER   /   TARGET: "+destination.name.toUpperCase(),getLocalBounds().removeFromTop(16),ui.accent);
    for(auto well:wells) if(!well.isEmpty()) ui.surface(g,well);
    ui.caption(g,"SELECTION",getLocalBounds().removeFromBottom(34).removeFromLeft(89));
}
} // namespace crest
