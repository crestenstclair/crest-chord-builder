#include "SketchGrid.h"
using namespace juce;
namespace crest {
SketchGrid::SketchGrid() {
    for (int i = 0; i < sketchCount; ++i)
        setup(rows[i], i);
}
void SketchGrid::SlotAction::paintButton(Graphics &g, bool hot, bool) {
    const auto color = pad->ink();
    const bool highlighted = hot || hasKeyboardFocus(false);
    if (highlighted) {
        g.setColour(color.withAlpha(.15f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 3);
    }
    g.setColour(color.withMultipliedAlpha(highlighted ? 1.f : .76f));
    g.setFont(studio::icons(17));
    g.drawText(getButtonText(), getLocalBounds(), Justification::centred);
}
void SketchGrid::setup(Row &r, int i) {
    r.name.type = studio::sans(18, true);
    r.performance.type = studio::mono(13);
    r.play.type = studio::icons(22);
    r.play.align = Justification::centred;
    for (auto *b :
         std::initializer_list<TextButton *>{&r.name, &r.performance, &r.down, &r.up, &r.play, &r.bind, &r.more})
        addAndMakeVisible(*b);
    r.name.onClick = [this, i] { onFocus(i); };
    r.performance.onClick = [this, i] { onPerformance(i); };
    r.performance.setComponentID("sketch-" + String(i + 1) + "-performance");
    r.play.setComponentID("sketch-" + String(i + 1) + "-play");
    r.down.onClick = [this, i] { onOctave(i, -1); };
    r.up.onClick = [this, i] { onOctave(i, 1); };
    r.play.onClick = [this, i] { onPlay(i); };
    r.bind.onClick = [this, i] { onBind(i); };
    r.more.onClick = [this, i] { menu(i); };
    r.down.setTooltip("Lower existing chords one octave");
    r.up.setTooltip("Raise existing chords one octave");
    r.bind.setTooltip("Bind MIDI white keys 36–48 to this lane");
    r.play.setTooltip("Audition this sketch with its performance");
    for (int j = 0; j < slotLimit; ++j) {
        auto &pad = r.pads[j];
        pad.alternate = i % 2;
        addAndMakeVisible(pad);
        pad.setComponentID("sketch-" + String(i + 1) + "-slot-" + String(j + 1));
        pad.onClick = [this, i, j] { onCell(i, j); };
        pad.onDrop = [this, i, j](const auto &chord) { onDrop(i, j, chord); };
        auto &edit = r.edit[j], &remove = r.remove[j];
        for (auto *button : {&edit, &remove}) {
            button->pad = &pad;
            button->setMouseCursor(MouseCursor::PointingHandCursor);
            addChildComponent(*button);
        }
        edit.setButtonText(String::charToString(0xe3c9));
        edit.setComponentID(pad.getComponentID() + "-edit");
        edit.onClick = [this, i, j] { onEdit(i, j); };
        remove.setButtonText(String::charToString(0xe5cd));
        remove.setComponentID(pad.getComponentID() + "-remove");
        remove.onClick = [this, i, j] { onRemove(i, j); };
    }
}
void SketchGrid::menu(int row) {
    PopupMenu m;
    m.addItem(1, "Copy to an empty sketch");
    m.addItem(2, "Copy to Main Track");
    m.addItem(3, "Rename sketch...");
    m.addItem(4, "Clear sketch (undoable)");
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&rows[row].more),
                    [self = Component::SafePointer<SketchGrid>(this), row](int id) {
                        if (!self)
                            return;
                        if (id == 1)
                            self->onCopy(row);
                        if (id == 2)
                            self->onToMain(row);
                        if (id == 3)
                            self->onRename(row);
                        if (id == 4)
                            self->onClear(row);
                    });
}
void SketchGrid::update(const Book &book, int selected) {
    const auto &ui = studio::theme(*this);
    active = book.active;
    meter = book.meter;
    repaint();
    for (int i = 0; i < sketchCount; ++i) {
        auto &r = rows[i];
        const auto &lane = book.sketches[i];
        const auto count = int(lane.slots.size());
        r.name.setButtonText(lane.name);
        r.name.setName(studio::index(i + 1) + " " + lane.name);
        const auto style = performanceName(lane);
        r.performance.setButtonText(style);
        r.performance.setTooltip(lane.name + " performance: " + style + ". Click to change.");
        for (auto *button : {&r.performance, &r.play})
            button->setColour(TextButton::textColourOffId, i % 2 ? ui.peach : ui.accent);
        r.name.setColour(TextButton::textColourOffId, i == book.active || count ? ui.text : ui.dim);
        r.bind.setToggleState(book.bound == i, dontSendNotification);
        r.play.setEnabled(lane.hasContent());
        r.down.setEnabled(count > 0);
        r.up.setEnabled(count > 0);
        r.down.setVisible(count > 0);
        r.up.setVisible(count > 0);
        for (int j = 0; j < slotLimit; ++j) {
            auto &pad = r.pads[j];
            r.edit[j].setVisible(j < count);
            r.remove[j].setVisible(j < count);
            bool focus = book.active == i && selected == j;
            if (j >= count) {
                bool next = j == count;
                pad.display(next ? StudioPad::Kind::Append : StudioPad::Kind::Empty, next ? "+" : "", {},
                            focus && next);
                pad.setTooltip("Drop a chord here, or click to choose one");
                continue;
            }
            auto &s = lane.slots[j];
            const bool rest = s.chord.pitches.empty();
            pad.display(rest ? StudioPad::Kind::Rest : StudioPad::Kind::Chord, rest ? "Rest" : String(s.chord.name),
                        String(s.quarterBars * .25) + (s.quarterBars == 4 ? " bar" : " bars"), focus,
                        rest ? nullptr : &s.chord);
            const auto label = pad.getButtonText() + " in " + lane.name + ", slot " + String(j + 1);
            pad.setTooltip(rest ? "Rest" : "Preview " + label + " or drag to another slot");
            r.edit[j].setName("Edit " + label);
            r.remove[j].setName("Remove " + label);
            r.edit[j].setTooltip(r.edit[j].getName());
            r.remove[j].setTooltip(r.remove[j].getName());
        }
    }
}
void SketchGrid::showPlayingSlot(int lane, int slot) {
    if (playingLane == lane && playingSlot == slot)
        return;
    const auto highlight = [this](bool value) {
        if (!isPositiveAndBelow(playingLane, sketchCount) || !isPositiveAndBelow(playingSlot, slotLimit)) return;
        auto &row = rows[playingLane];
        row.pads[playingSlot].setPlaying(value);
        row.edit[playingSlot].repaint();
        row.remove[playingSlot].repaint();
    };
    highlight(false);
    playingLane = lane;
    playingSlot = slot;
    highlight(true);
}
void SketchGrid::resized() {
    auto area = getLocalBounds().withTrimmedTop(28);
    for (int i = 0; i < sketchCount; ++i) {
        auto &r = rows[i];
        auto line = area.removeFromTop(area.getHeight() / (sketchCount - i)).reduced(0, 2);
        auto name = line.removeFromLeft(210).reduced(8, 3);
        auto actions = name.removeFromRight(46);
        auto octave = actions.removeFromTop(actions.getHeight()/2);
        r.down.setBounds(octave.removeFromLeft(23));
        r.up.setBounds(octave);
        r.play.setBounds(actions);
        name.removeFromLeft(27);
        r.name.setBounds(name.removeFromTop(name.getHeight()*55/100));
        r.performance.setBounds(name);
        line.removeFromLeft(2);
        auto end = line.removeFromRight(100).withSizeKeepingCentre(92, 30);
        r.bind.setBounds(end.removeFromLeft(56));
        end.removeFromLeft(5);
        r.more.setBounds(end);
        for (int j = 0; j < slotLimit; ++j) {
            auto tile = line.removeFromLeft(line.getWidth() / (slotLimit - j)).reduced(2, 0);
            r.pads[j].setBounds(tile);
            auto corner = tile.removeFromTop(jmin(25, tile.getHeight()));
            r.remove[j].setBounds(corner.removeFromRight(25));
            r.edit[j].setBounds(corner.removeFromRight(25));
        }
    }
}
void SketchGrid::paint(Graphics &g) {
    const auto &ui = studio::theme(*this);
    ui.caption(g, "LANE", {12,0,100,28});
    ui.caption(g, "MIDI", {getWidth()-90,0,80,28});
    for (int i = 0; i < slotLimit; ++i) {
        auto r = rows.front().pads[i].getBounds().withY(0).withHeight(28).reduced(4,0);
        ui.caption(g, studio::index(i + 1), r);
        g.setColour(ui.dim.withAlpha(.5f));
        for (int j = 0; j < meter; ++j) g.fillRect(r.getRight() - 9*j - 4, 12, 4, 4);
    }
    for (int i = 0; i < sketchCount; ++i) {
        g.setColour(i == active ? (i % 2 ? ui.warm : ui.tint) : ui.panel);
        g.fillRoundedRectangle(rows[i].pads.front().getBounds().withX(0).withWidth(210).toFloat(), 3);
        g.setColour(ui.dim);
        g.setFont(studio::mono(13));
        g.drawText(studio::index(i + 1), rows[i].name.getBounds().withX(8).withWidth(20), Justification::centred);
        g.setColour(i % 2 ? ui.peach : ui.accent);
        g.setFont(studio::icons(16));
        g.drawText(String::charToString(0xe01d), rows[i].performance.getBounds().withX(8).withWidth(20), Justification::centred);
    }
}
} // namespace crest
