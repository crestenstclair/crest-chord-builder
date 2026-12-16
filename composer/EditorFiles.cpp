#include "Editor.h"
#include "GuitarProjectImport.h"
using namespace juce;
namespace crest {
namespace {
File dragFile(const String &name) {
    auto dir = File::getSpecialLocation(File::tempDirectory).getChildFile("Crest Composer MIDI");
    auto ok = dir.createDirectory();
    if (ok.failed())
        throw std::runtime_error(ok.getErrorMessage().toStdString());
    return dir.getChildFile(File::createLegalFileName(name).substring(0, 60) + "-" +
                            Uuid().toString().substring(0, 12) + ".mid");
}
std::vector<uint8_t> readBytes(const File &f, int maxSize) {
    if (f.getSize() <= 0 || f.getSize() > maxSize)
        throw std::invalid_argument("File is empty or exceeds the size limit.");
    MemoryBlock data;
    if (!f.loadFileAsData(data) || data.getSize() > size_t(maxSize))
        throw std::runtime_error("Could not read file.");
    auto *begin = static_cast<const uint8_t *>(data.getData());
    return {begin, begin + data.getSize()};
}
void writeBytes(const File &f, const std::vector<uint8_t> &bytes) {
    if (!f.replaceWithData(bytes.data(), bytes.size()))
        throw std::runtime_error("Could not write MIDI file.");
}
} // namespace
void Editor::chooseFile(const String &caption, const String &filter, bool writing, const String &suggested,
                        std::function<void(const File &)> action) {
    auto dir = File::getSpecialLocation(File::userDocumentsDirectory);
    chooser = std::make_unique<FileChooser>(
        caption, suggested.isEmpty() ? dir : dir.getChildFile(File::createLegalFileName(suggested)), filter, true);
    auto flags = FileBrowserComponent::canSelectFiles |
                 (writing ? (FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting)
                          : FileBrowserComponent::openMode);
    chooser->launchAsync(flags, [self = Component::SafePointer<Editor>(this), gen = generation,
                                 action = std::move(action)](const FileChooser &picker) {
        if (!self)
            return;
        auto file = picker.getResult();
        if (file == File{})
            return;
        if (self->proc.revision() != gen) {
            self->message("Sketch changed while the file picker was open; try again.");
            return;
        }
        try {
            action(file);
        } catch (const std::exception &e) {
            self->message(e.what());
        }
    });
}
void Editor::saveMidi() {
    chooseFile("Save performed sketch", "*.mid", true, sketch().name + ".mid", [this](const File &file) {
        writeBytes(file, composer::performanceMidi(render(sketch(), proc.tempo(book), book.meter)));
        message("Saved " + file.getFullPathName());
    });
}
void Editor::exportGuitarSheet(int firstFret, guitar::LabelMode labels) {
    chooseFile("Save printable guitar sheet", "*.pdf", true, sketch().name + " - guitar.pdf",
               [this, firstFret, labels](const File &file) {
                   auto bytes = guitar::sheetPdf(sketch(), firstFret, labels);
                   if (!file.replaceWithData(bytes.getData(), bytes.getSize()))
                       throw std::runtime_error("Could not write guitar sheet.");
                   message("Saved printable guitar sheet: " + file.getFullPathName());
               });
}
void Editor::dragMidi() {
    try {
        auto file = dragFile(sketch().name);
        writeBytes(file, composer::performanceMidi(render(sketch(), proc.tempo(book), book.meter)));
        if (DragAndDropContainer::performExternalDragDropOfFiles({file.getFullPathName()}, false, &drag))
            message("Drop the MIDI file on a Live MIDI track.");
        else
            message("The host did not start the drag. Use Save MIDI.");
    } catch (const std::exception &e) {
        message(e.what());
    }
}
void Editor::updateSendButton() {
    sendClips.setEnabled(TimelineSend::hasSketches(book) && !timeline.pending());
}
void Editor::sendSketchClips() {
    try {
        message(timeline.sendSketches(book, proc.tempo(book)));
    } catch (const std::exception &e) {
        message(e.what());
    }
    updateSendButton();
}
void Editor::importMotion() {
    chooseFile("Choose a MIDI performance template", "*.mid;*.midi", false, {},
                [this](const File &file) { applyMotion(book.active, {file.getFileNameWithoutExtension(), {}, {}, file}, false); });
}
void Editor::applyMotion(int lane, const BankMotion &motion, bool demo) {
    auto bytes = motion.bytes();
    if (demo && motion.isBand()) {
        startPreview(composer::previewBandMidi(bytes, motion.drums()), {motion.name});
        return;
    }
    auto applied = book.sketches[lane];
    applied.templateMidi = std::move(bytes);
    applied.midiDrums = motion.drums();
    applied.midiPath = motion.bandPath();
    applied.templateName = motion.name;
    applied.performance = "import";
    usePerformance(lane, std::move(applied), demo);
}
Sketch Editor::performancePreview(int lane, const Sketch &source) const {
    auto playable = source;
    const bool silent = std::none_of(source.slots.begin(), source.slots.end(),
                                     [](const auto &s) { return !s.chord.pitches.empty(); });
    if (silent) {
        // Empty lanes inherit the current scale on focus. Audition without committing that change.
        const auto scale = source.slots.empty() ? book.sketches[book.active].scale : source.scale;
        playable.slots = {{lane == book.active ? candidate : harmony::degreeChord(scale, 1), 8}};
    }
    return playable;
}
void Editor::usePerformance(int lane, Sketch applied, bool demo) {
    applied.perform = true;
    const auto playable = demo ? performancePreview(lane, applied) : applied;
    const auto preview = render(playable, proc.tempo(book), book.meter);
    if (!demo) {
        const bool switchLane = lane != book.active;
        if (switchLane && applied.slots.empty()) applied.scale = sketch().scale;
        book.active = lane;
        sketch() = std::move(applied);
        if (!save()) return;
        if (switchLane) {
            degree = 1;
            selectSlot(0, false);
        }
        closeBank();
    }
    if (!preview.notes.empty() && (demo || playable.performance != "block")) startLanePreview(preview, playable, lane);
    else proc.audition.stop();
    message((demo ? "Audition: " : "Assigned: ") + performanceName(playable) + "  /  " + playable.name +
            (!demo && !playable.hasContent() ? ". Add a chord to hear it." : ""));
}
void Editor::browseBank(int lane) {
    proc.audition.stop();
    if (!browser) {
        auto bank = LocalBank::library();
        const auto folder = LocalBank::defaultFolder();
        try {
            if (folder.getChildFile("index.json").existsAsFile())
                bank.addLocal(LocalBank::read(folder));
        } catch (const std::exception &e) { message(e.what()); }
        const auto bands = LocalBank::bandsPreference().loadFileAsString().trim();
        try {
            if (File::isAbsolutePath(bands)) bank.loadBands(File(bands));
        } catch (const std::exception &e) { message(e.what()); }
        browser = std::make_unique<BankBrowser>(std::move(bank));
        addChildComponent(*browser);
        browser->onClose = [this] { closeBank(); };
    }
    browser->onMotion = [this, lane](const BankMotion &m, bool demo) {
        try {
            applyMotion(lane, m, demo);
        } catch (const std::exception &e) {
            message(e.what());
        }
    };
    browser->onPreset = [this, lane](const std::string &id, bool demo) {
        try {
            auto applied = book.sketches[lane];
            applied.performance = id;
            usePerformance(lane, std::move(applied), demo);
        } catch (const std::exception &e) {
            message(e.what());
        }
    };
    browser->showMotions(performancePreview(lane, book.sketches[lane]), book.meter);
    shade.setVisible(true);
    shade.toFront(false);
    browser->setVisible(true);
    browser->toFront(true);
    resized();
}
void Editor::closeBank() {
    if (browser && browser->isVisible()) {
        proc.audition.stop();
        browser->setVisible(false);
    }
    shade.setVisible(false);
}
void Editor::importGuitar() {
    chooseFile("Import all rows from a Crest Chord Builder project", "*.json", false, {}, [this](const File &file) {
        auto bytes = readBytes(file, 2 * 1024 * 1024);
        const int count = guitar::importProjectRows(book, String::fromUTF8(reinterpret_cast<const char *>(bytes.data()), int(bytes.size())));
        if (!save()) return;
        proc.audition.stop();
        picker = false;
        degree = 1;
        selectSlot(0, false);
        updatePage();
        message(count == 1 ? "Imported guitar part: " + sketch().name : "Imported all " + String(count) + " rows from " + file.getFileName() + ".");
    });
}
void Editor::exportGuitar() {
    std::vector<guitar::Part> parts;
    for (auto &row : book.sketches)
        if (!row.slots.empty()) {
            guitar::Part part{row.name, row.scale.tonic % 12, modes()[size_t(row.scale.mode)].guitarId, {}};
            for (const auto &s : row.slots) {
                if (s.chord.pitches.empty()) continue;
                if (s.guitarGrip) {
                    auto pitches = guitar::soundingPitches(*s.guitarGrip);
                    auto voiced = harmony::describeGrip(pitches, s.chord);
                    part.chords.push_back({voiced.name, voiced.root % 12, std::move(pitches), s.guitarGrip});
                } else part.chords.push_back({s.chord.name, s.chord.root % 12, s.chord.pitches});
            }
            if (!part.chords.empty())
                parts.push_back(std::move(part));
        }
    if (parts.empty()) {
        message("Add at least one chord before exporting a guitar project.");
        return;
    }
    try {
        auto json = guitar::writeProject(parts);
        chooseFile("Save harmony as a Crest guitar project", "*.json", true, "Composer sketches.crest.json",
                   [this, json](const File &file) {
                       if (!file.replaceWithText(json))
                           throw std::runtime_error("Could not write guitar project.");
                       message(
                           "Saved harmony to guitar parts. Rests and performance timing stay in the MIDI export.");
                   });
    } catch (const std::exception &e) {
        message(e.what());
    }
}
} // namespace crest
