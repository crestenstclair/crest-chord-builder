#include "GuitarSheet.h"
#include "StudioPad.h"

namespace crest::guitar {
using namespace juce;
String fretText(const Grip &grip) {
    StringArray cells;
    for (int f : grip)
        cells.add(f < 0 ? "x" : String(f));
    return cells.joinIntoString("  ");
}
String scaleTitle(harmony::Scale scale) {
    return String(harmony::noteName(scale.tonic)) + " " + modes().at(size_t(scale.mode)).name;
}
SheetChord sheetChord(const Slot &slot, const std::vector<Grip> &alternatives) {
    if (slot.chord.pitches.empty())
        return {"Rest", {}, true};
    auto grip = slot.guitarGrip;
    if (!grip && !alternatives.empty())
        grip = alternatives.front();
    if (!grip)
        return {slot.chord.name, {}};
    auto voiced = harmony::describeGrip(soundingPitches(*grip), slot.chord);
    return {voiced.name, grip, false, voiced.root};
}
namespace {
using IntervalNames = std::array<const char *, 12>;
int intervalFrom(int midi, int root) { return (midi % 12 - root % 12 + 12) % 12; }
String pitchLabel(int midi, int root, LabelMode mode, const IntervalNames &names) {
    return mode == LabelMode::notes ? String(harmony::noteName(midi)) : String(names[intervalFrom(midi, root)]);
}
IntervalNames chordIntervals(const Grip &grip, int root) {
    auto names = harmony::simpleIntervals;
    std::array<bool, 12> tones{};
    for (int n : soundingPitches(grip))
        tones[intervalFrom(n, root)] = true;
    if (tones[4])
        names[3] = "#2";
    if (tones[7])
        names[6] = "#4";
    if (tones[4] && !tones[7])
        names[8] = "#5";
    if (tones[3] && tones[6] && !tones[10] && !tones[11])
        names[9] = "bb7";
    return names;
}
void drawStringRow(Graphics &g, const std::array<String, 6> &labels, float x, float gap, float y, float height) {
    for (int i = 0; i < int(labels.size()); ++i)
        g.drawFittedText(labels[i].replace("b", String::fromUTF8("♭")).replace("#", String::fromUTF8("♯")),
                         Rectangle<float>(x + (i - .5f) * gap, y, gap, height).toNearestInt(), Justification::centred,
                         1);
}
} // namespace
std::array<String, 6> stringLabels(const Grip &grip, int root, LabelMode mode) {
    const auto names = chordIntervals(grip, root);
    std::array<String, 6> labels;
    for (int i = 0; i < int(grip.size()); ++i)
        if (grip[i] >= 0)
            labels[i] = pitchLabel(standardTuning[i] + grip[i], root, mode, names);
    return labels;
}
void drawGrip(Graphics &g, Rectangle<int> box, const Grip &grip, int root, LabelMode mode, Colour ink) {
    const int highest = *std::max_element(grip.begin(), grip.end());
    int first = 1;
    if (highest > 4) {
        first = std::min(highest, lastFret - 3);
        for (int f : grip)
            if (f > 0)
                first = std::min(first, f);
    }
    const int rows = std::max(4, highest - first + 1);
    auto body = box.toFloat().reduced(1);
    const float labelHeight = jlimit(12.f, 21.f, body.getHeight() * .1f), gutter = labelHeight * 1.45f;
    const float gridHeight = body.getHeight() - 2 * labelHeight;
    const float gap = std::min({(body.getWidth() - gutter) / 6, gridHeight / 5.7f, 31.f});
    if (gap <= 0)
        return;
    const float x = body.getCentreX() + gutter / 2 - 2.5f * gap;
    const float h = std::min(gap * 1.12f, gridHeight / rows), top = body.getCentreY() - h * rows * .5f;
    const auto guide = ink.withMultipliedAlpha(.8f);
    g.setColour(guide);
    g.setFont(studio::mono(jlimit(10.f, 16.f, labelHeight * .85f)));
    // A wide freestyle stretch may span 24 rows. Use exact frets per string rather than overlap the guides.
    if (h < 9.f) {
        std::array<String, 6> frets;
        for (int i = 0; i < int(grip.size()); ++i)
            frets[i] = grip[i] < 0 ? "x" : String(grip[i]);
        const float step = (body.getWidth() - gutter) / 6, start = body.getX() + gutter + step / 2;
        g.drawText("fr", body.getX(), body.getCentreY() - labelHeight, gutter, labelHeight, Justification::centredLeft);
        drawStringRow(g, frets, start, step, body.getCentreY() - labelHeight, labelHeight);
        drawStringRow(g, stringLabels(grip, root, mode), start, step, body.getCentreY(), labelHeight);
        return;
    }
    for (int row = 0; row < rows; ++row)
        g.drawText(String(first + row), Rectangle<float>{x - gap / 2 - gutter, top + row * h, gutter, h},
                   Justification::centred);
    for (int row = 0; row <= rows; ++row)
        g.drawLine(x, top + h * row, x + gap * 5, top + h * row, row == 0 && first == 1 ? 2.f : .75f);
    const float r = std::min(gap * .35f, h * .43f);
    for (int i = 0; i < 6; ++i) {
        float cx = x + i * gap;
        g.setColour(guide);
        g.drawLine(cx, top, cx, top + rows * h, .75f);
        if (grip[i] <= 0)
            g.drawText(String::fromUTF8(grip[i] < 0 ? "×" : "○"), int(cx - 10), int(top - labelHeight), 20,
                       int(labelHeight), Justification::centred);
        else {
            g.setColour(ink);
            g.fillEllipse(cx - r, top + (grip[i] - first + .5f) * h - r, 2 * r, 2 * r);
        }
    }
    g.setColour(ink);
    drawStringRow(g, stringLabels(grip, root, mode), x, gap, top + rows * h + 1, labelHeight);
}
Rectangle<float> NeckMap::cell(int string, int fret) const {
    const float gutter = std::min(32.f, bounds.getWidth() / (fretCount + 1));
    const float w = (bounds.getWidth() - gutter) / fretCount, h = bounds.getHeight() / 7.f;
    if (fret < firstFret)
        return {bounds.getX(), bounds.getY() + (5 - string) * h, gutter, h};
    return {bounds.getX() + gutter + (fret - firstFret) * w, bounds.getY() + (5 - string) * h, w, h};
}
std::optional<std::pair<int, int>> NeckMap::positionAt(Point<float> p) const {
    if (!bounds.contains(p))
        return {};
    auto first = cell(5, firstFret);
    if (p.x < first.getX())
        return {};
    int col = int((p.x - first.getX()) / first.getWidth());
    int row = int((p.y - bounds.getY()) / (bounds.getHeight() / 7.f));
    if (col >= fretCount || row >= 6)
        return {};
    return std::pair{5 - row, firstFret + col};
}
namespace {
struct NeckInk {
    Colour text, line, tone, tonic, selected, onSelected;
};
void drawString(Graphics &g, const NeckMap &map, int string, const std::array<bool, 12> &inScale, int tonic,
                const Grip &grip, const NeckInk &ink, const std::array<String, 12> &labels, bool paper) {
    auto label = map.cell(string, map.firstFret - 1);
    g.setColour(ink.text);
    g.setFont(studio::mono(13));
    g.drawText(harmony::noteName(standardTuning[string]), label, Justification::centred);
    g.setColour(ink.line);
    g.drawHorizontalLine(int(label.getCentreY()), label.getRight(), map.bounds.getRight());
    for (int f = map.firstFret; f < map.firstFret + map.fretCount; ++f) {
        const int pc = (standardTuning[string] + f) % 12;
        bool selected = grip[string] == f;
        if (!selected && !inScale[pc] && paper)
            continue;
        auto box = map.cell(string, f);
        const auto size = std::min(selected ? 24.f : 20.f, box.getHeight() - 3);
        auto marker = box.withSizeKeepingCentre(size + 6, size);
        if (inScale[pc] || selected || pc == tonic) {
            g.setColour(selected ? ink.selected : pc == tonic ? ink.tonic : ink.tone);
            g.fillRoundedRectangle(marker, size * .5f);
        }
        g.setFont(studio::mono(std::min(14.f, size * .8f)));
        g.setColour(selected ? ink.onSelected : inScale[pc] || pc == tonic ? ink.text : ink.text.withAlpha(.5f));
        g.drawText(labels[pc], marker, Justification::centred);
    }
}
} // namespace
void NeckMap::draw(Graphics &g, const harmony::ModalView &view, const Grip &grip, LabelMode mode, const studio::Theme *screen) const {
    const bool paper = screen == nullptr;
    const NeckInk ink =
        paper ? NeckInk{Colours::black, Colour(0xffaab5b9), Colour(0xffe8eff1), Colour(0xffa0d5d1), {}, {}}
              : NeckInk{screen->text, screen->line, screen->cell, screen->tint, screen->fill, screen->onFill};
    std::array<String, 12> labels;
    for (int pc = 0; pc < 12; ++pc)
        labels[pc] = String(mode == LabelMode::notes ? view.notes[pc] : view.intervals[pc])
                         .replace("b", String::fromUTF8("♭"))
                         .replace("#", String::fromUTF8("♯"));
    for (int f = firstFret; f < firstFret + fretCount; ++f) {
        auto label = cell(-1, f);
        g.setColour(ink.line);
        g.drawLine(label.getX(), bounds.getY(), label.getX(), label.getY(), f == 0 ? 2.f : .8f);
        g.setColour(ink.text);
        g.setFont(studio::mono(12));
        g.drawText(String(f), label, Justification::centred);
    }
    for (int s = 0; s < 6; ++s)
        drawString(g, *this, s, view.inScale, view.rootPC, grip, ink, labels, paper);
}
} // namespace crest::guitar
