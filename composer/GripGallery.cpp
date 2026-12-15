#include "GripGallery.h"
namespace crest {
using namespace juce;
void GripGallery::Match::paintButton(Graphics &g, bool hot, bool) {
    studio::surface(g, getLocalBounds(), hot ? studio::cell : studio::panel, selected ? studio::lime : studio::line);
    auto r = getLocalBounds().reduced(12);
    auto head = r.removeFromTop(18);
    studio::caption(g, studio::index(index + 1), head);
    studio::caption(g, "MATCH", head, studio::dim, Justification::centredRight);
    g.setFont(studio::sans(22, true));
    g.setColour(studio::text);
    g.drawText(title, r.removeFromTop(34), Justification::centredLeft);
    studio::caption(g, guitar::fretText(grip), r.removeFromBottom(18), studio::lime);
    guitar::drawGrip(g, r, grip, root, labels, studio::lime);
}
GripGallery::GripGallery() {
    setOpaque(true);
    addAndMakeVisible(back);
    back.onClick = [this] { onBack(); };
    for (auto &card : cards) {
        addChildComponent(card);
        card.onClick = [this, &card] { onChoose(card.index); };
    }
}
void GripGallery::open(const std::vector<guitar::Grip> &choices, const harmony::Chord &target, guitar::LabelMode mode,
                       int selected) {
    matches = choices;
    chord = target;
    labels = mode;
    selection = selected;
    pages.clear();
    for (int start = 0; start < int(matches.size()); start += 8) {
        auto *b = pages.add(
            new TextButton(String(start + 1) + String::fromUTF8("–") + String(jmin(start + 8, int(matches.size())))));
        b->setComponentID("grip-page-" + String(start / 8 + 1));
        addAndMakeVisible(*b);
        b->onClick = [this, start] { turn(start / 8); };
    }
    turn(jmax(0, selected) / 8);
    resized();
}
void GripGallery::turn(int page) {
    currentPage = page;
    const int first = jlimit(0, jmax(0, pages.size() - 5), page - 2);
    for (int i = 0; i < pages.size(); ++i) {
        pages[i]->setVisible(i >= first && i < first + 5);
        pages[i]->setToggleState(i == page, dontSendNotification);
    }
    for (int i = 0; i < 8; ++i) {
        auto &card = cards[i];
        int idx = page * 8 + i;
        card.setVisible(idx < int(matches.size()));
        if (!card.isVisible())
            continue;
        card.index = idx;
        card.grip = matches[idx];
        card.root = chord.root;
        card.labels = labels;
        card.selected = idx == selection;
        card.title = chord.name;
        card.setButtonText("Grip " + String(idx + 1));
        card.repaint();
    }
    resized();
}
void GripGallery::resized() {
    auto r = getLocalBounds();
    auto head = r.removeFromTop(59);
    back.setBounds(head.removeFromRight(122).withSizeKeepingCentre(122, 34));
    r.removeFromTop(12);
    auto tabs = r.removeFromTop(34);
    for (int i = pages.size(); --i >= 0;)
        if (pages[i]->isVisible())
            pages[i]->setBounds(tabs.removeFromRight(84).reduced(3, 0));
    r.removeFromTop(12);
    for (int i = 0; i < 8; ++i) {
        auto box = r;
        const int w = r.getWidth() / 4, h = r.getHeight() / 2;
        cards[i].setBounds(box.withPosition(r.getX() + (i % 4) * w, r.getY() + (i / 4) * h).withSize(w, h).reduced(4));
    }
}
void GripGallery::paint(Graphics &g) {
    g.fillAll(studio::bg);
    auto r = getLocalBounds();
    studio::heading(g, r.removeFromTop(59), "GUITAR CHORDS   /   VOICINGS", "Choose a grip");
    r.removeFromTop(12);
    g.setColour(studio::text);
    g.setFont(studio::sans(20, true));
    g.drawText(String(int(matches.size())) + " matching grips", r.removeFromTop(34), Justification::centredLeft);
}
} // namespace crest
