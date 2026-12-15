#include "GuitarProjectImport.h"
#include "GuitarBridge.h"
#include <algorithm>
#include <stdexcept>

namespace crest::guitar {
namespace {
Sketch sketchFromPart(const Part &part) {
    if (part.chords.size() > slotLimit)
        throw std::invalid_argument(("Split '" + part.name + "' in Builder: it exceeds eight chords per row.").toStdString());
    const auto mode = std::find_if(modes().begin(), modes().end(), [&](const auto &m) { return part.scale == m.guitarId; });
    if (mode == modes().end())
        throw std::invalid_argument(("Cannot import '" + part.name + "': unsupported scale '" + part.scale + "'.").toStdString());
    Sketch sketch;
    sketch.name = part.name;
    sketch.scale = {48 + part.tonic, mode->mode};
    for (const auto &chord : part.chords) {
        auto pitches = chord.notes; // readProject returns sounding pitches in ascending order
        pitches.erase(std::unique(pitches.begin(), pitches.end()), pitches.end());
        sketch.slots.push_back({{chord.name.toStdString(), 48 + chord.root, std::move(pitches)}, 4, chord.grip});
    }
    return sketch;
}
}

int importProjectRows(Book &book, const juce::String &json) {
    const auto parts = readProject(json);
    if (parts.size() > laneCount)
        throw std::invalid_argument(("This project has " + juce::String(parts.size()) +
            " parts. Split it into projects of up to eight parts (seven sketches plus Main Track).").toStdString());
    std::vector<Sketch> rows;
    for (const auto &part : parts) rows.push_back(sketchFromPart(part));
    const int first = rows.size() == 1 ? book.active : 0;
    std::move(rows.begin(), rows.end(), book.sketches.begin() + first);
    book.active = first;
    return int(rows.size());
}
}
