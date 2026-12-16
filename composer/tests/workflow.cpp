#include "ColorRecipes.h"
#include "Editor.h"
#include "GuitarProjectImport.h"
#include "StudyLibrary.h"
#include <iostream>
#include <set>
using namespace juce;
using namespace crest;
void require(bool condition, const char *why) {
    if (!condition)
        throw std::runtime_error(why);
}

TextButton *findButton(Component &parent, const String &name) {
    for (auto *child : parent.getChildren())
        if (child->isVisible()) {
            if (auto *button = dynamic_cast<TextButton *>(child); button && button->getButtonText() == name)
                return button;
            if (auto *nested = findButton(*child, name))
                return nested;
        }
    return nullptr;
}
void press(Component &parent, const String &name) {
    auto *b = findButton(parent, name);
    if (!b || !b->isEnabled() || !b->onClick) {
        StringArray visible;
        for (auto *child : parent.getChildren())
            if (auto *button = dynamic_cast<TextButton *>(child); button && button->isVisible())
                visible.add(button->getButtonText());
        throw std::runtime_error("Unavailable control: " + name.toStdString() +
                                 ". Visible: " + visible.joinIntoString(" | ").toStdString());
    }
    b->onClick();
}
Component *visibleId(Component &parent, const String &id) {
    for (auto *c : parent.getChildren())
        if (c->isVisible()) {
            if (c->getComponentID() == id)
                return c;
            if (auto *nested = visibleId(*c, id))
                return nested;
        }
    return nullptr;
}
void pressId(Component &parent, const String &id) {
    auto *b = dynamic_cast<TextButton *>(visibleId(parent, id));
    require(b && b->onClick, "Missing slot");
    b->onClick();
}
void capture(Component &editor, const File &output) {
    if (output == File{})
        return;
    output.getParentDirectory().createDirectory();
    output.deleteFile();
    FileOutputStream stream(output);
    require(stream.openedOk() && PNGImageFormat().writeImageToStream(
                                     editor.createComponentSnapshot(editor.getLocalBounds()), stream),
            "page capture failed");
}
void capturePage(Component &editor, const String &directory, const String &page) {
    if (directory.isNotEmpty())
        capture(editor, File(directory).getChildFile(page + ".png"));
}
void testPreviewIndicator(const String &gallery) {
    Processor p;
    p.prepareToPlay(48000, 256);
    auto [book, revision] = p.snapshot();
    book.bpm = 120; book.meter = 3;
    auto &lane = book.sketches[2];
    lane.name = "Chorus";
    lane.performance = "arp-switchback"; lane.swing = 75; lane.speed = 2;
    lane.slots = {{{"Am9", 57, {57,60,64,67,71}},1}, {{"Rest",0,{}},1}, {{"F/A",53,{57,60,65}},2}};
    require(p.commit(book, revision), "could not prepare preview test");
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    auto *label = dynamic_cast<Label *>(editor->findChildWithID("preview-chord"));
    auto pad = [&](int n) { return dynamic_cast<StudioPad *>(visibleId(*editor, "sketch-3-slot-" + String(n))); };
    require(label && pad(1) && pad(2) && pad(3), "preview UI unavailable");
    auto process = [&](int frames) {
        while (frames > 0) {
            const int size = std::min(256, frames);
            AudioBuffer<float> audio(2, size); MidiBuffer midi; p.processBlock(audio,midi);
            frames -= size;
        }
    };
    auto checkDisplay = [&](int expected, String chord) {
        const double deadline = Time::getMillisecondCounterHiRes() + 1500;
        do {
            Timer::callPendingTimersSynchronously();
            if (label->isVisible() == (expected > 0) && (expected <= 0 || label->getText().endsWith(chord)) &&
                pad(1)->isPlaying() == (expected == 1) && pad(2)->isPlaying() == (expected == 2) &&
                pad(3)->isPlaying() == (expected == 3)) return;
            Thread::sleep(5);
        } while (Time::getMillisecondCounterHiRes() < deadline);
        throw std::runtime_error("Wrong preview display: expected " + chord.toStdString() + ", saw " + label->getText().toStdString());
    };
    pressId(*editor, "sketch-3-play");
    // At this tempo one tick is 50 samples. Two 3/4 quarter-bar slots end at swung ticks 420 and 840.
    process(420 * 50); checkDisplay(1,"Am9");
    process(1); checkDisplay(2,"Rest");
    process(420 * 50); checkDisplay(3,"F/A");
    capturePage(*editor, gallery, "preview-playing");
    process(600 * 50); checkDisplay(-1,{});
    pressId(*editor, "sketch-3-play"); process(64); checkDisplay(1,"Am9");
    press(*editor, "Stop"); process(64); checkDisplay(-1,{});
    const auto before = encode(p.snapshot().first);
    pressId(*editor, "sketch-3-slot-3");
    process(128); checkDisplay(3, "F/A");
    require(pad(3) && !findButton(*editor, "Back"), "Clicking a chord left the sketch grid");
    pressId(*editor, "sketch-3-slot-2");
    process(128); checkDisplay(-1, {});
    require(encode(p.snapshot().first) == before, "Previewing a tile rewrote the progression");
    pressId(*editor, "sketch-3-slot-2-remove");
    const auto changed = p.snapshot().first.sketches[2];
    require(changed.slots.size() == 2 && changed.slots.back().chord.name == "F/A", "Corner X removed the wrong slot");
    press(*editor, "Undo edit");
    require(encode(p.snapshot().first) == before, "Undo failed to restore the deleted rest");
    pressId(*editor, "sketch-3-performance");
    auto *roll = dynamic_cast<motion::PreviewRoll *>(visibleId(*editor, "bank.roll"));
    require(roll && roll->isEnabled() && roll->selection.names == StringArray{"Am9", "Rest", "F/A"},
            "Browser roll lost an inversion or a rest");
    roll->onClick();
    process(420 * 50); checkDisplay(1,"Am9");
    process(1); checkDisplay(2,"Rest");
    process(420 * 50); checkDisplay(3,"F/A");
    capturePage(*editor, gallery, "performance-playing");
    pressId(*editor, "bank.stop"); process(64); checkDisplay(-1,{});
    require(encode(p.snapshot().first) == before, "Playing the full roll assigned a pattern");
}
TextButton *matchingPad(Component &parent, const String &symbol) {
    for (auto *child : parent.getChildren())
        if (child->isVisible()) {
            if (auto *b = dynamic_cast<TextButton *>(child);
                b && (b->getButtonText() == symbol || b->getButtonText().startsWith(symbol + " ")))
                return b;
            if (auto *result = matchingPad(*child, symbol))
                return result;
        }
    return nullptr;
}
void addTestChords(Component &editor, int lane) {
    for (int i = 1; i <= 4; ++i) {
        pressId(editor, "sketch-" + String(lane) + "-slot-" + String(i));
        press(editor, "Add to slot " + String(i));
    }
    pressId(editor, "sketch-" + String(lane) + "-slot-1");
    require(!findButton(editor, "Back"), "A chord tile opened the picker instead of previewing");
}
void testGuiAndRecall(const String &imagePath, const String &gallery) {
    Processor p;
    p.prepareToPlay(48000, 128);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    addTestChords(*editor, 1);
    auto initial = p.snapshot().first;
    auto count = initial.sketches[0].slots.size();
    require(count == 4, "insert four chords");
    for (int row = 1; row <= 7; ++row)
        for (int col = 1; col <= 8; ++col)
            require(visibleId(*editor, "sketch-" + String(row) + "-slot-" + String(col)),
                    "56 slots must be visible together");
    pressId(*editor, "sketch-6-slot-4");
    press(*editor, "Back");
    require(p.snapshot().first.sketches[5].slots.empty(), "cancel filled a gap");
    pressId(*editor, "sketch-1-slot-1-edit");
    capturePage(*editor, gallery, "slot-picker");
    auto *palette = editor->findParentComponentOfClass<Palette>();
    for (auto *child : editor->getChildren())
        if (auto *pComponent = dynamic_cast<Palette *>(child))
            palette = pComponent;
    require(palette != nullptr, "missing variations palette");
    auto *am9 = matchingPad(*palette, "Am9");
    require(am9 && am9->onClick, "Am9 must be available directly from the Am picker");
    am9->onClick();
    press(*editor, "Replace slot 1");
    auto book = p.snapshot().first;
    require(book.sketches[0].slots[0].chord.pitches.size() == 5, "slot variation not retained");
    press(*editor, "Copy to empty");
    press(*editor, "Remove");
    book = p.snapshot().first;
    require(book.active == 1 && book.sketches[1].slots.size() == count - 1 &&
                book.sketches[0].slots.size() == count,
            "copy was not independent");
    press(*editor, "Undo edit");
    capturePage(*editor, gallery, "sketch");
    if (imagePath.isNotEmpty()) {
        auto image = editor->createComponentSnapshot(editor->getLocalBounds());
        File target(imagePath);
        target.deleteFile();
        FileOutputStream stream(target);
        require(stream.openedOk() && PNGImageFormat().writeImageToStream(image, stream),
                "screenshot write failed");
    }
    press(*editor, "Play sketch");
    AudioBuffer<float> out(2, 128);
    MidiBuffer midi;
    p.processBlock(out, midi);
    require(midi.getNumEvents() == 5 && out.getMagnitude(0, 128) == 0.f,
            "preview must emit the first chord as MIDI with silent audio outputs");
    press(*editor, "Stop");
    p.processBlock(out, midi);
    int offs = 0;
    for (auto meta : midi)
        offs += meta.getMessage().isNoteOff();
    require(offs == 5, "stuck notes on stop");
    MemoryBlock bytes;
    p.getStateInformation(bytes);
    Processor recalled;
    recalled.setStateInformation(bytes.getData(), int(bytes.getSize()));
    auto text = encode(p.snapshot().first);
    require(encode(recalled.snapshot().first) == text, "host recall changed content");
    recalled.setStateInformation("invalid", 7);
    require(encode(recalled.snapshot().first) == text, "invalid restore replaced user work");
}
void testGuitarPage(const String &gallery) {
    Processor p;
    p.prepareToPlay(48000, 128);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    addTestChords(*editor, 1);
    const auto sketchMidi = [&] { return composer::performanceMidi(render(p.snapshot().first.sketches[0], 90, 4)); };
    const auto baseline = sketchMidi();
    auto version = p.revision();
    press(*editor, "Guitar Chords");
    require(p.revision() == version, "opening the sheet edited the book");
    auto *choices = dynamic_cast<ComboBox *>(visibleId(*editor, "guitar-voicings"));
    require(choices && choices->getNumItems() > 1, "no selectable guitar voicings");
    choices->setSelectedId(2, sendNotificationSync);
    press(*editor, "Save grip");
    const auto first = p.snapshot().first.sketches[0].slots[0].guitarGrip;
    require(first && sketchMidi() == baseline, "guitar selection changed performed MIDI");
    pressId(*editor, "guitar-slot-2");
    press(*editor, "Clear");
    auto *neck = visibleId(*editor, "guitar-neck");
    require(neck, "missing editable fretboard");
    auto key = [&](int code) { require(neck->keyPressed(KeyPress(code)), "neck key did not edit"); };
    for (int i = 0; i < 5; ++i) key(KeyPress::downKey); // treble at the top, bass at the bottom
    key(KeyPress::spaceKey);  // low E open
    key(KeyPress::upKey);
    key(KeyPress::rightKey); // A string fret 1: Bb, outside A minor
    key(KeyPress::spaceKey);
    key(KeyPress::rightKey); key(KeyPress::spaceKey); // replace that note on just one string
    key(KeyPress::spaceKey); // mute again
    key(KeyPress::leftKey); key(KeyPress::spaceKey);
    auto beforeSave = p.snapshot().first;
    require(!beforeSave.sketches[0].slots[1].guitarGrip, "freestyle draft leaked into slot");
    press(*editor, "Save grip");
    const guitar::Grip manual{0, 1, -1, -1, -1, -1};
    auto recalled = decode(encode(p.snapshot().first));
    require(recalled.sketches[0].slots[1].guitarGrip == manual && recalled.sketches[0].slots[0].guitarGrip == first
            && sketchMidi() == baseline, "custom fingering leaked, changed MIDI or was lost on recall");
    auto damaged = encode(recalled).replace("0,1,-1,-1,-1,-1", "25,1,-1,-1,-1,-1");
    auto rev = p.revision();
    p.setStateInformation(damaged.toRawUTF8(), int(damaged.getNumBytesAsUTF8()));
    require(p.revision() == rev, "invalid fret overwrote the book");

    pressId(*editor, "guitar-slot-7");
    key(KeyPress::spaceKey);
    press(*editor, "Add chord");
    auto sketch = p.snapshot().first.sketches[0];
    require(sketch.slots.size() == 7 && sketch.slots[4].chord.pitches.empty() && !sketch.slots[4].guitarGrip &&
            sketch.slots[6].guitarGrip && !sketch.slots[6].chord.pitches.empty(), "freestyle add or rests lost");
    auto pdf = guitar::sheetPdf(sketch, 0, guitar::LabelMode::intervals);
    require(pdf.getSize() > 1000 && std::memcmp(pdf.getData(), "%PDF-", 5) == 0, "guitar sheet PDF missing");
    if (gallery.isNotEmpty()) {
        File dir(gallery);
        dir.createDirectory();
        require(dir.getChildFile("guitar-sheet.pdf").replaceWithData(pdf.getData(), pdf.getSize()), "save sample sheet");
    }
    press(*editor, "Undo edit");
    pressId(*editor, "guitar-slot-1");
    capturePage(*editor, gallery, "guitar-chords");
    press(*editor, "Sketch");
    press(*editor, "Copy to empty");
    press(*editor, "Guitar Chords");
    pressId(*editor, "guitar-slot-2");
    press(*editor, "Clear"); key(KeyPress::spaceKey); press(*editor, "Save grip");
    auto copied = p.snapshot().first;
    require(copied.active == 1 && copied.sketches[0].slots[1].guitarGrip == manual &&
            copied.sketches[1].slots[1].guitarGrip != manual, "sketch copies share grips");
    press(*editor, "Sketch");
    pressId(*editor, "sketch-2-slot-2-edit");
    require(findButton(*editor, "Back"), "Pencil did not open the Sketch picker");
}
void testMidiHandoff() {
    Sketch sketch;
    sketch.slots = {{{"Am", 57, {57, 60, 64}}, 4}, {{"Rest", 0, {}}, 4}};
    sketch.performance = "strum-reed";
    auto clip = render(sketch, 120, 3);
    auto bytes = composer::performanceMidi(clip);
    MemoryInputStream in(bytes.data(), bytes.size(), false);
    MidiFile file;
    require(file.readFrom(in) && file.getTimeFormat() == 480 && file.getLastTimestamp() == 2880,
            "exported file length/PPQ wrong");
    std::multiset<std::tuple<int, int, int>> exported, played;
    auto *track = file.getTrack(0);
    for (int i = 0; i < track->getNumEvents(); ++i) {
        auto &m = track->getEventPointer(i)->message;
        if (m.isNoteOnOrOff())
            exported.emplace(int(m.getTimeStamp() * 50), m.getNoteNumber(), m.isNoteOn() ? m.getVelocity() : 0);
    }
    // At 48 kHz / 120 BPM / 480 PPQ one tick is exactly 50 samples. Blocks intentionally do not align with ticks.
    Audition audio;
    audio.prepare(48000);
    audio.submit(clip);
    AudioBuffer<float> block(2, 127);
    MidiBuffer midi;
    for (int offset = 0; offset < 144000; offset += 127) {
        audio.process(block.getNumSamples(), midi);
        for (auto meta : midi) {
            auto m = meta.getMessage();
            played.emplace(offset + meta.samplePosition, m.getNoteNumber(), m.isNoteOn() ? m.getVelocity() : 0);
        }
    }
    require(played == exported, "preview MIDI and saved MIDI differ");
    // Row samples skip the lead-in, stop held notes at 3 s, and omit later attacks.
    const auto longClip = composer::renderPerformance({{{},4}, {{60},8}, {{65},4}}, "block", 120, 4);
    audio.submit(longClip, true);
    audio.process(144000, midi);
    require(midi.getNumEvents() == 1 && (*midi.begin()).samplePosition == 0 && (*midi.begin()).getMessage().isNoteOn()
            && audio.cursor().slot == 1, "Short preview did not start on the first attack");
    audio.process(144000, midi);
    require(midi.getNumEvents() == 1 && (*midi.begin()).samplePosition == 0 && (*midi.begin()).getMessage().isNoteOff()
            && !audio.sounding(60) && !audio.cursor().preview, "Short preview leaked notes past three seconds");
    audio.submit(longClip);
    audio.process(96000, midi);
    require(midi.isEmpty() && audio.cursor().slot == 0, "Full playback skipped the leading rest");
    audio.process(192001, midi);
    require(audio.sounding(65) && audio.cursor().slot == 2, "Full playback ended at the sample boundary");
}
void clickFret(Component &neck, int string, int fret) {
    auto p = guitar::NeckMap{neck.getLocalBounds().toFloat(), 0}.cell(string, fret).getCentre();
    auto now = Time::getCurrentTime();
    neck.mouseDown({Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier,
                    1, 0, 0, 0, 0, &neck, &neck, now, p, now, 1, false});
}
std::vector<int> previewAttacks(Processor &p) {
    AudioBuffer<float> audio(2, 128);
    MidiBuffer midi;
    std::vector<int> attacks;
    std::set<int> held;
    for (int sample = 0; sample < 48000; sample += audio.getNumSamples()) {
        midi.clear();
        p.processBlock(audio, midi);
        for (const auto event : midi) {
            const auto note = event.getMessage();
            if (note.isNoteOff()) held.erase(note.getNoteNumber());
            if (!note.isNoteOn()) continue;
            require(held.insert(note.getNoteNumber()).second, "unison reattacked before note-off");
            attacks.push_back(note.getNoteNumber());
        }
    }
    require(held.empty(), "grip preview left a note held");
    return attacks;
}
void testNarrowingGrips(const String &gallery) {
    Processor p;
    p.prepareToPlay(48000, 128);
    auto [book, revision] = p.snapshot();
    const guitar::Grip open{-1,0,2,2,0,0};
    const Slot slash{{"Fadd9/A", 53, {45,53,55,60}}, 4, guitar::Grip{-1,0,3,0,1,1}};
    auto box = guitar::sheetChord(slash, {});
    require(guitar::stringLabels(*box.grip, box.root, guitar::LabelMode::intervals) ==
                std::array<String,6>{"", "3", "1", "2", "5", "1"}, "slash bass became the diagram's interval root");
    book.sketches[0].slots = {{{"Asus2", 57, {57,59,64}}, 4, open}, {{"Cadd9", 48, {48,52,55,62}}, 4}, slash,
                              {{"Gsus4", 55, {55,60,62}}, 4, guitar::Grip{15,15,12,12,13,15}}};
    require(p.commit(book, revision), "could not prepare pinned grip sketch");
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    press(*editor, "Guitar Chords");
    auto *neck = visibleId(*editor, "guitar-neck");
    auto *menu = dynamic_cast<ComboBox *>(visibleId(*editor, "guitar-voicings"));
    require(neck && menu, "guitar selector missing");
    pressId(*editor, "guitar-slot-1");
    require(previewAttacks(p) == std::vector<int>{45,52,57,59,64}, "slot did not preview its saved grip");
    for (int s = 0; s < 6; ++s) if (open[s] >= 0) clickFret(*neck, s, open[s]);
    clickFret(*neck, 2, 7); // the user's A on the D string
    const int broad = menu->getNumItems();
    require(broad > 1 && menu->getSelectedId() == 1 && findButton(*editor, "Save match"), "first pin did not suggest a complete voicing");
    const auto firstMatch = previewAttacks(p);
    press(*editor, "Hear match");
    require(firstMatch.size() >= 3 && previewAttacks(p) == firstMatch, "pin did not audition the displayed match");
    pressId(*editor, "previous-grip");
    require(menu->getSelectedId() == broad, "previous grip did not wrap");
    pressId(*editor, "next-grip");
    require(menu->getSelectedId() == 1, "next grip did not wrap");
    clickFret(*neck, 5, 7); // B on the high E; browsing must not pin the rest of the preview
    const int narrow = menu->getNumItems();
    require(narrow > 1 && narrow < broad, "second pin did not narrow the voicings");
    clickFret(*neck, 5, 8); // C instead of B
    require(!menu->isEnabled() && menu->getNumItems() == 0 && findButton(*editor, "Save grip")->isEnabled(), "no-match erased drawing or retained stale options");
    require(previewAttacks(p) == std::vector<int>{57,72}, "no-match preview did not play only the drawn notes");
    clickFret(*neck, 5, 8); // just the original A again
    require(menu->getNumItems() == broad, "removing a pin did not restore alternatives");
    clickFret(*neck, 5, 7);
    pressId(*editor, "next-grip");
    auto browsed = previewAttacks(p);
    require(p.snapshot().first.sketches[0].slots[0].guitarGrip == open, "browsing saved a grip early");
    const auto beforeLabels = menu->getText();
    require(findButton(*editor, "Intervals")->getToggleState(), "expected intervals by default");
    press(*editor, "Note names");
    press(*editor, "Intervals");
    require(menu->getText() == beforeLabels && menu->getNumItems() == narrow, "switching labels lost the selected pinned voicing");
    auto *hint = dynamic_cast<Label *>(visibleId(*editor, "guitar-mode-hint"));
    press(*editor, "Dm"); // IV pad in A natural minor; explore D without retargeting the pinned Asus2 slot
    require(hint && hint->getText().contains("A Natural minor") && hint->getText().endsWith("D Dorian") &&
            menu->getText() == beforeLabels, "auditioning a degree did not rotate the neck independently of the draft");
    pressId(*editor, "guitar-slot-1");
    require(hint->getText().endsWith("A Aeolian") && menu->getText() == beforeLabels, "reselecting the slot did not restore its root");
    capturePage(*editor, gallery, "guitar-pinned");
    const String selected = menu->getText().fromFirstOccurrenceOf("/", false, false).trim();
    press(*editor, "Save match");
    const auto saved = p.snapshot().first.sketches[0].slots[0];
    require(saved.guitarGrip && guitar::fretText(*saved.guitarGrip) == selected && (*saved.guitarGrip)[2] == 7 && (*saved.guitarGrip)[5] == 7,
            "did not save the browsed completion with both pins");
    std::sort(browsed.begin(), browsed.end());
    require(browsed == guitar::soundingPitches(*saved.guitarGrip), "browsing did not audition the selected grip");
    std::set<int> pcs;
    for (int n : guitar::soundingPitches(*saved.guitarGrip)) pcs.insert(n % 12);
    require(pcs == std::set<int>{4,9,11} && saved.chord.pitches == std::vector<int>{57,59,64}, "lost the slot's Asus2 harmony");
    pressId(*editor, "guitar-slot-2");
    require(hint->getText().endsWith("C Ionian"), "selecting a chord slot did not switch the fretboard root");
    press(*editor, "Clear"); clickFret(*neck, 1, 3); // a C pin for Cadd9
    require(menu->isEnabled() && menu->getSelectedId() == 1, "new slot inherited old pins or search target");
    press(*editor, "Save drawn");
    require(p.snapshot().first.sketches[0].slots[1].guitarGrip == guitar::Grip{-1,3,-1,-1,-1,-1}, "could not keep the drawing instead of a match");
}
void testPracticeSheets(const String &gallery) {
    Processor p;
    p.prepareToPlay(48000, 128);
    auto [book, rev] = p.snapshot();
    const Slot c{{"C",48,{48,52,55}},4}, dm{{"Dm",50,{50,53,57}},4};
    book.sketches[0].name = "Verse";
    book.sketches[0].scale = {48, harmony::Mode::Major};
    book.sketches[0].slots = {c, dm, {{"Rest",0,{}},2}};
    auto &chorus = book.sketches[2];
    chorus.name = "Chorus";
    chorus.slots = {{{"Am",57,{57,60,64}},4,guitar::Grip{12,0,2,2,1,0}}, {{"G",55,{55,59,62}},4}, c, dm};
    book.sketches[5].slots = {dm};
    book.sketches[mainLane].slots = {c};
    require(p.commit(book,rev), "could not set up practice book");
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    auto initial = encode(p.snapshot().first);
    press(*editor, "Play Guitar");
    auto *label = dynamic_cast<Label *>(visibleId(*editor, "practice-context"));
    auto *scroll = dynamic_cast<Viewport *>(visibleId(*editor, "practice-sheets"));
    require(label && scroll && label->getText().contains("Verse") && !visibleId(*editor,"practice-2-1"), "practice has wrong initial sheet or empty rows");
    pressId(*editor,"practice-1-3");
    require(label->getText().contains("Rest"), "rest missing from sheet order");
    press(*editor, "Next");
    require(label->getText().contains("Chorus") && label->getText().contains("1. Am"), "did not advance to the next used lane");
    require(previewAttacks(p) == std::vector<int>{52,45,52,57,60,64}, "practice lost string order or a doubled note in the saved grip");
    capturePage(*editor, gallery, "play-guitar");
    pressId(*editor,"practice-8-1");
    require(scroll->getViewPositionY() > 0 && !findButton(*editor,"Next")->isEnabled(), "last sheet not reachable");
    press(*editor,"Previous");
    require(label->getText().contains("Sketch 6"), "backward step lost sheet order");
    press(*editor,"Sketch");
    require(visibleId(*editor,"sketch-1-slot-1") && encode(p.snapshot().first) == initial, "practice navigation changed the sketchbook");
}
void testSongSetup(const String &gallery) {
    Processor p(composerExample());
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    const auto original = encode(p.snapshot().first);
    editor->setSize(1440, 900);
    press(*editor, "New song");
    auto *name = dynamic_cast<TextEditor *>(visibleId(*editor, "song-name"));
    require(name != nullptr, "missing name input");
    auto &dialog = *name->getParentComponent();
    capturePage(*editor, gallery, "new-song");
    press(dialog, "Light");
    press(dialog, "Random title");
    press(dialog, "Cancel");
    require(encode(p.snapshot().first) == original, "draft song leaked on cancel");
    press(*editor, "New song");
    name->setText("Sea Glass");
    press(dialog, "Light");
    press(dialog, ">");
    for (auto label : {"D", "Dorian", "6/8"}) {
        auto *b = findButton(dialog, label);
        require(b, "missing song choice");
        b->setToggleState(true, dontSendNotification);
    }
    capturePage(*editor, gallery, "new-song-daybreak");
    press(dialog, "Create song");
    auto recalled = decode(encode(p.snapshot().first));
    require(recalled.title == "Sea Glass" && recalled.appearance.light && recalled.appearance.scene == 32 &&
            recalled.meter == 6 && recalled.bound == -1, "song setup or XML roundtrip lost metadata");
    for (const auto &lane : recalled.sketches)
        require(lane.slots.empty() && lane.scale.tonic == 50 && lane.scale.mode == harmony::Mode::Dorian,
                "new song must seed every empty lane");
    capturePage(*editor, gallery, "empty-song-daybreak");
    press(*editor, "Undo edit");
    require(encode(p.snapshot().first) == original, "undo new song failed");
    press(*editor, "Views");
    capturePage(*editor, gallery, "all-views");
    auto *pads = findButton(*editor, "Show chord pads");
    require(pads && !pads->getBounds().isEmpty(), "chord pad toggle is not reachable in Views");
    press(*editor, "Show chord pads");
    require(findButton(*editor, "Dm"), "chord pads missing from Sketch after enabling them");
    press(*editor, "Views");
    press(*editor, "Hide chord pads");
    require(!findButton(*editor, "Dm"), "chord pads still showing on Sketch");
    press(*editor, "Edit song");
    capturePage(*editor, gallery, "song");
    press(dialog, "Themes");
    press(dialog, "Nord");
    capturePage(*editor, gallery, "color-themes");
    press(dialog, "Apply");
    const auto themed = p.snapshot().first;
    auto expected = decode(original);
    expected.appearance = {4, 63, false};
    require(encode(themed) == encode(expected), "changing theme edited a sketch or lost the banner");
    Processor second;
    std::unique_ptr<AudioProcessorEditor> other(second.createEditor());
    const auto accent = studio::theme(*editor).accent;
    require(studio::theme(*other).accent != accent, "new instance inherited another editor's theme");
    press(*other, "Edit song");
    press(*other, "Light");
    press(*other, "Apply");
    require(studio::theme(*editor).accent == accent, "switching mode in a second editor changed the first");
    press(*editor, "Edit song");
    name->setText("Northern Lights");
    findButton(dialog, "Major")->setToggleState(true, dontSendNotification);
    press(dialog, "Banners");
    press(dialog, "Whiteout");
    capturePage(*editor, gallery, "banner-gallery");
    press(dialog, "Cancel");
    require(encode(p.snapshot().first) == encode(themed), "scene preview changed the project");
    pressId(*editor, "sketch-2-slot-1-edit");
    press(*editor, "Back");
    const auto beforeEdit = p.snapshot().first;
    press(*editor, "Edit song");
    name->setText("Slow water");
    for (auto label : {"F", "Dorian", "2"}) {
        auto *b = findButton(dialog, label);
        require(b, "missing lane scale setting");
        b->setToggleState(true, dontSendNotification);
    }
    press(dialog, "Banners");
    press(dialog, ">");
    press(dialog, "Apply");
    expected = beforeEdit;
    expected.title = "Slow water";
    expected.sketches[1].scale = {41, harmony::Mode::Dorian};
    expected.appearance.scene++;
    require(encode(p.snapshot().first) == encode(expected), "song edit changed stored chords or another lane");
    press(*editor, "Edit song");
    press(dialog, "Apply");
    press(*editor, "Undo edit");
    require(encode(p.snapshot().first) == encode(beforeEdit), "song edit did not undo in one step");
    press(*editor, "New song");
    findButton(dialog, "5/4")->setToggleState(true, dontSendNotification);
    press(dialog, "Create song");
    MemoryBlock state;
    p.getStateInformation(state);
    second.setStateInformation(state.getData(), int(state.getSize()));
    require(second.snapshot().first.meter == 5 && second.snapshot().first.appearance == themed.appearance,
            "host recall lost 5/4 or appearance");
    auto &lane = recalled.sketches[0];
    lane.slots = {{{"Dm",50,{50,53,57}},4},{{"Rest",0,{}},2}};
    for (const auto [id, ticks] : std::array<std::pair<int,int>,4>{{{3,1440},{4,1920},{5,2400},{6,1440}}}) {
        const auto clip = render(lane, 120, id);
        require(clip.totalTicks == ticks * 3 / 2 && clip.slotStarts[1] == ticks && clip.notes.front().endTick == ticks,
                "invalid bar or trailing rest duration");
    }
}
void testComposerDesignFlow(const String &gallery) {
    std::unique_ptr<AudioProcessor> instance(createPluginFilter());
    auto &p = dynamic_cast<Processor &>(*instance);
    auto [blank, revision] = p.snapshot();
    require(std::ranges::all_of(blank.sketches, [](const auto &s){return s.slots.empty();}), "new instance must open empty");
    require(p.commit(composerExample(),revision), "could not load the design fixture");
    p.prepareToPlay(48000, 128);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    const auto original = p.snapshot().first;
    const auto &bb = original.sketches[0].slots[1];
    require(guitar::sheetChord(bb,guitar::suggestedGrips(bb.chord)).grip==guitar::Grip{-1,1,3,2,3,-1},
            "Auto sheet bypassed the ranked grip with an exact-register fingering");
    require(original.sketches[0].name == "Verse" && original.sketches[1].slots.back().quarterBars == 2,
            "new instance lacks the example song");
    editor->setSize(1600, 1014);
    capturePage(*editor, gallery, "example-sketch");
    pressId(*editor, "sketch-1-slot-1-edit");
    capturePage(*editor, gallery, "example-picker");
    press(*editor, "Chord builder");
    press(*editor, "Minor");
    capturePage(*editor, gallery, "example-builder");
    press(*editor, "Fretboard");
    capturePage(*editor, gallery, "example-builder-neck");
    press(*editor, "Back to Sketch");
    require(encode(original)==encode(p.snapshot().first), "builder preview changed the sketch");
    editor->setSize(1600,1155);
    press(*editor, "Play Guitar");
    capturePage(*editor, gallery, "example-play-guitar");
    press(*editor, "Guitar Chords");
    editor->setSize(1600,1114);
    capturePage(*editor, gallery, "example-guitar-chords");
    auto *grips=dynamic_cast<ComboBox*>(visibleId(*editor,"guitar-voicings"));
    require(grips && grips->isEnabled(),"missing example grip browser");grips->showPopup();
    pressId(*editor, "grip-page-1");
    capturePage(*editor, gallery, "example-grips");
    press(*editor, "Grip 2");
    require(encode(original)==encode(p.snapshot().first), "choosing a grip saved it without confirmation");
    press(*editor, "Sketch");pressId(*editor,"sketch-1-slot-1-edit");press(*editor,"Chord builder");
    press(*editor,"Major");
    press(*editor,"Chord picker");
    press(*editor, "Edit song");
    auto *dorian = findButton(*editor, "Dorian");
    require(dorian != nullptr, "missing scale choice in the picker");
    dorian->setToggleState(true, dontSendNotification);
    press(*editor, "Apply");
    auto rescaled = original;
    rescaled.sketches[0].scale.mode = harmony::Mode::Dorian;
    require(encode(p.snapshot().first) == encode(rescaled), "changing the scale saved the builder draft");
    press(*editor,"Chord builder");
    press(*editor,"Replace slot 01");
    auto updated=decode(encode(p.snapshot().first));
    require(updated.sketches[0].slots[0].chord.pitches == std::vector<int>{50,54,57},"builder did not apply the intended major triad");
    require(updated.sketches[0].slots[0].guitarGrip.has_value(), "builder dropped its guitar fingering");
    press(*editor,"Undo edit");require(encode(p.snapshot().first)==encode(rescaled),"builder edit was not undoable");
    const auto ending=forestStudy(true);
    require(ending.slots[2].chord.pitches==std::vector<int>{33,52,55,61} && ending.slots.back().chord.name=="Dm", "Parts Zoo ending lost its authored voicing");
}
void testImportAllGuitarRows() {
    Book book;
    book.active = 4;
    book.sketches[4].name = "Keep this sketch";
    book.sketches[mainLane].slots = {{{"D", 50, {50,54,57}}, 2}};
    const guitar::Grip openAm{-1,0,2,2,1,0};
    const guitar::Part verse{"Verse", 9, "minor", {{"Am", 9, guitar::soundingPitches(openAm), openAm}}};
    const guitar::Part chorus{"Chorus", 2, "dorian", {{"Dm", 2, {50,53,57}}}};
    const guitar::Part pause{"Break", 0, "major", {}};
    require(guitar::importProjectRows(book, guitar::writeProject({verse, pause, chorus})) == 3 && book.active == 0,
            "multi-part import did not start at the first row");
    require(book.sketches[0].name == "Verse" && book.sketches[0].slots[0].guitarGrip == openAm &&
            book.sketches[1].name == "Break" && book.sketches[1].slots.empty() && book.sketches[2].name == "Chorus" &&
            book.sketches[2].scale.mode == harmony::Mode::Dorian && book.sketches[4].name == "Keep this sketch" &&
            book.sketches[mainLane].slots.size() == 1, "import lost order, grip, scale or an unrelated row");
    const auto before = encode(book);
    auto rejectsWholeImport = [&](const std::vector<guitar::Part> &parts) {
        const auto json = guitar::writeProject(parts);
        try { guitar::importProjectRows(book, json); }
        catch (const std::invalid_argument &) { return encode(book) == before; }
        return false;
    };
    require(rejectsWholeImport({chorus, {"Unsupported", 0, "wholeTone", {}}}) &&
            rejectsWholeImport(std::vector<guitar::Part>(laneCount + 1, verse)), "partial/oversized guitar import changed book");
    book.active = 4;
    guitar::importProjectRows(book, guitar::writeProject({chorus}));
    require(book.active == 4 && book.sketches[4].name == "Chorus" && book.sketches[0].name == "Verse", "single-part destination changed");
    auto full = std::vector<guitar::Part>(laneCount, verse);
    full.back() = chorus;
    guitar::importProjectRows(book, guitar::writeProject(full));
    require(book.sketches[mainLane].name == "Chorus", "eighth part did not reach Main Track");
}
void testSessionSketchSend() {
    TemporaryFile temp;
    auto host = temp.getFile();
    TimelineSend bridge(host);
    Book book;
    book.active = mainLane;
    book.meter = 3;
    book.sketches[mainLane].slots = {{{"F", 53, {53, 57, 60}}, 4}};
    require(!TimelineSend::hasSketches(book), "Main Track alone must not enable Session export");
    auto &sketch = book.sketches[0];
    sketch.name = "Verse";
    sketch.slots = {{{"Am",57,{57,60,64}},4},{{"Rest",0,{}},4}};
    sketch.performance="strum-reed";
    auto &rest = book.sketches[6];
    rest.slots = {{{"", 0, {}}, 2}};
    rest.perform = false;
    const auto clip=render(sketch,97,3);
    require(bridge.sendSketches(book,97).contains("Enable CrestTimeline"),"missing Live receiver must not queue a clip");
    String token="11112222333344445555666677778888";auto inbox=host.getChildFile(token);
    require(inbox.createDirectory().wasOk(),"temporary timeline inbox");
    require(host.getChildFile("active.json").replaceWithText("{\"version\":1,\"session\":\""+token+"\"}"),"timeline manifest");
    require(bridge.sendSketches(book,97).contains("restart Live") && !bridge.pending(), "old Arrangement surface must not receive a Session batch");
    require(host.getChildFile("active.json").replaceWithText("{\"version\":1,\"session_clips\":1,\"session\":\""+token+"\"}"),"Session surface manifest");
    bridge.sendSketches(book, 97);
    bridge.sendSketches(book, 97);
    auto requests=inbox.findChildFiles(File::findFiles,false,"*.request");
    require(bridge.pending() && requests.size()==1,"a double-click must only send once");
    auto payload = JSON::parse(requests[0]);
    auto records = payload["clips"];
    require(payload["op"].toString() == "session-sketches" && payload["session"].toString() == token && records.size() == 2,
            "only used Sketch lanes must be included regardless of active lane");
    auto data = records[0];
    auto rows = data["notes"];
    auto* notes = rows.getArray();
    require(data["name"].toString() == "Verse | Am - Rest | Reed brush" &&
            records[1]["name"].toString() == "Sketch 7 | Rest | Block chords" &&
            int(records[1]["ticks"]) == 720 && records[1]["notes"].isArray() && records[1]["notes"].size() == 0,
            "sketch labels, lane order or rest-only length changed");
    require(int(data["ticks"])==2880 && int(data["ppq"])==480 && int(data["meter"])==3 && notes && notes->size()==int(clip.notes.size()),"Session length, meter or note count changed");
    for(int i=0;i<notes->size();++i){auto& expected=clip.notes[size_t(i)];auto& row=notes->getReference(i);require(int(row[0])==expected.startTick && int(row[1])==expected.endTick && int(row[2])==expected.pitch && int(row[3])==expected.velocity,"timeline changed a performed note");}
    require(requests[0].withFileExtension(".reply").replaceWithText("{\"message\":\"Placed Verse\"}"),"timeline reply");
    require(bridge.completion().value_or(String{})=="Placed Verse" && !bridge.pending(),"missing confirmation");
    host.deleteRecursively();
}
void verifyRowPlay(Processor &processor, Component &editor, int index, const Book &book) {
    const double bpm = processor.tempo(book);
    auto rendered = render(book.sketches[index], bpm, book.meter);
    std::multiset<std::tuple<int,int,int>> expected, actual;
    const double samplesPerTick = 48000 * 60.0 / (bpm * composer::performancePPQ);
    for (const auto &n : rendered.notes) {
        expected.emplace(int(std::lround(n.startTick * samplesPerTick)), n.pitch, n.velocity);
        expected.emplace(int(std::lround(n.endTick * samplesPerTick)), n.pitch, 0);
    }
    pressId(editor, "sketch-" + String(index + 1) + "-play");
    AudioBuffer<float> block(2, 128);
    MidiBuffer midi;
    for (int offset = 0; offset <= std::lround(rendered.totalTicks * samplesPerTick); offset += 128) {
        midi.clear();
        processor.processBlock(block, midi);
        for (auto m : midi) {
            auto msg = m.getMessage();
            actual.emplace(offset + m.samplePosition, msg.getNoteNumber(), msg.isNoteOn() ? msg.getVelocity() : 0);
        }
    }
    require(!expected.empty() && actual == expected, "Sketch row Play differs from its performed export");
}
void testBuiltInBrowser() {
    LocalBank empty;
    BankBrowser browser(empty);
    browser.setSize(1150, 640);
    auto lane = composerExample().sketches[0];
    lane.performance = "arp-prism";
    lane.perform = false;
    browser.showMotions(lane, 6);
    auto *results = dynamic_cast<ListBox *>(visibleId(browser, "bank.items"));
    auto *model = results ? results->getListBoxModel() : nullptr;
    require(model && model->getNumRows() == int(composer::performanceCatalog().size()),
            "opening Perform without a local bank must offer all built-in patterns");
    require(model->getNameForRow(results->getSelectedRow()) == "Prism",
            "bypassing a performance lost the assigned style");
    String assigned;
    std::vector<bool> samples;
    browser.onPreset = [&](const auto &id) { assigned = id; };
    browser.onPreview = [&](auto &part, bool sample) {
        require(!part.clip.notes.empty() && !part.original, "Missing preset audition");
        samples.push_back(sample);
        return 1u;
    };
    auto *row = results->getComponentForRowNumber(results->getSelectedRow());
    require(row != nullptr, "Selected performance has no clickable row");
    auto now = Time::getCurrentTime();
    row->mouseUp({Desktop::getInstance().getMainMouseSource(), {10,10}, ModifierKeys::leftButtonModifier,
                  1, 0, 0, 0, 0, row, row, now, {10,10}, now, 1, false});
    press(browser, "Play full");
    pressId(browser, "bank.selection");
    require(samples == std::vector<bool>{true, false, false} && assigned.isEmpty(), "Wrong sample/full audition handling");
    press(browser, "Apply to Verse");
    require(assigned == "arp-prism", "built-in selection lost without a local bank");
}
void chooseRow(Component &browser, String id, String name) {
    auto *list = dynamic_cast<ListBox *>(visibleId(browser, id));
    require(list != nullptr, "Performance column missing");
    auto *model = list->getListBoxModel();
    for (int i = 0; i < model->getNumRows(); ++i)
        if (model->getNameForRow(i) == name) {
            list->selectRow(i);
            return;
        }
    throw std::runtime_error("Missing option: " + name.toStdString());
}
void chooseFolder(Component &browser, String name) {
    chooseRow(browser, "bank.folders", name);
}
void verifyOpeningTheme(const BankMotion &guitar) {
    const auto preview = composer::previewBandMidi(guitar.bytes(), false);
    const std::array riff{64,62,60,55,57,60,64,60,59,60,64,60};
    require(preview.notes.size() == 222 && preview.totalTicks == 45720 && std::abs(preview.bpm - 143.41852) < .001,
            "Never Meant preview lost its tempo or full length");
    require(std::equal(riff.begin(), riff.end(), preview.notes.begin(), [](int p, auto note) { return p == note.pitch; }),
            "Never Meant was reduced to chord tones");
    Book book;
    auto &lane = book.sketches[0];
    lane.performance = "import";
    lane.templateName = guitar.name;
    lane.templateMidi = guitar.bytes();
    lane.midiPath = guitar.bandPath();
    auto restored = decode(encode(book));
    const auto played = render(restored.sketches[0], 90, 4);
    require(played.notes.size() == preview.notes.size() && played.totalTicks == preview.totalTicks &&
            played.bpm == 90 && !played.drums && TimelineSend::hasSketches(restored),
            "Band part needs a chord or fails to follow the sketch tempo");
    require(std::equal(played.notes.begin(), played.notes.end(), preview.notes.begin(), [](auto a, auto b) {
        return a.startTick == b.startTick && a.endTick == b.endTick && a.pitch == b.pitch && a.velocity == b.velocity;
    }), "Applying and reopening changed the transcribed guitar part");
}
void testPreviewHarmony() {
    // One rest, a broken C chord, a strummed F/A and a G7.
    auto clip = composer::renderPerformance({{{},2}, {{60,64,67},2}, {{57,60,65},2}, {{55,59,62,65},2}});
    clip.notes[1].startTick += 240;
    clip.notes[2].startTick += 480;
    const auto midi = composer::performanceMidi(clip);
    const auto chords = composer::labelBandPreview(clip);
    require(chords == std::vector<std::string>{"Rest","C","F/A","G7"} &&
            clip.slotStarts == std::vector<int>{0,960,1920,2880}, "Chord estimates lost the arpeggio, bass or timing");
    require(composer::performanceMidi(clip) == midi, "Estimating chords changed the notes");
    auto kit = composer::renderPerformance({{{36,40,43},8}});
    kit.drums = true;
    require(composer::labelBandPreview(kit).empty(), "Kit keys were mistaken for a chord");
    const auto drumMidi = composer::performanceMidi(kit);
    require(composer::labelBandPreview(kit, midi) == chords && kit.slotStarts == clip.slotStarts &&
            composer::performanceMidi(kit) == drumMidi, "The guitar guide changed the drum playback");
}
void testBundledBrowser(const String &gallery) {
    testPreviewHarmony();
    auto bank = LocalBank::library();
    const auto opening = std::find_if(bank.motions.begin(), bank.motions.end(), [](const auto &motion) {
        return motion.path[1] == "Never Meant" && motion.path[2] == "02 Opening theme" && motion.group == "Guitar";
    });
    require(opening != bank.motions.end(), "Opening guitar transcription missing");
    verifyOpeningTheme(*opening);
    std::set<String> ids;
    for (const auto &motion : bank.motions) {
        if (motion.isBand()) {
            auto preview = composer::previewBandMidi(motion.bytes(), motion.drums());
            require(!preview.notes.empty() && preview.drums == motion.drums(), "Unplayable band part");
        } else {
            auto source = composer::importPerformanceMidi(motion.bytes());
            auto clip = composer::renderPerformance({{{57,60,64},8}}, source);
            require(clip.totalTicks == 3840 && !source.notes.empty(), "Unplayable bundled pattern");
        }
        require(ids.insert(motion.id).second, "Duplicate library identifier");
    }
    constexpr int bundledTracks = 1335 + 16 + 7278;
    require(ids.size() == bundledTracks, "Incomplete bundled library");
    const auto folder = File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("Test Bands", "", false);
    const auto riff = folder.getChildFile("Quarry/Tracks/Verse/Outro/Guitar/Room/Take 3/Riff.mid");
    const auto midi = composer::performanceMidi(composer::renderPerformance({{{55,59,62},4}}, "arp-prism"));
    require(riff.getParentDirectory().createDirectory().wasOk() && riff.replaceWithData(midi.data(), midi.size()), "create band fixture");
    const auto other = folder.getChildFile("Quarry/Tracks/Verse/Outro/Guitar/Room/Take 1/Riff.mid");
    require(other.getParentDirectory().createDirectory().wasOk() && riff.copyFileTo(other), "duplicate take fixture");
    const auto keys = folder.getChildFile("Ideas/Keys/Loose.midi");
    require(keys.getParentDirectory().createDirectory().wasOk() && riff.copyFileTo(keys)
            && riff.copyFileTo(folder.getChildFile("Ideas/Sketch.mid"))
            && riff.copyFileTo(folder.getChildFile("Standalone.mid")), "freeform folder fixtures");
    bank.loadBands(folder);
    BankBrowser browser(std::move(bank));
    browser.setSize(1120, 640);
    auto book = composerExample();
    auto &lane = book.sketches[0];
    lane.performance = "block";
    browser.showMotions(lane, 4);
    auto *results = dynamic_cast<ListBox *>(visibleId(browser, "bank.items"));
    auto *model = results ? results->getListBoxModel() : nullptr;
    require(model && model->getNumRows() == bundledTracks + 36 + 5, "All did not include band takes, library and presets");
    auto *folders = dynamic_cast<motion::Folders *>(visibleId(browser, "bank.folders"));
    require(folders != nullptr, "Missing folder tree");
    const KeyPress left(KeyPress::leftKey);
    chooseRow(browser, "bank.categories", "Library");
    require(model->getNumRows() == 1335, "Missing packaged motions without a local index");
    const int roots = folders->getListBoxModel()->getNumRows();
    chooseFolder(browser, "Performances");
    require(model->getNumRows() == 233, "Incomplete Performances family");
    require(folders->getListBoxModel()->getNumRows() == roots + 13, "Expected thirteen child folders");
    chooseFolder(browser, "Adagio");
    require(model->getNumRows() == 21 && model->getNameForRow(0) == "Accento", "Wrong folder");
    folders->keyPressed(left);
    require(model->getNumRows() == 233, "Parent did not include descendants");
    folders->keyPressed(left);
    require(folders->getListBoxModel()->getNumRows() == roots, "Folder did not collapse");
    chooseRow(browser, "bank.categories", "Bands");
    chooseFolder(browser, "Ideas");
    require(model->getNumRows() == 2, "Parent files or descendants lost");
    chooseFolder(browser, "Keys");
    require(model->getNumRows() == 1 && model->getNameForRow(0) == "Loose", "Nonstandard folders were remapped");
    for (auto node : {"Foxing","The Medic","02 Verse 1","Bar 005 - 12.375 bars"}) chooseFolder(browser, node);
    require(model->getNumRows() == 4, "Bundled song parts lost when opening a local folder");
    chooseFolder(browser, "Bass");
    require(model->getNumRows() == 1 && model->getNameForRow(0) == "02 Verse 1 - Bass", "Missing bundled bass");
    auto *roll = dynamic_cast<motion::PreviewRoll *>(visibleId(browser, "bank.roll"));
    require(roll && roll->selection.estimated && roll->selection.names.size() > 1, "Missing synchronized chord labels");
    const auto bassGuide = roll->selection.names;
    chooseFolder(browser, "Guitar");
    require(roll->selection.names == bassGuide, "Switching instruments changed the harmony");
    chooseFolder(browser, "Foxing");
    folders->keyPressed(left);
    for (auto node : {"Quarry","Tracks","Verse","Outro","Guitar","Room","Take 3"}) chooseFolder(browser, node);
    require(model->getNumRows() == 1 && model->getNameForRow(0) == "Riff", "Deep MIDI folder lost");
    browser.onMotion = [&](const BankMotion &m) { lane = m.assignedTo(lane); };
    press(browser, "Apply to Verse");
    browser.showMotions(decode(encode(book)).sketches[0], 4);
    require(folders->path().joinIntoString("/") == "Quarry/Tracks/Verse/Outro/Guitar/Room/Take 3",
            "Identical files from different takes confused on recall");
    chooseFolder(browser, "Glass Harbor");
    require(folders->path().size() == 1 && model->getNumRows() == 16, "Stale child after changing band");
    chooseFolder(browser, "Quarry");
    folders->keyPressed(left);
    for (auto node : {"Breakwater", "Verse", "Opening", "Drums"}) chooseFolder(browser, node);
    require(model->getNumRows() == 1 && model->getNameForRow(0) == "Dry backbeat", "Wrong band instrument");
    capturePage(browser, gallery, "band-path");
    press(browser, "Apply to Verse");
    auto restored = decode(encode(book));
    auto drumClip = render(restored.sketches[0], 100, 4);
    require(drumClip.drums, "Lost drum mapping on restore");
    Audition audition;
    audition.prepare(48000);
    audition.submit(drumClip);
    MidiBuffer notes;
    audition.process(128, notes);
    require(!notes.isEmpty() && (*notes.begin()).getMessage().isForChannel(10), "Wrong audition channel for kit");
    audition.stop();
    audition.process(128, notes);
    require(!notes.isEmpty() && (*notes.begin()).getMessage().isNoteOff() && (*notes.begin()).getMessage().isForChannel(10),
            "Interrupted drum preview left kit notes sounding");
    browser.showMotions(restored.sketches[0], 4);
    require(model->getNumRows() == 1 && folders->path().joinIntoString("/") == "Glass Harbor/Breakwater/Verse/Opening/Drums",
            "Band path not restored");
    folder.deleteRecursively();
}
void testInstalledBank(const String &gallery) {
    auto bank = LocalBank::read(LocalBank::defaultFolder());
    size_t performances = 0, notes = 0;
    for (const auto &item : bank.motions) {
        MemoryBlock data;
        require(item.midi.loadFileAsData(data), "missing bank MIDI");
        auto *start = static_cast<const uint8_t *>(data.getData());
        auto source = composer::importPerformanceMidi({start, start + data.getSize()});
        auto clip = composer::renderPerformance({{{57, 60, 64}, 4}}, source, 90, 4);
        notes += clip.notes.size();
        performances += item.family == "Performances";
    }
    for (const auto &set : bank.progressions) {
        auto chords = set.transposeTo(9);
        require(!chords.empty() && chords.size() <= 8, "invalid local progression");
    }
    for (const auto &color : bank.colors)
        for (int degree = 0; degree < 7; ++degree)
            require(color.colorDegree({57, harmony::Mode::NaturalMinor}, degree).has_value(),
                    "missing local color");
    require(performances > 0 && notes > 0 && !bank.progressions.empty(), "empty local bank");
    Processor p;
    p.prepareToPlay(48000, 128);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    addTestChords(*editor, 1);
    const auto beforeBrowse = p.revision();
    pressId(*editor, "sketch-2-performance");
    BankBrowser *browser = nullptr;
    for (auto *child : editor->getChildren())
        if (auto *b = dynamic_cast<BankBrowser *>(child))
            browser = b;
    require(browser && browser->isVisible(), "local browser not visible");
    auto *results = dynamic_cast<ListBox *>(visibleId(*browser, "bank.items"));
    auto *model = results ? results->getListBoxModel() : nullptr;
    require(model && model->getNumRows() >= 1387, "Perform did not open the full library");
    chooseRow(*browser, "bank.categories", "Library");
    require(model->getNumRows() == 1335, "Installed index duplicated the library");
    chooseFolder(*browser, "Performances");
    require(model && performances == 233 && model->getNumRows() == int(performances),
            "Performances must initially display all 233 indexed templates");
    std::set<String> displayed, expected;
    for (int i = 0; i < model->getNumRows(); ++i) displayed.insert(model->getNameForRow(i));
    for (const auto &item : bank.motions) if (item.family == "Performances") expected.insert(item.name);
    require(expected.size() == performances && displayed == expected, "Performances missing or duplicated in direct browser");
    capturePage(*editor, gallery, "motions");
    for (auto *child : browser->getChildren())
        if (auto *query = dynamic_cast<TextEditor *>(child)) {
            query->setText("Accento", false);
            query->onTextChange();
        }
    require(model->getNumRows() == 1 && model->getNameForRow(0) == "Accento", "scoped Accento search");
    press(*browser, "Play full");
    require(p.revision() == beforeBrowse, "browsing another row changed the song before Apply");
    press(*browser, "Apply to Sketch 2");
    require(p.snapshot().first.sketches[1].slots.empty(), "Assigning a performance must not invent chords");
    addTestChords(*editor, 2);
    const auto restored = decode(encode(p.snapshot().first));
    require(restored.sketches[1].templateName == "Accento" && restored.sketches[0].performance == "block",
            "wrong Sketch row assigned or selection lost on recall");
    auto *rowButton = dynamic_cast<TextButton *>(visibleId(*editor, "sketch-2-performance"));
    require(rowButton && rowButton->getButtonText() == "Accento", "performance name missing from its sketch row");
    const auto raw = render(restored.sketches[0], 90, 4), performed = render(restored.sketches[1], 90, 4);
    require(raw.totalTicks == performed.totalTicks && raw.notes.size() != performed.notes.size(),
            "two rows with the same chords did not play different performances");
    verifyRowPlay(p, *editor, 0, restored);
    verifyRowPlay(p, *editor, 1, restored);
    capturePage(*editor, gallery, "sketch-performances");
    pressId(*editor, "sketch-2-performance");
    require(model->getNameForRow(results->getSelectedRow()) == "Accento", "reopen lost assigned selection");
    press(*browser, "Block chords");
    require(p.snapshot().first.sketches[1].performance == "block", "cannot remove a row performance");
    pressId(*editor, "browse-performances");
    require(browser->isVisible() && model->getNumRows() >= 1387, "Perform did not reopen the full browser");
    chooseRow(*browser, "bank.categories", "Built-in");
    require(model->getNumRows() == int(composer::performanceCatalog().size()), "Library pattern duplicated as an import");
    int prism = -1;
    for (int i = 0; i < model->getNumRows(); ++i)
        if (model->getNameForRow(i) == "Prism") prism = i;
    require(prism >= 0, "missing built-in performance");
    results->selectRow(prism);
    capturePage(*editor, gallery, "built-in-performances");
    auto before = p.snapshot().first;
    press(*browser, "Play full");
    require(encode(before) == encode(p.snapshot().first), "audition edited the composition");
    press(*browser, "Apply to Sketch 2");
    before.sketches[1].performance = "arp-prism";
    require(encode(before) == encode(p.snapshot().first), "built-in assignment changed the lane");
    std::cout << bank.motions.size() << " templates, " << performances << " Performances, "
              << bank.progressions.size() << " progressions and " << bank.colors.size()
              << " color sets verified\n";
}
void testBindingAndMigration() {
    Processor p;
    p.prepareToPlay(48000, 128);
    auto [book, rev] = p.snapshot();
    book.bound = 2;
    book.sketches[2].slots = {{{"Am", 57, {57, 60, 64}}, 4}};
    require(p.commit(book, rev), "bind");
    AudioBuffer<float> audio(2, 128);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 36, uint8_t(96)), 22);
    p.processBlock(audio, midi);
    require(midi.getNumEvents() == 3 && audio.getMagnitude(0,128)==0.f, "bound keys must emit only MIDI");
    for (auto e : midi)
        require(e.samplePosition == 22 && e.getMessage().isNoteOn(), "binding onset");
    book.bound = -1;
    require(p.commit(book, rev + 1), "unbind");
    midi.clear();
    p.processBlock(audio, midi);
    require(midi.getNumEvents() == 3, "unbind must release held notes");
    auto xml = parseXML(encode(book));
    xml->setAttribute("page", 3); // A v2 set saved on Colors should reopen on Sketch.
    const auto oldState = xml->toString();
    p.setStateInformation(oldState.toRawUTF8(), int(oldState.getNumBytesAsUTF8()));
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    StringArray pages;
    for (auto *child : editor->getChildren())
        if (auto *tab = dynamic_cast<PageTab *>(child); tab && tab->isVisible()) pages.add(tab->getButtonText());
    require(pages == StringArray{"Sketch", "Guitar Chords", "Play Guitar"} && visibleId(*editor, "sketch-3-slot-1"),
            "legacy page did not reopen in the three-page Sketch workspace");
    require(encode(p.snapshot().first) == encode(book), "legacy page migration changed sketch data");
    xml->setAttribute("version", 1);
    xml->removeChildElement(xml->getChildElement(mainLane), true);
    auto migrated = decode(xml->toString());
    require(migrated.sketches[2].slots[0].chord.pitches == book.sketches[2].slots[0].chord.pitches &&
                migrated.sketches[mainLane].slots.empty() && migrated.bound == -1,
            "legacy host state migration");
}
void testColors() {
    harmony::Chord exotic{"Dm13(b5)",50,{50,53,56,60,64,67,71}};
    auto palette=rankedVariations(exotic);
    const std::array<std::string,6> firstRow{"Dm","Dmaj","Dsus2","Dsus4","Dm7","Dm9"};
    for (size_t i=0;i<firstRow.size();++i) require(palette.at(i).name==firstRow[i],"familiar variation displaced by a complex chord");
    require(rankedVariations(exotic,true).front().pitches==exotic.pitches,"explicit chord search lost its requested voicing");
    for (const auto &m : modes())
        for (size_t recipe = 0; recipe < colorRecipes().size(); ++recipe)
            for (int d = 1; d <= 7; ++d) {
                auto c = recipeChord({57, m.mode}, d, recipe);
                if (c) {
                    require(!c->pitches.empty(), "empty Colors pad");
                    harmony::foreignNotes({57, m.mode}, *c);
                }
            }
}
int main(int argc, char **argv) {
    try {
        ScopedJuceInitialiser_GUI gui;
        StringArray args(argv, argc);
        if (args.size() == 3 && args[1] == "--check-guitar-project") {
            Book book;
            const int rows = guitar::importProjectRows(book, File(args[2]).loadFileAsString());
            for (int i = 0; i < rows; ++i)
                std::cout << i + 1 << ": " << book.sketches[i].name << " (" << book.sketches[i].slots.size() << " chords)\n";
            return 0;
        }
        testImportAllGuitarRows();
        testMidiHandoff();
        testSessionSketchSend();
        testColors();
        testBindingAndMigration();
        testBuiltInBrowser();
        const auto gallery = args.contains("--gallery") ? args[args.indexOf("--gallery") + 1] : String{};
        testBundledBrowser(gallery);
        testSongSetup(gallery);
        testComposerDesignFlow(gallery);
        testPreviewIndicator(gallery);
        testGuitarPage(gallery);
        testNarrowingGrips(gallery);
        testPracticeSheets(gallery);
        testGuiAndRecall(args.contains("--png") ? args[args.indexOf("--png") + 1] : String{}, gallery);
        if (args.contains("--local-bank"))
            testInstalledBank(gallery);
        std::cout << "PASS: sketch remix, independent copies, recall, sample-exact audition vs SMF, note offs and "
                     "trailing rest\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
