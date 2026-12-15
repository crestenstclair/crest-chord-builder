#include "Editor.h"
using namespace juce;
namespace crest {
namespace {
void left(Component &c, Rectangle<int> &area, int width) {
    auto r = area.removeFromLeft(width);
    c.setBounds(r.withSizeKeepingCentre(width, jmin(34, r.getHeight())));
    area.removeFromLeft(6);
}
void right(Component &c, Rectangle<int> &area, int width) {
    auto r = area.removeFromRight(width);
    c.setBounds(r.withSizeKeepingCentre(width, jmin(34, r.getHeight())));
    area.removeFromRight(6);
}
} // namespace
void Editor::layoutTransport(Rectangle<int> r) {
    left(title, r, 110);
    r.removeFromLeft(90);
    for (size_t i = 0; i < nav.size(); ++i)
        left(nav[i], r, std::array{69, 117, 96}[i]);
    if (activePage != Page::playGuitar) {
        right(menu, r, 68);
        right(meter, r, 66);
        if (!book.hostTempo)
            right(bpm, r, 105);
        right(host, r, 126);
    }
    right(stop, r, 54);
    if (activePage != Page::playGuitar) {
        right(play, r, 98);
        right(undo, r, 88);
    }
    nowPlaying.setBounds(r.reduced(12, 0));
}
void Editor::layoutScale(Rectangle<int> r) {
    sectionB = r;
    r.reduce(12, 12);
    auto settings = r.removeFromLeft(194);
    settings.removeFromTop(18);
    left(root, settings, 55);
    left(mode, settings, 130);
    right(scaleOct, r, 78);
    right(stack, r, 86);
    for (int i = 0; i < 7; ++i) {
        auto cell = r.removeFromLeft(r.getWidth() / (7 - i));
        degrees[i].setBounds(cell.withSizeKeepingCentre(jmin(128, cell.getWidth() - 6), cell.getHeight()));
    }
}
void Editor::layoutDestination(Rectangle<int> r) {
    sectionC = r;
    r.reduce(10, 10);
    auto actions = r.removeFromTop(34);
    actions.removeFromLeft(86);
    left(destination, actions, 118);
    left(bind, actions, 50);
    left(length, actions, 85);
    left(earlier, actions, 28);
    left(later, actions, 28);
    left(rest, actions, 52);
    left(remove, actions, 75);
    right(writeMidi, actions, 100);
    right(drag, actions, 140);
    right(sendClips, actions, 144);
    r.removeFromTop(8);
    auto strip = r.removeFromTop(52);
    strip.removeFromLeft(144);
    for (int i = 0; i < slotLimit; ++i)
        slots[i].setBounds(strip.removeFromLeft(strip.getWidth() / (slotLimit - i)).reduced(2, 0));
    r.removeFromTop(8);
    left(keysView, r, 56);
    left(guitarView, r, 64);
    left(perform, r, 87);
    left(bankButton, r, 128);
    left(motion, r, 170);
    left(speed, r, 79);
    left(swing, r, 98);
    left(keyLock, r, 85);
    left(voiceGroup, r, 125);
    status.setBounds(r.reduced(6, 0));
}
void Editor::layoutSlotEditor(Rectangle<int> r) {
    slotModes = r.removeFromTop(34);
    r.removeFromTop(12);
    auto tabs = slotModes.withTrimmedLeft(180);
    left(pickerTab, tabs, 150);
    left(builderTab, tabs, 150);
    if (building) {
        builder.setBounds(r);
        return;
    }
    pageHeading = r.removeFromTop(59);
    auto actions = pageHeading;
    right(pickerClose, actions, 60);
    r.removeFromTop(12);
    selectionBar = r.removeFromBottom(62);
    r.removeFromBottom(12);
    auto tools = selectionBar.reduced(14, 9);
    right(add, tools, 136);
    for (auto *b : {&semiUp, &semiDown, &octaveUp, &octaveDown})
        right(*b, tools, 66);
    detail.setBounds(tools.withTrimmedLeft(65));
    palette.setBounds(r);
}
void Editor::resized() {
    if (getWidth() <= 0 || getHeight() <= 0)
        return;
    // Lay out in design units, then scale once at the host boundary. Wide, short host windows gain columns, not clipped
    // rows.
    workspaceZoom = jmin(getWidth() / 1600.f, getHeight() / 970.f);
    auto transform = AffineTransform::scale(workspaceZoom);
    for (auto *c : getChildren())
        if (!dynamic_cast<ResizableCornerComponent *>(c))
            c->setTransform(transform);
    Rectangle<int> r(roundToInt(getWidth() / workspaceZoom), roundToInt(getHeight() / workspaceZoom));
    r.reduce(28, 20);
    layoutTransport(r.removeFromTop(34));
    r.removeFromTop(12);
    if (browser)
        browser->setBounds(r);
    shade.setBounds(r);
    if (activePage == Page::playGuitar) {
        practice.setBounds(r);
        status.setBounds({});
        return;
    }
    if (guitarOpen() && guitarPage.isBrowsing()) {
        guitarPage.setBounds(r);
        return;
    }
    layoutScale(r.removeFromTop(83));
    r.removeFromTop(12);
    if (!picker || !building) {
        keyboard.setBounds(r.removeFromBottom(54));
        r.removeFromBottom(12);
        layoutDestination(r.removeFromBottom(156));
        r.removeFromBottom(12);
    }
    mainArea = r;
    if (guitarOpen()) {
        guitarPage.setBounds(r);
        return;
    }
    if (picker) {
        layoutSlotEditor(r);
        return;
    }
    pageHeading = r.removeFromTop(59);
    auto actions = pageHeading;
    right(common, actions, 145);
    right(load, actions, 58);
    right(progression, actions, 146);
    right(clone, actions, 122);
    r.removeFromTop(12);
    grid.setBounds(r);
}
void Editor::paint(Graphics &g) {
    g.fillAll(studio::bg);
    g.addTransform(AffineTransform::scale(workspaceZoom));
    studio::caption(g, "/  COMPOSER", {title.getRight() + 7, 20, 90, 34}, studio::lavender);
    if (activePage == Page::playGuitar || (browser && browser->isVisible()) ||
        (guitarOpen() && guitarPage.isBrowsing()))
        return;
    studio::surface(g, sectionB, studio::band, studio::band);
    studio::caption(g, "CURRENT SCALE", sectionB.reduced(12, 10).removeFromTop(19));
    if (!(picker && building)) {
        studio::surface(g, sectionC, studio::band, studio::band);
        studio::caption(g, "DESTINATION", sectionC.reduced(10, 10).removeFromTop(34));
        studio::caption(g, sketch().name.toUpperCase() + "   /   08 SLOTS",
                        sectionC.reduced(10, 0).withTrimmedTop(52).removeFromTop(52).removeFromLeft(142));
    }
    if (guitarOpen())
        return;
    if (picker) {
        studio::caption(g, "SLOT EDITOR   /   " + sketch().name.toUpperCase() + " " + studio::index(slot + 1),
                        slotModes.withWidth(174));
        if (building)
            return;
        studio::surface(g, selectionBar);
        studio::caption(g, "SELECTED", selectionBar.reduced(14, 0));
    }
    studio::heading(g, pageHeading,
                    picker ? "SKETCH   /   " + sketch().name + "   /   SLOT " + studio::index(slot + 1)
                           : "SKETCHBOOK   /   07 LANES",
                    picker ? "Chord picker" : "Sketch");
    g.setFont(studio::sans(17));
    g.setColour(studio::dim);
    g.drawText(picker ? "Audition choices before replacing the slot." : "Click a chord to edit its slot.",
               pageHeading.withTrimmedLeft(picker ? 220 : 135), Justification::centredLeft);
}
} // namespace crest
