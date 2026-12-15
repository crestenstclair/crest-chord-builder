#include "ChordWorkshop.h"

namespace crest {
using namespace juce;
namespace {
constexpr int natural[]{0, 2, 4, 5, 7, 9, 11};
constexpr const char *qualityNames[]{"Major",     "Minor",         "Dominant",     "Diminished",
                                     "Augmented", "Suspended 2nd", "Suspended 4th"};
using Formula = std::array<int, 7>;
constexpr Formula formulas[]{{0, -1, 4, -1, 7, -1, -1}, {0, -1, 3, -1, 7, -1, -1}, {0, -1, 4, -1, 7, -1, 10},
                             {0, -1, 3, -1, 6, -1, -1}, {0, -1, 4, -1, 8, -1, -1}, {0, 2, -1, -1, 7, -1, -1},
                             {0, -1, -1, 5, 7, -1, -1}};
String interval(int pc) {
    return String(harmony::simpleIntervals[pc]).replace("b", String::fromUTF8("♭")).replace("#", String::fromUTF8("♯"));
}
void place(TextButton &b, Rectangle<int> &row, int w) { b.setBounds(row.removeFromLeft(w).reduced(3, 1)); }
} // namespace
void ChordWorkshop::Variant::paintButton(Graphics &g, bool hot, bool) {
    auto r = getLocalBounds();
    bool selected = getToggleState();
    Colour accent = inKey ? studio::mint : studio::peach;
    studio::surface(g, r,
                    selected ? studio::lime
                    : hot    ? studio::panel
                             : studio::cell,
                    selected ? studio::lime : accent);
    if (!inKey && !selected) {
        Path outline, dashes;
        outline.addRoundedRectangle(r.toFloat().reduced(.5f), 6);
        float lengths[]{4, 4};
        PathStrokeType(1.6f).createDashedStroke(dashes, outline, lengths, 2);
        g.setColour(studio::panel);
        g.fillPath(dashes);
    }
    auto txt = selected ? studio::dark : accent;
    g.setColour(txt);
    g.setFont(studio::sans(18, true));
    g.drawText(getButtonText(), r.removeFromTop(r.getHeight() * 6 / 10), Justification::centredBottom);
    studio::caption(g, inKey ? "In key" : "Out of key", r, txt, Justification::centred);
}
ChordWorkshop::ChordWorkshop() {
    for (auto *b : {&scaleTab, &neckTab, &clear, &back, &apply})
        addAndMakeVisible(*b);
    apply.setColour(TextButton::buttonColourId, studio::lime);
    apply.setColour(TextButton::textColourOffId, studio::dark);
    back.onClick = [this] {
        if (onBack)
            onBack();
    };
    apply.onClick = [this] {
        if (onApply && !chord.pitches.empty())
            onApply(chord, grip);
    };
    clear.onClick = [this] {
        steps.fill(-1);
        bass = -1;
        realize();
    };
    scaleTab.onClick = [this] { setView(false); };
    neckTab.onClick = [this] { setView(true); };
    for (int i = 0; i < 12; ++i) {
        auto &b = roots[i];
        addAndMakeVisible(b);
        b.setButtonText(String(harmony::noteName(i)).replace("b", String::fromUTF8("♭")));
        b.onClick = [this, i] {
            root = 48 + i;
            realize();
        };
    }
    for (int i = 0; i < 7; ++i) {
        auto &b = qualities[i];
        addAndMakeVisible(b);
        b.setButtonText(qualityNames[i]);
        b.onClick = [this, i] { setQuality(i); };
    }
    for (int i = 0; i < 13; ++i) {
        auto &b = basses[i];
        addAndMakeVisible(b);
        b.setButtonText(i == 0 ? String("Any") : i == 1 ? String::fromUTF8("Root · 1") : interval(i - 1) + " in bass");
        b.onClick = [this, i] {
            bass = i - 1;
            realize();
        };
    }
    const auto variant = [this](int d, int row, int pc, const char *label) {
        auto *b = variants.add(new Variant(d, row, pc, label));
        addAndMakeVisible(*b);
        b->onClick = [this, d, pc] {
            steps[d] = steps[d] == pc ? -1 : pc;
            realize();
        };
    };
    constexpr const char *degreeLabels[]{"1", "2 (9th)", "3", "4 (11th)", "5", "6 (13th)", "7"};
    for (int i = 0; i < 7; ++i)
        variant(i, 1, natural[i], degreeLabels[i]);
    variant(1, 0, 3, "♯2 (♯9th)");
    variant(3, 0, 6, "♯4 (♯11th)");
    variant(4, 0, 8, "♯5");
    variant(1, 2, 1, "♭2 (♭9th)");
    variant(2, 2, 3, "♭3");
    variant(4, 2, 6, "♭5");
    variant(5, 2, 8, "♭6 (♭13th)");
    variant(6, 2, 10, "♭7");
    variant(6, 3, 9, "♭♭7");
}
void ChordWorkshop::open(harmony::Scale s, const harmony::Chord &source, std::optional<guitar::Grip> saved, String lane,
                         int slot, bool replacing) {
    scale = s;
    chord = source;
    root = 48 + source.root % 12;
    bass = -1;
    grip = saved;
    if (!grip) {
        auto matches = guitar::suggestedGrips(chord);
        if (!matches.empty())
            grip = matches.front();
    }
    context = "CHORD WORKSHOP   /   " + lane.toUpperCase() + String::fromUTF8(" · SLOT ") + studio::index(slot + 1) +
              String::fromUTF8("   /   STANDARD TUNING · 6 STRINGS");
    apply.setButtonText((replacing ? "Replace slot " : "Add to slot ") + studio::index(slot + 1));
    readFormula();
    setView(false);
    refresh(false);
}
void ChordWorkshop::readFormula() {
    steps.fill(-1);
    constexpr int degreeForPc[]{0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    for (int pitch : chord.pitches) {
        int pc = (pitch - root + 132) % 12;
        steps[degreeForPc[pc]] = pc;
    }
}
void ChordWorkshop::setQuality(int i) {
    steps = formulas[i];
    bass = -1;
    realize();
}
void ChordWorkshop::realize() {
    std::vector<int> notes;
    if (bass >= 0 && std::find(steps.begin(), steps.end(), bass) == steps.end())
        bass = -1;
    for (int pc : steps)
        if (pc >= 0)
            notes.push_back(root + pc + (bass >= 0 && pc < bass ? 12 : 0));
    // Keep the selected harmonic root when a different bass could name the same pitch set.
    chord = harmony::describeGrip(notes, {"", root, {root}});
    grip.reset();
    if (!notes.empty()) {
        auto matches = guitar::suggestedGrips(chord);
        if (!matches.empty())
            grip = matches.front();
    }
    refresh(true);
}
void ChordWorkshop::refresh(bool audition) {
    auto mode = harmony::relativeMode(scale, root);
    for (auto *v : variants) {
        v->inKey = mode.inScale[(root + v->semitone) % 12];
        v->setToggleState(steps[v->degree] == v->semitone, dontSendNotification);
        v->repaint();
    }
    for (int i = 0; i < 12; ++i)
        roots[i].setToggleState(i == root % 12, dontSendNotification);
    for (int i = 0; i < 7; ++i)
        qualities[i].setToggleState(steps == formulas[i], dontSendNotification);
    for (int i = 0; i < 13; ++i) {
        basses[i].setVisible(!i || std::find(steps.begin(), steps.end(), i - 1) != steps.end());
        basses[i].setToggleState(i == bass + 1, dontSendNotification);
    }
    apply.setEnabled(!chord.pitches.empty());
    layoutChoices();
    repaint();
    if (audition && onPreview && !chord.pitches.empty())
        onPreview(chord);
}
void ChordWorkshop::setView(bool neck) {
    fretboard = neck;
    neckTab.setToggleState(neck, dontSendNotification);
    scaleTab.setToggleState(!neck, dontSendNotification);
    for (auto *v : variants)
        v->setVisible(!neck);
    resized();
    repaint();
}
void ChordWorkshop::mouseDown(const MouseEvent &e) {
    if (!fretboard)
        return;
    guitar::NeckMap map{neckBounds.toFloat(), 0};
    auto pos = map.positionAt(e.position);
    if (!pos)
        return;
    auto next = grip.value_or(guitar::silentGrip);
    auto [s, f] = *pos;
    next[s] = next[s] == f ? -1 : f;
    grip = guitar::validGrip(next) ? std::optional(next) : std::nullopt;
    chord = harmony::describeGrip(guitar::soundingPitches(next), chord);
    if (grip)
        root = 48 + chord.root % 12;
    bass = -1;
    readFormula();
    refresh(true);
}
void ChordWorkshop::layoutChoices() {
    auto r = controls.reduced(14, 9).withTrimmedLeft(136);
    auto line = r.removeFromTop(44);
    for (auto &b : basses)
        if (b.isVisible())
            place(b, line, b.getButtonText() == "Any" ? 70 : 102);
    line = r.removeFromTop(44);
    for (auto &b : roots)
        place(b, line, 77);
    line = r.removeFromTop(44);
    for (auto &b : qualities)
        place(b, line, 121);
}
Rectangle<int> ChordWorkshop::variantCell(int col, int row) const {
    auto r = edit.reduced(14, 6).withTrimmedLeft(126).withTrimmedTop(76).withTrimmedBottom(22);
    return {r.getX() + col * r.getWidth() / 7, r.getY() + row * r.getHeight() / 4, r.getWidth() / 7, r.getHeight() / 4};
}
void ChordWorkshop::resized() {
    auto r = getLocalBounds();
    identity = r.removeFromTop(99);
    r.removeFromTop(12);
    auto views = r.removeFromTop(34);
    place(neckTab, views, 121);
    place(scaleTab, views, 106);
    clear.setBounds(views.removeFromRight(60));
    r.removeFromTop(12);
    controls = r.removeFromTop(150);
    layoutChoices();
    r.removeFromTop(12);
    footer = r.removeFromBottom(85);
    auto actions = footer.reduced(14, 0);
    actions = actions.withSizeKeepingCentre(actions.getWidth(), 34);
    apply.setBounds(actions.removeFromRight(140));
    actions.removeFromRight(8);
    back.setBounds(actions.removeFromRight(125));
    r.removeFromBottom(12);
    edit = r;
    neckBounds = r.reduced(14, 10).withTrimmedTop(44).withTrimmedBottom(18);
    for (auto *v : variants)
        v->setBounds(variantCell(v->degree, v->row).reduced(3));
}
void ChordWorkshop::paint(Graphics &g) {
    for (auto r : {identity, controls, edit, footer})
        studio::surface(g, r);
    auto id = identity.reduced(15);
    studio::caption(g, context, id.removeFromTop(17), studio::lavender);
    g.setFont(studio::sans(38, true));
    g.setColour(studio::text);
    String name = chord.pitches.empty() ? String("No notes") : String(chord.name);
    int width = GlyphArrangement::getStringWidthInt(g.getCurrentFont(), name) + 22;
    g.drawText(name, id.removeFromLeft(width), Justification::centredLeft);
    StringArray formula;
    for (int pc : steps)
        if (pc >= 0)
            formula.add(interval(pc));
    g.setFont(studio::mono(20));
    g.setColour(studio::mint);
    g.drawText(formula.joinIntoString(" · "), id, Justification::centredLeft);
    g.setFont(studio::sans(16));
    g.setColour(studio::dim);
    g.drawText(guitar::scaleTitle(scale) + "   ·   intervals from " + harmony::noteName(root),
               clear.getBounds().withX(240).withRight(clear.getX()), Justification::centred);
    auto labels = controls.reduced(15, 9);
    for (auto label : {"Inversion", "Root", "Quality"})
        g.drawText(label, labels.removeFromTop(44), Justification::centredLeft);
    auto e = edit.reduced(15);
    g.setFont(studio::sans(24, true));
    g.setColour(studio::text);
    g.drawText(fretboard ? "Fretboard" : "Intervals", e.removeFromTop(31), Justification::centredLeft);
    if (fretboard) {
        g.setColour(studio::bg);
        g.fillRect(neckBounds);
        guitar::NeckMap{neckBounds.toFloat(), 0}.draw(g, harmony::relativeMode(scale, root),
                                                      grip.value_or(guitar::silentGrip), guitar::LabelMode::intervals,
                                                      false);
    } else {
        constexpr const char *groups[]{"Raised", "Natural", "Lowered", "Alternate"};
        for (int i = 0; i < 4; ++i)
            studio::caption(g, groups[i], variantCell(0, i).withX(e.getX()).withWidth(110));
        for (int i = 0; i < 7; ++i)
            studio::caption(g, String(i + 1), variantCell(i, 0).translated(0, -24).withHeight(24), studio::text,
                            Justification::centred);
        studio::caption(g, "SOLID  /  IN KEY      DASHED  /  OUT OF KEY      FILLED  /  SELECTED",
                        edit.reduced(15, 0).removeFromBottom(24));
    }
    auto foot = footer.reduced(15, 8);
    studio::caption(g, String::fromUTF8("CURRENT GRIP   /   BASS → TREBLE"), foot.removeFromTop(20));
    g.setFont(studio::mono(20));
    g.setColour(studio::text);
    g.drawText(grip ? guitar::fretText(*grip) : "No grip", foot.removeFromTop(28), Justification::centredLeft);
    studio::caption(g, String::fromUTF8("Open strings allowed · standard six-string tuning"), foot);
}
} // namespace crest
