#include "Editor.h"
#include "StudyLibrary.h"
using namespace juce;
namespace crest {
namespace {
// A short downstroke lets the player hear each sounding string, including unisons.
composer::PerformanceRender gripPreview(const guitar::Grip &grip) {
    composer::PerformanceRender clip;
    clip.bpm = 120;
    clip.slotStarts = {0};
    constexpr int betweenStrings = composer::performancePPQ / 16, ringTicks = composer::performancePPQ;
    for (size_t s = 0; s < grip.size(); ++s) {
        if (grip[s] < 0) continue;
        const int pitch = guitar::standardTuning[s] + grip[s];
        const int start = int(clip.notes.size()) * betweenStrings;
        // The synth has one voice per MIDI pitch. Release it briefly before a unison reattack.
        auto previous = std::find_if(clip.notes.rbegin(), clip.notes.rend(), [pitch](auto &n) { return n.pitch == pitch; });
        if (previous != clip.notes.rend()) previous->endTick = start - betweenStrings / 3;
        clip.totalTicks = start + ringTicks;
        clip.notes.push_back({start, clip.totalTicks, pitch, 88});
    }
    return clip;
}
}
void Editor::workspaceControls() {
    for (auto *b : {&views, &newSong, &editSong})
        addAndMakeVisible(*b);
    addAndMakeVisible(position);
    position.setText("001:01:00", dontSendNotification);
    position.setFont(studio::sans(30, true));
    position.setBorderSize({});
    addChildComponent(song);
    song.onAccept = [this](const Book &draft, bool creating) {
        const auto scale = draft.sketches[draft.active].scale;
        const bool scaleChanged = sketch().scale.tonic != scale.tonic || sketch().scale.mode != scale.mode;
        if (creating) {
            proc.audition.stop();
            showPage(Page::sketch);
            slot = 0;
            degree = 1;
            length.setSelectedId(4, dontSendNotification);
            stack.setSelectedId(1, dontSendNotification);
            book = draft;
        } else {
            if (!scaleChanged && book.title == draft.title && book.appearance == draft.appearance) return;
            book.title = draft.title;
            book.appearance = draft.appearance;
            sketch().scale = scale;
            if (scaleChanged) degree = 1;
        }
        if (!save(creating || scaleChanged ? Change::composition : Change::appearance)) return;
        if (creating) {
            selectSlot(0, false);
            message("Select + to add the first chord.");
        } else if (scaleChanged) {
            keyboard.setNotes(scale, candidate.pitches);
            if (picker && builderReady) builder.setScale(scale);
            if (activePage == Page::playGuitar) practice.open(book, slot);
            message("Updated the key and scale for " + sketch().name + ".");
        }
    };
    newSong.onClick = [this] { openSong(SongDialog::Mode::create); };
    editSong.onClick = [this] { openSong(SongDialog::Mode::edit); };
    setupViews();
    studio::primary(play);
    studio::primary(writeMidi);
    const auto icon = [](TextButton &b, int glyph) {
        b.getProperties().set("glyph", glyph);
        b.setTooltip(b.getButtonText());
    };
    icon(play, 0xe037);
    icon(stop, 0xe047);
    icon(undo, 0xe166);
    icon(editSong, 0xe3c9);
    icon(remove, 0xe872);
    setWantsKeyboardFocus(true);
}
void Editor::openSong(SongDialog::Mode mode) {
    closeBank();
    song.open(book, mode);
}
void Editor::refreshTheme() {
    book.appearance = studio::checked(book.appearance);
    if (currentLook == book.appearance) return;
    currentLook = book.appearance;
    look.apply(*currentLook);
    for (auto *label : {&title, &detail, &nowPlaying}) label->setColour(Label::textColourId, look.accent);
    status.setColour(Label::textColourId, look.dim);
    summary.setColour(Label::textColourId, look.dim);
    sendLookAndFeelChange();
}
bool Editor::keyPressed(const KeyPress &key) {
    if (song.isVisible() || viewIndex.isVisible() || (browser && browser->isVisible())) return false;
    if (key == KeyPress::escapeKey && picker) {
        picker = building = false;
        updatePage();
        return true;
    }
    if (key != KeyPress::spaceKey || activePage == Page::playGuitar) return false;
    if (proc.audition.cursor().slot >= 0) stop.onClick();
    else if (play.isEnabled()) playSketch();
    return true;
}
void Editor::setupViews() {
    addChildComponent(viewIndex);
    views.onClick = [this] { viewIndex.open(); };
    const auto sketchView = [this] { showPage(Page::sketch); };
    const auto pickerView = [this, sketchView] { sketchView(); openPicker(book.active, slot); };
    viewIndex.addGroup("Harmony", 0xe521, {
        {"Sketch", sketchView},
        {"Chord picker", pickerView},
        {"Discover", [this, pickerView] { pickerView(); palette.openDiscover(); }},
        {"Chord builder", [this, pickerView] { pickerView(); builderTab.onClick(); }},
    });
    viewIndex.addGroup("Compose", 0xe01d, {
        {"Performances", [this] { browseBank(book.active); }},
        {"Import performance", [this, sketchView] { sketchView(); importMotion(); }},
        {"Files and export...", [this, sketchView] { sketchView(); actionsMenu(); }},
    });
    viewIndex.addToggle("chord pads", sketchPads, [this, sketchView] {
        sketchView();
        updatePage();
    });
    viewIndex.addGroup("Guitar & session", 0xe030, {
        {"Guitar Chords", [this] { showPage(Page::guitarChords); }},
        {"Play Guitar", [this] { showPage(Page::playGuitar); }},
        {"Import guitar project", [this, sketchView] { sketchView(); importGuitar(); }},
        {"Save guitar parts", [this] { exportGuitar(); }},
    });
    viewIndex.addGroup("Sketchbook", 0xe02f, {
        {"New song", newSong.onClick},
        {"Edit song", editSong.onClick},
    });
}
void Editor::pageControls() {
    addAndMakeVisible(grid);
    addAndMakeVisible(keyboard);
    addChildComponent(shade);
    shade.setColour(TextButton::buttonColourId, Colour(0xff000000));
    shade.setAlpha(.55f);
    shade.setName("Dismiss library");
    shade.onClick = [this] { closeBank(); };
    addChildComponent(guitarPage);
    guitarPage.onBrowseChanged = [this]{updatePage();};
    for (auto *c : std::initializer_list<Component*>{&builder,&pickerTab,&builderTab}) addChildComponent(*c);
    pickerTab.onClick = [this]{building=false;updatePage();};
    builderTab.onClick = [this]{
        if (building) return;
        if (!builderReady) {
            const bool replacing = slot < int(sketch().slots.size());
            const auto *s = replacing ? &sketch().slots[slot] : nullptr;
            builder.open(sketch().scale, candidate, s && s->chord.pitches == candidate.pitches ? s->guitarGrip : std::nullopt,
                         sketch().name, slot, replacing);
            builderReady = true;
        }
        building=true;updatePage();
    };
    builder.onApply = [this](const auto &c,auto grip){setCandidate(c);keep(false,grip);};
    builder.onBack = [this]{picker=false;building=false;updatePage();};
    builder.onPreview = [this](const auto &c){preview(c);};
    guitarPage.onSelectSlot = [this](int i) { selectSlot(i); };
    guitarPage.onSave = [this](auto grip) { saveGuitarGrip(grip); };
    guitarPage.onSheetPdf = [this](int fret, guitar::LabelMode labels) { exportGuitarSheet(fret, labels); };
    guitarPage.onAudition = [this](const guitar::Grip &grip, const String &name) {
        if (guitar::validGrip(grip)) startPreview(gripPreview(grip), {name});
        else proc.audition.stop();
    };
    addChildComponent(practice);
    practice.onAudition = guitarPage.onAudition;
    for (auto &tab : nav) {
        addAndMakeVisible(tab);
        tab.onClick = [this, page = tab.page] { showPage(page); };
    }
    for (auto *b : {&destination, &stack, &scaleOct, &speed, &swing})
        addAndMakeVisible(*b);
    for (auto *b : {&pickerClose, &menu, &bind, &keysView, &guitarView})
        addAndMakeVisible(*b);
    for (auto *b : {&perform, &keyLock, &voiceGroup})
        addAndMakeVisible(*b);
    stack.addItemList({"Triads", "7ths"}, 1);
    stack.setSelectedId(1, dontSendNotification);
    stack.onChange = [this] { selectDegree(degree); };
    scaleOct.addItemList({"Oct 2", "Oct 3", "Oct 4"}, 1);
    scaleOct.onChange = [this] {
        setPaletteScale({(scaleOct.getSelectedId() + 2) * 12 + sketch().scale.tonic % 12, sketch().scale.mode});
    };
    scaleOct.setTooltip("Register of the current scale palette");
    destination.onChange = [this] { focusLane(destination.getSelectedId() - 1); };
    bind.onClick = [this] { bindLane(book.active); };
    menu.onClick = [this] { closeBank(); actionsMenu(); };
    pickerClose.onClick = [this] {
        picker = false;
        updatePage();
        message("Picker closed.");
    };
    grid.onFocus = [this](int i) { focusLane(i); };
    grid.onPerformance = [this](int row) { browseBank(row); };
    grid.onCell = [this](int row, int column) {
        if (column >= int(book.sketches[row].slots.size())) return openPicker(row, column);
        focusLane(row);
        selectSlot(column);
    };
    grid.onEdit = [this](int row, int column) { openPicker(row, column); };
    grid.onRemove = [this](int row, int column) { removeSlot(row, column); };
    grid.onDrop = [this](int i, int j, const auto &c) { dropChord(i, j, c); };
    grid.onOctave = [this](int row, int offset) { transposeLane(row, offset); };
    grid.onBind = [this](int i) { bindLane(i); };
    grid.onPlay = [this](int row) {
        focusLane(row);
        playSketch();
    };
    grid.onCopy = [this](int row) {
        focusLane(row);
        duplicateSketch();
    };
    grid.onRename = [this](int i) { renameLane(i); };
    grid.onClear = [this](int i) {
        focusLane(i);
        sketch().slots.clear();
        if (sketch().playsBand()) sketch().performance = "block";
        slot = 0;
        save();
        selectSlot(0, false);
    };
    grid.onToMain = [this](int i) { copyMain(i); };
    palette.onInsert = [this](const auto &c) {
        setCandidate(c);
        keep(false);
    };
    palette.onClosePicker=pickerClose.onClick;
    palette.onHover=[this](const auto& c){keyboard.setNotes(sketch().scale,c?c->pitches:candidate.pitches);};
    speed.addItemList({"x 1/2", "x 1", "x 2"}, 1);
    speed.onChange = [this] {
        sketch().speed = speed.getSelectedId() - 1;
        save();
    };
    for (int value : {50, 58, 66, 75})
        swing.addItem(value == 50 ? "Straight" : "Swing " + String(value) + "%", value);
    swing.onChange = [this] {
        sketch().swing = swing.getSelectedId();
        save();
    };
    perform.onClick = [this] {
        sketch().perform = perform.getToggleState();
        save();
    };
    perform.setTooltip("Enable or bypass the assigned performance");
    voiceGroup.onClick = [this] {
        sketch().groupVoices = voiceGroup.getToggleState();
        save();
    };
    voiceGroup.setTooltip("Voice-lead generated MIDI toward the previous chord");
    keyLock.onClick = [this] { keyboard.setLock(keyLock.getToggleState()); };
    keyLock.setTooltip("Limit clicked instrument notes to the selected scale");
    keysView.onClick = [this] {
        keyboard.setGuitar(false);
        keysView.setToggleState(true, dontSendNotification);
        guitarView.setToggleState(false, dontSendNotification);
    };
    guitarView.onClick = [this] {
        keyboard.setGuitar(true);
        keysView.setToggleState(false, dontSendNotification);
        guitarView.setToggleState(true, dontSendNotification);
    };
    keysView.onClick();
    keyboard.onNote = [this](int n) {
        int key = BoundKeys::slotFor(n);
        if (book.bound >= 0 && key >= 0) {
            const auto &row = book.sketches[book.bound];
            if (key < int(row.slots.size()) && !row.slots[key].chord.pitches.empty())
                preview(row.slots[key].chord, book.bound, key);
            else
                proc.audition.stop();
            return;
        }
        preview({harmony::noteName(n), n, {n}});
    };
    keyboard.onRelease = [this] { proc.audition.stop(); };
    for (auto *b : {&openMotion, &openGuitar, &writeGuitar})
        b->setVisible(false);
}
void Editor::updateFooter() {
    destination.clear(dontSendNotification);
    destination.addItem("Main Track", mainLane + 1);
    destination.addSeparator();
    for (int i = 0; i < sketchCount; ++i)
        destination.addItem(book.sketches[i].name, i + 1);
    destination.setSelectedId(book.active + 1, dontSendNotification);
    scaleOct.setSelectedId(sketch().scale.tonic / 12 - 2, dontSendNotification);
    perform.setToggleState(sketch().perform, dontSendNotification);
    speed.setSelectedId(sketch().speed + 1, dontSendNotification);
    swing.setSelectedId(sketch().swing, dontSendNotification);
    voiceGroup.setToggleState(sketch().groupVoices, dontSendNotification);
    bind.setToggleState(book.active == book.bound, dontSendNotification);
}
void Editor::showPage(Page page) {
    if (activePage == page && !picker && !guitarPage.isBrowsing() && !(browser && browser->isVisible())) return;
    guitarPage.closeGallery();
    picker = false;
    closeBank();
    activePage = page;
    if (activePage == Page::playGuitar) {
        updatePage();
        practice.open(book, slot);
        if (practice.isShowing()) practice.grabKeyboardFocus();
        message("Play Guitar: use Previous / Next or the left and right arrows to follow your sheets.");
        return;
    }
    if (guitarOpen()) {
        guitarPage.setContext(book.active, sketch(), slot, true);
        message("Select a sketch in Destination, then a slot. Save a grip to keep it on the sheet.");
    } else message("Click a chord to preview, the pencil to edit, or + to add.");
    updatePage();
}
void Editor::updatePage() {
    const bool practising = activePage == Page::playGuitar;
    const bool workshop = picker && building, gallery = guitarOpen() && guitarPage.isBrowsing();
    const bool sketchPage = activePage == Page::sketch && !picker;
    const bool showPads = !practising && !gallery && (!sketchPage || sketchPads);
    Component *const editingControls[]{&undo, &play, &host, &meter, &bpm, &menu,
        &keyboard, &keysView, &guitarView, &perform, &bankButton, &speed, &swing, &keyLock, &voiceGroup,
        &summary, &destination, &bind, &sendClips, &drag, &writeMidi, &length, &earlier, &later, &rest, &remove};
    for (auto *c : editingControls) c->setVisible(!practising);
    for (auto &c : degrees) c.setVisible(showPads);
    for (auto *box : {&stack, &scaleOct}) box->setVisible(showPads);
    for (auto &c : slots) c.setVisible(!practising && !gallery && !workshop &&
                                      (picker || book.active == mainLane || guitarOpen()));
    if (gallery || workshop) {
        for (auto *c : std::initializer_list<Component*>{&keyboard,&keysView,&guitarView,&perform,&bankButton,&speed,&swing,&keyLock,&voiceGroup,&destination,&bind,&sendClips,&drag,&writeMidi,&length,&earlier,&later,&rest,&remove}) c->setVisible(false);
    }
    status.setVisible(!gallery && !workshop && !practising);
    position.setVisible(sketchPage);
    bind.setVisible(!practising && !gallery && !workshop && book.active == mainLane);
    for (auto &n : nav) {
        n.setToggleState(n.page == activePage, dontSendNotification);
    }
    grid.setVisible(sketchPage);
    guitarPage.setVisible(guitarOpen());
    practice.setVisible(practising);
    builder.setVisible(workshop);
    pickerTab.setVisible(picker); builderTab.setVisible(picker);
    pickerTab.setToggleState(picker && !workshop,dontSendNotification);builderTab.setToggleState(workshop,dontSendNotification);
    palette.setVisible(picker && !workshop);
    pickerClose.setVisible(picker && !workshop);
    for (auto *b : {&octaveDown, &octaveUp, &semiDown, &semiUp})
        b->setVisible(picker && !workshop);
    clone.setVisible(sketchPage);
    add.setVisible(picker && !workshop);
    detail.setVisible(picker && !workshop);
    bpm.setVisible(!practising && !book.hostTempo);
    resized();
    repaint();
}
void Editor::focusLane(int row) {
    if (row < 0 || row >= laneCount || row == book.active)
        return;
    auto current = sketch().scale;
    book.active = row;
    if (sketch().slots.empty())
        sketch().scale = current;
    slot = 0;
    degree = 1;
    save(Change::composition, false);
    selectSlot(0, false);
}
void Editor::openPicker(int row, int column) {
    focusLane(row);
    building = false;
    picker = true;
    selectSlot(column);
    palette.openSlotPicker();
    updatePage();
}
void Editor::dropChord(int row, int column, const harmony::Chord &c) {
    focusLane(row);
    selectSlot(column, false);
    setCandidate(c);
    keep(false);
}
void Editor::setPaletteScale(harmony::Scale s) {
    s.tonic = std::clamp(s.tonic, 36, 71);
    sketch().scale = s;
    degree = 1;
    save();
    selectDegree(1);
    message("Scale palette updated. Existing notes keep their pitches.");
}
void Editor::transposeLane(int i, int oct) {
    auto &s = book.sketches[i];
    int shift = 12 * oct;
    for (const auto &x : s.slots) {
        const auto &c = x.chord;
        if (c.pitches.empty())
            continue;
        if (c.root + shift < 0 || c.root + shift > 127 || c.pitches.front() + shift < 0 ||
            c.pitches.back() + shift > 127) {
            message("This lane cannot move another octave.");
            return;
        }
    }
    for (auto &x : s.slots)
        if (!x.chord.pitches.empty()) {
            x.chord.root += shift;
            for (int &pitch : x.chord.pitches)
                pitch += shift;
        }
    save();
    if (book.active == i)
        selectSlot(slot, false);
    message(s.name + " moved " + String(oct) + " octave.");
}
void Editor::bindLane(int i) {
    book.bound = book.bound == i ? -1 : i;
    save();
    message(book.bound < 0 ? "Keys unbound."
                           : book.sketches[i].name + " bound to the eight white MIDI keys from 36 through 48.");
}
void Editor::copyMain(int i) {
    auto s = book.sketches[i];
    s.name = "Main Track";
    book.sketches[mainLane] = std::move(s);
    book.active = mainLane;
    slot = 0;
    save();
    selectSlot(0, false);
    message("Copied to Main Track. The sketch is still available.");
}
void Editor::renameLane(int i) {
    auto *box = new AlertWindow("Rename sketch", "Name this lane", MessageBoxIconType::NoIcon, this);
    box->addTextEditor("name", book.sketches[i].name);
    box->addButton("Save", 1, KeyPress(KeyPress::returnKey));
    box->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    box->enterModalState(true,
                         ModalCallbackFunction::create(
                             [self = Component::SafePointer<Editor>(this), box, i, rev = generation](int result) {
                                 if (!self || !result || self->proc.revision() != rev)
                                     return;
                                 auto name = box->getTextEditorContents("name").trim().substring(0, 64);
                                 if (name.isNotEmpty()) {
                                     self->book.sketches[i].name = name;
                                     self->save();
                                 }
                             }),
                         true);
}
void Editor::actionsMenu() {
    PopupMenu m;
    m.setLookAndFeel(&look);
    m.addItem(9, "New song...");
    m.addItem(10, "Edit song...");
    m.addSeparator();
    m.addItem(1, "Import performance MIDI...");
    m.addSeparator();
    m.addItem(2, openGuitar.getButtonText());
    m.addItem(3, "Save sketches as guitar parts...");
    m.addSeparator();
    m.addItem(4, "Save performed MIDI...", !clip.notes.empty());
    m.addItem(5, "Copy to an empty sketch");
    m.addItem(6, "Copy to Main Track", book.active != mainLane);
    PopupMenu studies;
    studies.addItem(7,String::fromUTF8("Misty forest · opening four bars"));
    studies.addItem(8,String::fromUTF8("Misty forest · closing four bars"));
    m.addSubMenu("Load Parts Zoo study into this lane", studies);
    m.addSeparator();
    m.addItem("License and source...", [] {
        AlertWindow::showMessageBoxAsync(
            MessageBoxIconType::InfoIcon, "Crest Composer",
            "Copyright (C) 2026 cresten and contributors.\n"
            "You may modify and redistribute this software under GNU AGPL version 3 only. "
            "It comes without warranty.\n\n"
            "License: Contents/Resources/Licenses/LICENSE.txt in the VST3 bundle.\n"
            "Source: https://github.com/crestenstclair/crest-chord-builder");
    });
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(&menu),
                    [self = Component::SafePointer<Editor>(this)](int id) {
                        if (!self)
                            return;
                         switch (id) {
                        case 9: case 10:
                             self->openSong(id == 9 ? SongDialog::Mode::create : SongDialog::Mode::edit);
                            break;
                        case 1:
                            self->importMotion();
                            break;
                        case 2:
                            self->importGuitar();
                            break;
                        case 3:
                            self->exportGuitar();
                            break;
                        case 4:
                            self->saveMidi();
                            break;
                        case 5:
                            self->duplicateSketch();
                            break;
                         case 6:
                             self->copyMain(self->book.active);
                             break;
                         case 7: case 8:
                             self->sketch() = forestStudy(id == 8);
                             self->slot = 0;
                             if (!self->save()) return;
                             self->picker = false;
                             self->selectSlot(0, false);
                             self->guitarPage.closeGallery();
                             self->updatePage();
                             self->message("Loaded " + self->sketch().name + ". Source tempo: 72 BPM in 4/4.");
                             break;
                        }
                    });
}
} // namespace crest
