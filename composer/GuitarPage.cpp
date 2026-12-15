#include "GuitarPage.h"
#include "StudioPad.h"

namespace crest {
using namespace juce;
using namespace guitar;
namespace {
void caption(Graphics &g, String text, Rectangle<int> area, Colour ink = studio::dim) {
    g.setColour(ink);
    g.setFont(FontOptions(11.f, Font::bold));
    g.drawText(text, area, Justification::centredLeft, true);
}
bool sameChord(const harmony::Chord &a, const harmony::Chord &b) {
    return a.pitches == b.pitches && a.name == b.name && a.root == b.root;
}
} // namespace
void GuitarCard::update(const Slot *item, bool active) {
    selected = active;
    occupied = item != nullptr;
    quarterBars = item ? item->quarterBars : 4;
    auto chord = item ? item->chord : harmony::Chord{};
    if (chord.pitches != source.pitches || chord.root != source.root)
        alternatives = suggestedGrips(chord);
    source = std::move(chord);
    saved = item ? item->guitarGrip : std::nullopt;
    sheet = item ? sheetChord(*item, alternatives) : SheetChord{"Empty", {}};
    setButtonText(String(number) + ". " + sheet.name);
    setTooltip("Slot " + String(number) + ": " + sheet.name +
               (sheet.grip ? "   /   " + fretText(*sheet.grip) : String{}));
    repaint();
}
void GuitarCard::paintButton(Graphics &g, bool hot, bool) {
    auto b = getLocalBounds();
    studio::surface(g, b, selected || hot ? studio::cell : studio::panel, selected ? studio::lime : studio::line);
    b.reduce(11, 10);
    auto meta = b.removeFromTop(16);
    studio::caption(g, studio::index(number), meta);
    studio::caption(g,
                    saved        ? "SAVED"
                    : sheet.grip ? "AUTO"
                    : sheet.rest ? "REST"
                    : occupied   ? "NO GRIP"
                                 : "EMPTY",
                    meta, saved ? studio::lime : studio::dim, Justification::centredRight);
    g.setFont(studio::sans(23, true));
    g.setColour(studio::text);
    g.drawFittedText(sheet.name.replace("b", String::fromUTF8("♭")).replace("#", String::fromUTF8("♯")),
                     b.removeFromTop(34), Justification::centredLeft, 1);
    if (sheet.grip)
        drawGrip(g, b, *sheet.grip, sheet.root, labels, studio::lime);
    else {
        g.setColour(studio::dim);
        g.setFont(studio::sans(occupied ? 20.f : 25.f, true));
        auto duration = quarterBars == 2 ? String::fromUTF8("½ bar")
                                         : String(quarterBars * .25) + (quarterBars == 4 ? " bar" : " bars");
        g.drawFittedText(sheet.rest ? duration : occupied ? "No grip" : "+", b, Justification::centred, 2);
    }
}
NeckMap GuitarPage::Neck::map() const { return {getLocalBounds().toFloat(), firstFret}; }
void GuitarPage::Neck::paint(Graphics &g) {
    g.fillAll(studio::bg);
    map().draw(g, view, preview.value_or(draft), labels, false);
    if (preview) {
        g.setColour(studio::aqua);
        for (int s = 0; s < int(preview->size()); ++s) {
            const int f = (*preview)[s];
            if (f < firstFret || f > firstFret + 12 || pins[s] == f)
                continue;
            auto box = map().cell(s, f);
            const float h = std::min(23.f, box.getHeight() - 3);
            g.drawRoundedRectangle(box.withSizeKeepingCentre(h + 8, h + 2), (h + 2) / 2, 1.6f);
        }
    }
    if (hasKeyboardFocus(false)) {
        g.setColour(studio::aqua);
        g.drawRoundedRectangle(map().cell(string, fret).reduced(2), 3, 1);
    }
}
void GuitarPage::Neck::mouseDown(const MouseEvent &e) {
    if (auto cell = map().positionAt(e.position)) {
        std::tie(string, fret) = *cell;
        onFret(string, fret);
    }
}
bool GuitarPage::Neck::keyPressed(const KeyPress &key) {
    if (key == KeyPress::upKey)
        string = std::min(5, string + 1);
    else if (key == KeyPress::downKey)
        string = std::max(0, string - 1);
    else if (key == KeyPress::leftKey)
        fret = std::max(firstFret, fret - 1);
    else if (key == KeyPress::rightKey)
        fret = std::min(firstFret + 12, fret + 1);
    else if (key == KeyPress::spaceKey || key == KeyPress::returnKey)
        onFret(string, fret);
    else
        return false;
    repaint();
    return true;
}
void GuitarPage::GripMenu::paint(Graphics &g) {
    studio::surface(g, getLocalBounds(), isEnabled() ? studio::lime : studio::cell);
    g.setColour(isEnabled() ? studio::dark : studio::dim);
    g.setFont(studio::sans(16, true));
    g.drawText(isEnabled() ? "Choose from " + String(getNumItems()) + String::fromUTF8("…") : String("No matches"),
               getLocalBounds(), Justification::centred);
}
GuitarPage::GuitarPage() {
    addChildComponent(gallery);
    suggestions.onBrowse = [this] {
        gallery.open(choices, cards[slot].source.pitches.empty() ? displayedChord : cards[slot].source, neck.labels,
                     suggestions.getSelectedId() - 1);
        gallery.setVisible(true);
        gallery.toFront(true);
        onBrowseChanged();
    };
    gallery.onBack = [this] { closeGallery(); };
    gallery.onChoose = [this](int i) {
        chooseGrip(i);
        closeGallery();
    };
    setComponentID("guitar-page");
    neck.setName("Fretboard: arrows move, space toggles the note");
    neck.setComponentID("guitar-neck");
    neck.setWantsKeyboardFocus(true);
    neck.setMouseCursor(MouseCursor::PointingHandCursor);
    addAndMakeVisible(neck);
    addAndMakeVisible(modeHint);
    modeHint.setComponentID("guitar-mode-hint");
    modeHint.setFont(studio::sans(19, true));
    modeHint.setColour(Label::textColourId, studio::text);
    modeHint.setTooltip("The parent key supplies the scale notes; the shown root is interval 1. Click a fret to pin "
                        "it. Outlines show the suggested grip.");
    neck.onFret = [this](int string, int fret) { editFret(string, fret); };
    for (int i = 0; i < slotLimit; ++i) {
        addAndMakeVisible(cards[i]);
        cards[i].number = i + 1;
        cards[i].setComponentID("guitar-slot-" + String(i + 1));
        cards[i].onClick = [this, i] { onSelectSlot(i); };
    }
    for (auto *b : {&clear, &revert, &listen, &saveGrip, &range, &pdf, &previous, &next})
        addAndMakeVisible(*b);
    addChildComponent(saveDrawn);
    clear.setTooltip("Start a freestyle grip with all six strings muted");
    clear.onClick = [this] {
        neck.pins = neck.draft = silentGrip;
        rebuildChoices();
        auditionDisplayed();
    };
    revert.onClick = [this] { resetDraft(); };
    listen.onClick = [this] { auditionDisplayed(); };
    saveGrip.onClick = [this] { saveDisplayed(displayedGrip()); };
    saveDrawn.onClick = [this] { saveDisplayed(neck.draft); };
    saveDrawn.setTooltip("Keep only the notes you drew instead of the suggested voicing");
    saveGrip.setColour(TextButton::buttonColourId, studio::lime);
    saveGrip.setColour(TextButton::textColourOffId, studio::dark);
    range.setTooltip("Switch between frets 0-12 and 12-24");
    range.onClick = [this] {
        neck.firstFret = neck.firstFret ? 0 : 12;
        neck.fret = neck.firstFret;
        updateInspector();
    };
    for (auto *button : {&noteNames, &intervals}) {
        addAndMakeVisible(*button);
        button->setRadioGroupId(1);
        button->setClickingTogglesState(true);
        button->setColour(TextButton::textColourOnId, studio::dark);
    }
    noteNames.setTooltip("Label strings and frets with note names");
    intervals.setTooltip("Show intervals from the displayed fretboard root and each chord box's own root");
    noteNames.onClick = [this] { setLabelMode(LabelMode::notes); };
    intervals.onClick = [this] { setLabelMode(LabelMode::intervals); };
    setLabelMode(defaultLabels);
    pdf.onClick = [this] { onSheetPdf(neck.firstFret, neck.labels); };
    addAndMakeVisible(suggestions);
    suggestions.setComponentID("guitar-voicings");
    suggestions.setName("Suggested voicings");
    suggestions.onChange = [this] { chooseGrip(suggestions.getSelectedId() - 1); };
    previous.setComponentID("previous-grip");
    next.setComponentID("next-grip");
    previous.setTooltip("Hear the previous matching voicing");
    next.setTooltip("Hear the next matching voicing");
    previous.onClick = [this] { stepGrip(-1); };
    next.onClick = [this] { stepGrip(1); };
}
void GuitarPage::setContext(int row, const Sketch &sketch, int column, bool discardDraft) {
    if (discardDraft)
        closeGallery();
    const Slot *item = column < int(sketch.slots.size()) ? &sketch.slots[column] : nullptr;
    auto &card = cards[column];
    const bool changed = discardDraft || lane != row || slot != column || card.occupied != bool(item) ||
                         (item && (!sameChord(card.source, item->chord) || card.saved != item->guitarGrip));
    const bool scaleChanged = sketch.scale.tonic != neck.scale.tonic || sketch.scale.mode != neck.scale.mode;
    lane = row;
    slot = column;
    sketchName = sketch.name;
    neck.scale = sketch.scale;
    for (int i = 0; i < slotLimit; ++i)
        cards[i].update(i < int(sketch.slots.size()) ? &sketch.slots[i] : nullptr, i == slot);
    if (changed)
        resetDraft();
    if (changed || scaleChanged)
        setFretboardRoot(std::nullopt);
    repaint();
    neck.repaint();
}
void GuitarPage::setFretboardRoot(std::optional<int> padRoot) {
    const auto &card = cards[slot];
    int slotRoot = card.source.pitches.empty() ? neck.scale.tonic : card.source.root;
    if (card.saved)
        slotRoot = card.sheet.root;
    neck.view = harmony::relativeMode(neck.scale, padRoot.value_or(slotRoot));
    const auto &view = neck.view;
    const String mode = view.modeName.empty() ? "(outside key)" : String(view.modeName);
    modeHint.setText(scaleTitle(neck.scale) + String::fromUTF8("  ·  showing ") + String(view.notes[view.rootPC]) +
                         " " + mode,
                     dontSendNotification);
    neck.repaint();
}
void GuitarPage::setLabelMode(LabelMode mode) {
    noteNames.setToggleState(mode == LabelMode::notes, dontSendNotification);
    intervals.setToggleState(mode == LabelMode::intervals, dontSendNotification);
    neck.labels = mode;
    for (auto &card : cards) {
        card.labels = mode;
        card.repaint();
    }
    neck.repaint();
    repaint();
}
void GuitarPage::resetDraft() {
    neck.pins = silentGrip;
    neck.draft = cards[slot].sheet.grip.value_or(silentGrip);
    followGrip(neck.draft);
    rebuildChoices();
}
void GuitarPage::editFret(int string, int fret) {
    const bool remove = neck.draft[string] == fret;
    neck.pins[string] = neck.draft[string] = remove ? -1 : fret;
    rebuildChoices();
    auditionDisplayed();
}
void GuitarPage::rebuildChoices() {
    const auto &card = cards[slot];
    neck.preview.reset();
    if (neck.pins == silentGrip)
        choices = card.alternatives;
    else {
        // Removing tones from a sounding slot changes the drawing, not the chord to complete.
        const auto target =
            card.source.pitches.empty() ? harmony::describeGrip(soundingPitches(neck.draft), {}) : card.source;
        choices = matchingGrips(target, neck.pins);
        if (!choices.empty())
            neck.preview = choices.front();
    }
    suggestions.clear(dontSendNotification);
    for (int i = 0; i < int(choices.size()); ++i)
        suggestions.addItem(String(i + 1) + " of " + String(choices.size()) + "   /   " + fretText(choices[i]), i + 1);
    const auto found = std::find(choices.begin(), choices.end(), displayedGrip());
    suggestions.setSelectedId(found == choices.end() ? 0 : int(found - choices.begin()) + 1, dontSendNotification);
    const String target = card.source.name.empty() ? "chord" : String(card.source.name);
    suggestions.setTextWhenNothingSelected(choices.empty() && neck.pins != silentGrip ? "No " + target + " match"
                                           : choices.empty()                          ? "No suggested grip"
                                                                                      : "Choose a suggested grip...");
    suggestions.setEnabled(!choices.empty());
    previous.setEnabled(choices.size() > 1 || (!choices.empty() && found == choices.end()));
    next.setEnabled(previous.isEnabled());
    updateInspector();
}
void GuitarPage::followGrip(const Grip &grip) {
    neck.firstFret = *std::max_element(grip.begin(), grip.end()) > 12 ? 12 : 0;
    neck.fret = std::clamp(neck.fret, neck.firstFret, neck.firstFret + 12);
}
void GuitarPage::stepGrip(int delta) {
    const int count = int(choices.size());
    if (!count)
        return;
    int index = suggestions.getSelectedId() - 1;
    if (index < 0)
        index = delta > 0 ? -1 : 0;
    chooseGrip((index + delta + count) % count);
}
void GuitarPage::chooseGrip(int index) {
    if (!isPositiveAndBelow(index, int(choices.size())))
        return;
    const auto &grip = choices[index];
    if (neck.pins == silentGrip) {
        neck.draft = grip;
        followGrip(grip);
    } else
        neck.preview = grip; // Browsing never pins the suggestion's other notes.
    suggestions.setSelectedId(index + 1, dontSendNotification);
    updateInspector();
    auditionDisplayed();
}
void GuitarPage::updateInspector() {
    const auto &card = cards[slot];
    const Grip grip = displayedGrip();
    const bool audible = grip != silentGrip, creating = card.source.pitches.empty();
    const bool dirty = neck.draft != card.sheet.grip.value_or(silentGrip) || neck.pins != silentGrip;
    range.setButtonText(neck.firstFret ? "Frets 12-24" : "Frets 0-12");
    saveGrip.setButtonText(neck.preview ? (creating ? "Add match" : "Save match")
                           : creating   ? (card.occupied ? "Replace rest" : "Add chord")
                                        : "Save grip");
    saveDrawn.setButtonText(creating ? (card.occupied ? "Replace rest" : "Add chord") : "Save drawn");
    saveDrawn.setVisible(neck.preview.has_value());
    saveGrip.setEnabled(audible && (dirty || !card.saved));
    listen.setButtonText(neck.preview ? "Hear match" : "Hear grip");
    listen.setEnabled(audible);
    clear.setEnabled(audible);
    revert.setEnabled(dirty);
    pdf.setEnabled(!dirty);
    pdf.setTooltip(dirty ? "Save or revert the draft before exporting"
                         : "Save this sketch's scale map and all chord boxes as a printable PDF");
    displayedChord = harmony::describeGrip(soundingPitches(grip), card.source);
    const int pinCount = int(std::count_if(neck.pins.begin(), neck.pins.end(), [](int f) { return f >= 0; }));
    gripStatus = pinCount     ? String(pinCount) + " PINNED  /  " + (neck.preview ? "MATCH" : "NO MATCH")
                 : dirty      ? "UNSAVED"
                 : card.saved ? "SAVED"
                 : audible    ? "SUGGESTED"
                              : "FREESTYLE";
    resized();
    neck.repaint();
    repaint();
}
void GuitarPage::saveDisplayed(Grip grip) {
    if (!validGrip(grip))
        return;
    onSave(grip);
    resetDraft();
}
void GuitarPage::closeGallery() {
    if (!gallery.isVisible())
        return;
    gallery.setVisible(false);
    if (onBrowseChanged)
        onBrowseChanged();
}
void GuitarPage::auditionDisplayed() const { onAudition(displayedGrip(), displayedChord.name); }
void GuitarPage::resized() {
    auto area = getLocalBounds();
    gallery.setBounds(area);
    auto head = area.removeFromTop(59);
    head = head.withSizeKeepingCentre(head.getWidth(), 34);
    pdf.setBounds(head.removeFromRight(137));
    head.removeFromRight(7);
    intervals.setBounds(head.removeFromRight(80));
    head.removeFromRight(7);
    noteNames.setBounds(head.removeFromRight(103));
    area.removeFromTop(12);
    auto row = area.removeFromBottom(jlimit(130, 255, roundToInt(area.getHeight() * .38f)));
    for (int i = 0; i < slotLimit; ++i) {
        cards[i].setBounds(row.removeFromLeft((row.getWidth() - (7 - i) * 8) / (8 - i)));
        row.removeFromLeft(8);
    }
    area.removeFromBottom(10);
    sheetHeading = area.removeFromBottom(31);
    area.removeFromBottom(12);
    detailPanel = area.removeFromRight(roundToInt(area.getWidth() * .29f));
    area.removeFromRight(12);
    boardPanel = area.withTrimmedBottom(jmin(30, area.getHeight() / 12));
    auto board = boardPanel.reduced(14, 12);
    board.removeFromBottom(23);
    auto boardHeader = board.removeFromTop(34);
    range.setBounds(boardHeader.removeFromRight(106));
    board.removeFromTop(9);
    modeHint.setBounds(boardHeader);
    neck.setBounds(board);
    auto inspector = detailPanel.reduced(14, 12);
    auto bottom = inspector.removeFromBottom(34);
    saveGrip.setBounds(bottom.removeFromLeft(109));
    bottom.removeFromLeft(6);
    saveDrawn.setBounds(bottom.removeFromLeft(108));
    inspector.removeFromBottom(6);
    auto edits = inspector.removeFromBottom(34);
    for (auto *b : {&clear, &revert, &listen}) {
        b->setBounds(edits.removeFromLeft(b == &listen ? 100 : 70));
        edits.removeFromLeft(6);
    }
    inspector.removeFromBottom(6);
    auto browseRow = inspector.removeFromBottom(34);
    previous.setBounds(browseRow.removeFromLeft(30));
    browseRow.removeFromLeft(6);
    suggestions.setBounds(browseRow.removeFromLeft(147));
    browseRow.removeFromLeft(6);
    next.setBounds(browseRow.removeFromLeft(30));
}
void GuitarPage::paint(Graphics &g) {
    auto title = getLocalBounds().removeFromTop(59);
    studio::heading(g, title, "FINGERING WORKSHOP   /   " + sketchName, "Guitar Chords");
    g.setFont(studio::sans(17));
    g.setColour(studio::dim);
    g.drawText("Slot " + studio::index(slot + 1) + " · " + cards[slot].sheet.name, title.withTrimmedLeft(247),
               Justification::centredLeft);
    studio::surface(g, boardPanel);
    studio::surface(g, detailPanel);
    studio::caption(g, "LIME   /   SOUNDING NOTES      CLICK A FRET TO PIN",
                    boardPanel.reduced(15, 4).removeFromBottom(21));
    auto detail = detailPanel.reduced(15, 12);
    detail.setBottom(suggestions.getY() - 6);
    studio::caption(g, "SLOT " + studio::index(slot + 1) + "   /   " + gripStatus, detail.removeFromTop(17));
    const Grip displayed = displayedGrip();
    if (detail.getHeight() >= 57 && displayed != silentGrip) {
        auto diagram = detail.removeFromRight(detail.getWidth() / 2);
        drawGrip(g, diagram, displayed, displayedChord.root, neck.labels, studio::aqua);
    }
    g.setColour(studio::text);
    detail = detail.withSizeKeepingCentre(detail.getWidth(), jmin(78, detail.getHeight()));
    g.setFont(studio::sans(28, true));
    g.drawFittedText(displayedChord.pitches.empty() ? "Draw a grip" : String(displayedChord.name),
                     detail.removeFromTop(std::min(32, detail.getHeight())), Justification::centredLeft, 1);
    studio::caption(g, fretText(displayed), detail.removeFromTop(22), studio::lime);
    g.setColour(studio::text);
    g.setFont(studio::sans(24, true));
    g.drawText(sketchName + " · Chord sheet", sheetHeading, Justification::centredLeft);
    studio::caption(g, "08 SLOTS   /   SELECT A BOX TO EDIT", sheetHeading, studio::dim, Justification::centredRight);
}
} // namespace crest
