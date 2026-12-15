#include "Editor.h"
using namespace juce;
namespace crest {
namespace {
void left(Component &c, Rectangle<int> &area, int width) {
    auto r = area.removeFromLeft(width);
    c.setBounds(r.withSizeKeepingCentre(r.getWidth(), jmin(34, r.getHeight())));
    area.removeFromLeft(6);
}
void right(Component &c, Rectangle<int> &area, int width) {
    auto r = area.removeFromRight(width);
    c.setBounds(r.withSizeKeepingCentre(r.getWidth(), jmin(34, r.getHeight())));
    area.removeFromRight(6);
}
} // namespace
void Editor::layoutTransport(Rectangle<int> r) {
    left(title, r, 98);
    r.removeFromLeft(116);
    for (size_t i = 0; i < nav.size(); ++i) {
        nav[i].setBounds(r.removeFromLeft(std::array{96, 159, 140}[i]));
        r.removeFromLeft(10);
    }
    left(views, r, 80);
    if (activePage != Page::playGuitar) {
        right(writeMidi, r, 122);
        right(menu, r, 76);
        right(undo, r, 39);
    }
    right(light, r, 78);
    right(themes, r, 82);
    right(newSong, r, 100);
    auto controls = session.reduced(20, 0);
    auto actions = controls.removeFromLeft(275).withTrimmedBottom(16).removeFromBottom(34);
    left(randomTitle, actions, 74);
    left(randomBanner, actions, 90);
    left(gallery, actions, 85);
    if (activePage != Page::playGuitar) right(play, controls, 54);
    right(stop, controls, 46);
    if (activePage != Page::playGuitar) {
        right(meter, controls, 74);
        right(host, controls, book.hostTempo ? 138 : 87);
        if (!book.hostTempo) right(bpm, controls, 97);
        if (position.isVisible()) {
            auto clock = controls.removeFromRight(161);
            position.setBounds(clock.withSizeKeepingCentre(161,36).translated(0,10));
        }
    }
    artwork = controls.withSizeKeepingCentre(jmin(controls.getWidth(),session.getHeight()*55/10),session.getHeight());
    auto foot = footer;
    foot.removeFromRight(180);
    summary.setBounds(foot.removeFromRight(208));
    nowPlaying.setBounds(foot.removeFromRight(220));
    status.setBounds(foot.withTrimmedLeft(28));
}
void Editor::layoutScale(Rectangle<int> r) {
    sectionB = r;
    r.reduce(14, 8);
    auto settings = r.removeFromLeft(210);
    settings.removeFromTop(16);
    left(root, settings, 54);
    left(mode, settings, 140);
    right(scaleOct, r, 92);
    right(stack, r, 96);
    for (int i = 0; i < 7; ++i) {
        auto cell = r.removeFromLeft(r.getWidth() / (7 - i));
        degrees[i].setBounds(cell.withSizeKeepingCentre(jmin(128, cell.getWidth() - 6), cell.getHeight()));
    }
}
void Editor::layoutDestination(Rectangle<int> r) {
    sectionC = r;
    r.reduce(12, 9);
    if (slots.front().isVisible()) {
        auto strip = r.removeFromTop(50);
        strip.removeFromLeft(144);
        for (int i = 0; i < slotLimit; ++i)
            slots[i].setBounds(strip.removeFromLeft(strip.getWidth() / (slotLimit - i)).reduced(2, 0));
        r.removeFromTop(6);
    }
    auto actions = r;
    destination.setBounds(actions.removeFromLeft(136).removeFromTop(25));
    actions.removeFromLeft(12);
    if (bind.isVisible()) bind.setBounds(sectionC.getX()+12, sectionC.getY()+31, 104, 26);
    left(length, actions, 96);
    left(earlier, actions, 28);
    left(later, actions, 28);
    left(rest, actions, 52);
    left(remove, actions, 36);
    right(drag, actions, 143);
    right(sendClips, actions, 150);
    left(keysView, actions, 53);
    left(guitarView, actions, 66);
    left(perform, actions, 81);
    left(motion, actions, 141);
    left(speed, actions, 74);
    left(swing, actions, 96);
    left(keyLock, actions, 36);
    left(voiceGroup, actions, 36);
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
    const bool sketchPage = activePage == Page::sketch && !picker;
    workspaceZoom = sketchPage ? jmin(getWidth()/1440.f, getHeight()/900.f)
                               : jmin(getWidth()/1600.f, getHeight()/1020.f);
    auto transform = AffineTransform::scale(workspaceZoom);
    for (auto *c : getChildren())
        if (!dynamic_cast<ResizableCornerComponent *>(c))
            c->setTransform(transform);
    Rectangle<int> r(roundToInt(getWidth() / workspaceZoom), roundToInt(getHeight() / workspaceZoom));
    song.setBounds(r);
    viewIndex.setBounds(r);
    r.reduce(28, 0);
    const auto top = r.removeFromTop(62);
    r.removeFromTop(4);
    footer = r.removeFromBottom(34);
    session = r.removeFromTop(sketchPage ? 114 : 58);
    layoutTransport(top);
    r.removeFromTop(sketchPage ? 16 : 10);
    if (browser)
        browser->setBounds(r);
    shade.setBounds(r);
    if (activePage == Page::playGuitar) {
        practice.setBounds(r);
        return;
    }
    if (guitarOpen() && guitarPage.isBrowsing()) {
        guitarPage.setBounds(r);
        return;
    }
    layoutScale(r.removeFromTop(66));
    r.removeFromTop(sketchPage ? 8 : 12);
    if (!sketchPage) {
        auto library = session.reduced(20,0);
        library.removeFromLeft(275);
        left(bankButton, library, 134);
    }
    if (!picker || !building) {
        keyboard.setBounds(r.removeFromBottom(61));
        r.removeFromBottom(10);
        layoutDestination(r.removeFromBottom(slots.front().isVisible() ? 128 : 72));
        r.removeFromBottom(sketchPage ? 16 : 12);
    }
    if (guitarOpen()) {
        guitarPage.setBounds(r);
        return;
    }
    if (picker) {
        layoutSlotEditor(r);
        return;
    }
    pageHeading = r.removeFromTop(52);
    auto actions = pageHeading;
    right(common, actions, 200);
    right(load, actions, 78);
    right(progression, actions, 165);
    right(clone, actions, 136);
    right(bankButton, actions, 155);
    right(openBuilder, actions, 150);
    grid.setBounds(r);
}
void Editor::paint(Graphics &g) {
    g.fillAll(look.bg);
    g.addTransform(AffineTransform::scale(workspaceZoom));
    g.setFont(studio::pixel(19));
    g.setColour(look.text);
    g.drawText("composer", title.getBounds().translated(98,4), Justification::centredLeft);
    g.setColour(look.hero);
    g.fillRoundedRectangle(session.toFloat(), 5);
    look.panorama(g, artwork);
    g.setColour(look.text);
    g.setFont(studio::pixel(position.isVisible() ? 39 : 28));
    g.drawFittedText(book.title, session.reduced(20, 0).removeFromLeft(265).removeFromTop(62), Justification::centredLeft, 1);
    if (position.isVisible())
        look.caption(g, "POSITION", position.getBounds().translated(0,-28));
    look.caption(g, ">_", footer, look.accent);
    look.caption(g, book.hostTempo ? "HOST SYNC" : String(book.bpm)+" BPM   /   "+composer::timeSignature(book.meter).label(),
                 footer.withTrimmedRight(14), look.accent, Justification::centredRight);
    if (activePage == Page::playGuitar || (browser && browser->isVisible()) ||
        (guitarOpen() && guitarPage.isBrowsing()))
        return;
    look.surface(g, sectionB);
    look.caption(g, "SCALE", sectionB.reduced(14, 5).removeFromTop(18));
    if (!(picker && building)) {
        look.surface(g, sectionC);
        if (slots.front().isVisible())
            look.caption(g, sketch().name.toUpperCase() + " / 08 SLOTS",
                         sectionC.reduced(12,9).removeFromTop(bind.isVisible() ? 20 : 50).removeFromLeft(142));
        const bool occupied = slot < int(sketch().slots.size());
        g.setFont(studio::sans(21,true));
        g.setColour(look.text);
        g.drawFittedText(occupied ? String(sketch().slots[slot].chord.name) : "Empty",
                         destination.getBounds().translated(0,27), Justification::centredLeft, 1);
    }
    if (guitarOpen())
        return;
    if (picker) {
        look.caption(g, "SLOT EDITOR   /   " + sketch().name.toUpperCase() + " " + studio::index(slot + 1),
                        slotModes.withWidth(174));
        if (building)
            return;
        look.surface(g, selectionBar);
        look.caption(g, "SELECTED", selectionBar.reduced(14, 0));
        look.heading(g, pageHeading, "SKETCH   /   " + sketch().name + "   /   SLOT " + studio::index(slot + 1), "Chord picker");
        return;
    }
    g.setColour(look.text);
    g.setFont(studio::pixel(32));
    g.drawText("Sketch", pageHeading, Justification::centredLeft);
    look.caption(g, "07 LANES", pageHeading.withTrimmedLeft(124));
}
} // namespace crest
