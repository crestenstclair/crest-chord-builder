#include "LocalBank.h"
#include "Sketch.h"
#include <BinaryData.h>
#include <set>
using namespace juce;
namespace crest {
namespace {
int integer(const var &value, int low, int high) {
    const int n = static_cast<int>(value);
    if (!value.isInt() || n < low || n > high)
        throw std::invalid_argument("Invalid integer in bank index");
    return n;
}
const Array<var> &items(const var &value, int limit) {
    const auto *array = value.getArray();
    if (!array || array->size() > limit)
        throw std::invalid_argument("Invalid list in bank index");
    return *array;
}
BankSet readSet(const var &data) {
    BankSet set;
    set.name = data["name"].toString();
    set.group = data["group"].toString();
    set.tonic = integer(data.getProperty("tonic", 0), 0, 11);
    for (auto &item : items(data["slots"], 8)) {
        harmony::Chord chord;
        chord.root = 48 + integer(item["root"], 0, 11);
        chord.name = item["name"].toString().toStdString();
        for (auto &n : items(item["notes"], 16))
            chord.pitches.push_back(integer(n, 12, 115));
        std::sort(chord.pitches.begin(), chord.pitches.end());
        chord.pitches.erase(std::unique(chord.pitches.begin(), chord.pitches.end()), chord.pitches.end());
        if (chord.pitches.empty())
            throw std::invalid_argument("Empty chord in local bank");
        set.reference.push_back(std::move(chord));
    }
    return set;
}
std::string labelFor(const harmony::Chord &chord) {
    const auto signature = [&](const auto &p) {
        int mask = 0;
        for (int n : p)
            mask |= (1 << ((n % 12 - chord.root % 12 + 12) % 12));
        return mask;
    };
    const int notes = signature(chord.pitches);
    auto root = harmony::noteName(chord.root);
    auto name = root + " color";
    for (auto &c : harmony::variations({root, chord.root, {chord.root}}))
        if (c.root == chord.root && signature(c.pitches) == notes) {
            name = c.name;
            break;
        }
    const int bass = chord.pitches.front() % 12;
    if (bass != chord.root % 12)
        name += "/" + harmony::noteName(bass);
    return name;
}
} // namespace
std::vector<harmony::Chord> BankSet::transposeTo(int pc) const {
    int shift = (pc - tonic + 18) % 12 - 6;
    auto result = reference;
    for (auto &chord : result) {
        for (int &pitch : chord.pitches)
            pitch += shift;
        chord.root += shift;
        chord.name = labelFor(chord);
    }
    return result;
}
std::optional<harmony::Chord> BankSet::colorDegree(harmony::Scale scale, int column) const {
    // Most reference rows start in C major; two start in C natural minor.
    // Rotate through the source mode before transposing the actual grip.
    constexpr int starts[]{0, 1, 2, 3, 4, 5, 6, 5};
    if (reference.size() < 7 || column < 0 || column > 6)
        return {};
    const int sourceMode = (reference[2].root - reference[0].root + 12) % 12 == 3 ? 5 : 0;
    const int first = (starts[int(scale.mode)] - sourceMode + 7) % 7;
    const int sourceTonic = (scale.tonic - reference[first].root % 12 + tonic + 12) % 12;
    auto chord = transposeTo(sourceTonic)[size_t((first + column) % 7)];
    if (scale.mode == harmony::Mode::HarmonicMinor) {
        const int plainSeventh = (scale.tonic + 10) % 12;
        for (auto &pitch : chord.pitches)
            if (pitch % 12 == plainSeventh)
                ++pitch;
        if (chord.root % 12 == plainSeventh)
            ++chord.root;
        std::sort(chord.pitches.begin(), chord.pitches.end());
        chord.pitches.erase(std::unique(chord.pitches.begin(), chord.pitches.end()), chord.pitches.end());
        chord.name = labelFor(chord);
    }
    return chord;
}
File LocalBank::defaultFolder() {
    return File::getSpecialLocation(File::userHomeDirectory)
        .getChildFile("Library/Application Support/Crest Composer/Local Bank");
}
std::vector<uint8_t> BankMotion::bytes() const {
    MemoryBlock data;
    if (embedded.isEmpty() && (midi.getSize() > maxTemplateBytes || !midi.loadFileAsData(data)))
        throw std::runtime_error("Could not read pattern MIDI.");
    const auto &source = embedded.isEmpty() ? data : embedded;
    if (!source.getSize() || source.getSize() > maxTemplateBytes)
        throw std::invalid_argument("Use a MIDI template under 128 KB.");
    auto *begin = static_cast<const uint8_t *>(source.getData());
    return {begin, begin + source.getSize()};
}
Sketch BankMotion::assignedTo(Sketch lane) const {
    lane.performance = "import";
    lane.perform = true;
    lane.templateMidi = bytes();
    lane.templateName = name;
    lane.midiDrums = drums();
    lane.midiPath = bandPath();
    return lane;
}
File BankMotion::dragFile() const {
    if (embedded.isEmpty()) return midi;
    const auto folder = File::getSpecialLocation(File::tempDirectory).getChildFile("Crest Composer MIDI");
    if (folder.createDirectory().failed()) return {};
    const auto file = folder.getChildFile(File::createLegalFileName(name) + "-" + id + ".mid");
    return file.replaceWithData(embedded.getData(), embedded.getSize()) ? file : File{};
}
namespace {
StringArray strings(const var &value) {
    StringArray list;
    if (auto *array = value.getArray())
        for (const auto &s : *array) list.add(s.toString());
    return list;
}
void appendPatterns(LocalBank &bank, const var &rows) {
    bank.motions.reserve(bank.motions.size() + size_t(rows.size()));
    for (const auto &row : items(rows, 10000)) {
        MemoryOutputStream bytes;
        if (!Base64::convertFromBase64(bytes, row["midi"].toString()))
            throw std::runtime_error("Invalid bundled pattern.");
        bank.motions.push_back({row["name"].toString(), row["family"].toString(), row["group"].toString(), {},
                                strings(row["path"]), row["id"].toString(), bytes.getMemoryBlock(),
                                strings(row["moods"]), strings(row["genres"])});
    }
}
LocalBank bundledBank() {
    LocalBank bank;
    appendPatterns(bank, JSON::parse(String::fromUTF8(ComposerFonts::patterns_json, ComposerFonts::patterns_jsonSize)));
    MemoryInputStream packed(ComposerFonts::bands_gz, ComposerFonts::bands_gzSize, false);
    GZIPDecompressorInputStream bands(&packed, false, GZIPDecompressorInputStream::gzipFormat);
    appendPatterns(bank, JSON::parse(bands.readEntireStreamAsString()));
    return bank;
}
BankMotion bandTrack(const File &folder, const File &file) {
    const auto name = file.getFileNameWithoutExtension().trim().substring(0, 120);
    if (name.isEmpty()) return {};
    auto path = StringArray::fromTokens(file.getRelativePathFrom(folder), "/", "");
    path.remove(path.size() - 1);
    const StringArray instruments{"Guitar", "Bass", "Drums", "Other"};
    String group;
    if (instruments.contains(name, true)) group = name;
    else if (!path.isEmpty()) group = path[path.size() - 1];
    for (int i = path.size(); --i >= 0;)
        if (instruments.contains(path[i], true)) {
            group = path[i];
            break;
        }
    const auto key = "band-" + String::toHexString(file.getFullPathName().hashCode64());
    return {name, "Bands", group, file, path, key};
}
} // namespace
LocalBank LocalBank::library() {
    static const LocalBank bundled = bundledBank();
    return bundled;
}
std::vector<uint8_t> LocalBank::matchingGuitar(const BankMotion &track) const {
    if (!track.isBand() || track.embedded.isEmpty() || track.path.isEmpty() || track.group == "Guitar") return {};
    auto path = track.path;
    path.set(path.size() - 1, "Guitar");
    for (const auto &m : motions)
        if (!m.embedded.isEmpty() && m.isBand() && m.group == "Guitar" && m.path == path) return m.bytes();
    return {};
}
void LocalBank::addLocal(const LocalBank &local) {
    std::set<String> known;
    for (const auto &m : motions) known.insert(m.id);
    for (const auto &m : local.motions)
        if (known.insert(m.id).second) motions.push_back(m);
}
File LocalBank::bandsPreference() {
    return defaultFolder().getSiblingFile("Bands folder.txt");
}
void LocalBank::loadBands(const File &folder) {
    std::vector<BankMotion> tracks;
    int64 bytes = 0;
    for (const auto &entry : RangedDirectoryIterator(folder, true, "*.mid;*.midi", File::findFiles | File::ignoreHiddenFiles,
                                               File::FollowSymlinks::no)) {
        const auto file = entry.getFile();
        if (file.isSymbolicLink()) continue;
        auto track = bandTrack(folder, file);
        if (track.name.isEmpty()) continue;
        bytes += file.getSize();
        if (tracks.size() >= 10000 || bytes > 32 * 1024 * 1024)
            throw std::invalid_argument("Use up to 10,000 MIDI files and 32 MB.");
        try {
            composer::importPerformanceMidi(track.bytes(), track.drums());
            tracks.push_back(std::move(track));
        } catch (const std::exception &) {
            // An unreadable take shouldn't hide all other songs in the collection.
        }
    }
    if (tracks.empty())
        throw std::runtime_error("Choose a folder containing playable .mid or .midi files.");
    std::erase_if(motions, [](const BankMotion &m) { return m.isBand() && m.embedded.isEmpty(); });
    motions.insert(motions.end(), std::make_move_iterator(tracks.begin()), std::make_move_iterator(tracks.end()));
}
LocalBank LocalBank::read(const File &directory) {
    auto file = directory.getChildFile("index.json");
    if (!file.existsAsFile())
        throw std::runtime_error(
            "Local bank missing. Choose the folder containing index.json.");
    if (file.getSize() > 4 * 1024 * 1024)
        throw std::runtime_error("Local bank index exceeds size limit.");
    auto index = JSON::parse(file);
    integer(index["version"], 1, 1);
    LocalBank bank;
    auto motionDir = directory.getChildFile("motions");
    for (auto &m : items(index["motions"], 10000)) {
        auto path = m["midi"].toString();
        auto leaf = path.fromLastOccurrenceOf("/", false, false);
        if (path != "motions/" + leaf || !leaf.endsWithIgnoreCase(".mid") || leaf.containsAnyOf(":\\"))
            throw std::invalid_argument("Invalid MIDI path in bank");
        bank.motions.push_back(
            {m["name"].toString(), m["family"].toString(), m["group"].toString(), motionDir.getChildFile(leaf),
             {}, leaf.dropLastCharacters(4)});
    }
    for (auto &p : items(index["progressions"], 1000))
        bank.progressions.push_back(readSet(p));
    if (index.hasProperty("colors"))
        for (auto &p : items(index["colors"], 100))
            bank.colors.push_back(readSet(p));
    return bank;
}
} // namespace crest
