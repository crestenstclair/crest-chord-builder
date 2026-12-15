#include "PlayGuitarPage.h"
#include "StudioPad.h"

namespace crest {
using namespace juce;
using namespace guitar;

PlayGuitarPage::Row::Row(const Sketch &sketch, int lane) : name(sketch.name), scale(sketch.scale) {
    for (const auto &slot : sketch.slots) {
        auto *card = cards.add(new GuitarCard());
        card->number = cards.size();
        card->setComponentID("practice-" + String(lane + 1) + "-" + String(card->number));
        card->update(&slot, false);
        addAndMakeVisible(*card);
    }
}
void PlayGuitarPage::Row::resized() {
    auto strip = getLocalBounds().withTrimmedTop(43).withTrimmedBottom(12);
    const int width = (strip.getWidth() - 12 * (columns - 1)) / columns;
    for (auto *card : cards) {
        card->setBounds(strip.removeFromLeft(width));
        strip.removeFromLeft(12);
    }
}
void PlayGuitarPage::Row::paint(Graphics &g) {
    auto heading = getLocalBounds().removeFromTop(31);
    studio::caption(g, String(cards.size()) + " SLOTS   /   " + scaleTitle(scale).toUpperCase(), heading, studio::dim,
                    Justification::centredRight);
    g.setColour(studio::text);
    g.setFont(studio::sans(26, true));
    g.drawText(name, heading, Justification::centredLeft, true);
}
PlayGuitarPage::PlayGuitarPage() {
    setWantsKeyboardFocus(true);
    addAndMakeVisible(scroll);
    scroll.setViewedComponent(&body, false);
    scroll.setScrollBarsShown(true, false);
    scroll.setComponentID("practice-sheets");
    addAndMakeVisible(context);
    context.setComponentID("practice-context");
    context.setFont(studio::sans(17));
    context.setColour(Label::textColourId, studio::dim);
    for (auto *b : {&previous, &next, &notes, &intervals})
        addAndMakeVisible(*b);
    next.setColour(TextButton::buttonColourId, studio::lime);
    next.setColour(TextButton::textColourOffId, studio::dark);
    previous.onClick = [this] { select(selected - 1, true); };
    next.onClick = [this] { select(selected + 1, true); };
    notes.onClick = [this] { useLabels(LabelMode::notes); };
    intervals.onClick = [this] { useLabels(LabelMode::intervals); };
    useLabels(labels);
}
void PlayGuitarPage::useLabels(LabelMode value) {
    labels = value;
    notes.setToggleState(labels == LabelMode::notes, dontSendNotification);
    intervals.setToggleState(labels == LabelMode::intervals, dontSendNotification);
    for (const auto entry : order) {
        entry.card->labels = labels;
        entry.card->repaint();
    }
    repaint();
}
void PlayGuitarPage::addSheet(const Sketch &sketch, int lane) {
    auto *row = rows.add(new Row(sketch, lane));
    body.addAndMakeVisible(*row);
    for (auto *card : row->cards) {
        card->labels = labels;
        card->onClick = [this, index = int(order.size())] { select(index, true); };
        order.push_back({row, card});
    }
}
void PlayGuitarPage::open(const Book &book, int preferredSlot) {
    order.clear();
    rows.clear();
    selected = -1;
    int start = 0, columns = 4;
    for (int lane = 0; lane < laneCount; ++lane) {
        const auto &sketch = book.sketches[lane];
        if (sketch.slots.empty())
            continue;
        const int count = int(sketch.slots.size());
        if (lane == book.active)
            start = int(order.size()) + std::clamp(preferredSlot, 0, count - 1);
        columns = std::max(columns, count);
        addSheet(sketch, lane);
    }
    for (auto *row : rows)
        row->columns = columns;
    resized();
    scroll.setViewPosition(0, 0);
    if (!order.empty()) {
        select(start, false);
        return;
    }
    scale = book.sketches[book.active].scale;
    mode = harmony::relativeMode(scale, scale.tonic);
    grip = silentGrip;
    context.setText(scaleTitle(scale) + "   /   Scale map", dontSendNotification);
    previous.setEnabled(false);
    previous.setVisible(false);
    next.setEnabled(false);
    repaint();
}
void PlayGuitarPage::select(int index, bool sound) {
    if (!isPositiveAndBelow(index, int(order.size())))
        return;
    if (selected >= 0) {
        order[selected].card->selected = false;
        order[selected].card->repaint();
    }
    selected = index;
    const auto [row, card] = order[index];
    card->selected = true;
    card->repaint();
    scale = row->scale;
    const auto &chord = card->sheet;
    const auto root = chord.grip ? chord.root : chord.rest ? scale.tonic : card->source.root;
    mode = harmony::relativeMode(scale, root);
    grip = chord.grip.value_or(silentGrip);
    context.setText(row->name + "   /   " + String(card->number) + ". " + chord.name, dontSendNotification);
    previous.setEnabled(index > 0);
    previous.setVisible(index > 0);
    next.setEnabled(index + 1 < int(order.size()));
    resized();
    revealSelection();
    repaint();
    if (sound)
        onAudition(grip, chord.name);
}
void PlayGuitarPage::revealSelection() {
    if (selected < 0)
        return;
    const auto &row = *order[selected].row;
    const auto visible = scroll.getViewArea();
    if (row.getY() < visible.getY())
        scroll.setViewPosition(0, row.getY());
    else if (row.getBottom() > visible.getBottom())
        scroll.setViewPosition(0, row.getBottom() - visible.getHeight());
}
bool PlayGuitarPage::keyPressed(const KeyPress &key) {
    if (key == KeyPress::leftKey)
        select(selected - 1, true);
    else if (key == KeyPress::rightKey)
        select(selected + 1, true);
    else
        return false;
    return true;
}
void PlayGuitarPage::resized() {
    auto area = getLocalBounds();
    auto header = area.removeFromTop(59);
    header = header.withSizeKeepingCentre(header.getWidth(), 34);
    next.setBounds(header.removeFromRight(62));
    header.removeFromRight(7);
    if (previous.isVisible()) {
        previous.setBounds(header.removeFromRight(88));
        header.removeFromRight(7);
    }
    intervals.setBounds(header.removeFromRight(80));
    header.removeFromRight(7);
    notes.setBounds(header.removeFromRight(103));
    context.setBounds(header.withTrimmedLeft(192));
    area.removeFromTop(12);
    board = area.removeFromTop(jlimit(195, 268, roundToInt(getHeight() * .25f)));
    area.removeFromTop(12);
    area.removeFromBottom(24);
    scroll.setBounds(area);
    const int rowHeight = jlimit(205, 370, area.getHeight() / 2);
    const int height = rowHeight * rows.size();
    const int width = std::max(0, area.getWidth() - (height > area.getHeight() ? scroll.getScrollBarThickness() : 0));
    body.setSize(width, height);
    auto content = body.getLocalBounds();
    for (auto *row : rows)
        row->setBounds(content.removeFromTop(rowHeight));
}
void PlayGuitarPage::paint(Graphics &g) {
    g.fillAll(studio::bg);
    studio::heading(g, getLocalBounds().removeFromTop(59), "PRACTICE   /   CHORD SHEETS", "Play Guitar");
    studio::surface(g, board);
    auto neck = board.reduced(15);
    auto top = neck.removeFromTop(23);
    neck.removeFromTop(7);
    g.setColour(studio::text);
    g.setFont(studio::sans(19, true));
    g.drawText(scaleTitle(scale) + "   ·   " + mode.notes[mode.rootPC] + " " +
                   (mode.modeName.empty() ? "(outside key)" : mode.modeName),
               top, Justification::centredLeft);
    studio::caption(g, String::fromUTF8("FRETS 00–24   /   STANDARD E A D G B E"), top, studio::dim,
                    Justification::centredRight);
    g.setColour(studio::bg);
    g.fillRect(neck);
    NeckMap{neck.toFloat(), 0, lastFret + 1}.draw(g, mode, grip, labels, false);
    studio::caption(g, "CLICK A CHART TO SELECT ITS GRIP     /     PREVIOUS & NEXT FOLLOW THE SHEETS ACROSS SKETCHES",
                    getLocalBounds().removeFromBottom(20));
    if (order.empty()) {
        g.setColour(studio::text);
        g.setFont(FontOptions(16.f));
        g.drawText("Add a chord in Sketch or Guitar Chords to start your first sheet.", scroll.getBounds(),
                   Justification::centred);
    }
}
} // namespace crest
