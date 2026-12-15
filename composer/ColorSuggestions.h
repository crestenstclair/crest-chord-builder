#pragma once
#include "ColorControls.h"
#include "ColorRecipes.h"

namespace crest::palette_ui {
inline String normalizedSymbol(String symbol) {
    return symbol.trim()
        .removeCharacters(" -")
        .replace(String::charToString(0x266d), "b")
        .replace(String::charToString(0x266f), "#")
        .replace("major", "maj", true)
        .replace("minor", "m", true)
        .replace("min", "m", true);
}
inline int rootLength(const String &name) {
    if (name.isEmpty() || !String("ABCDEFG").containsChar(juce::CharacterFunctions::toUpperCase(name[0])))
        return 0;
    return name.length() > 1 && (name[1] == 'b' || name[1] == '#') ? 2 : 1;
}
inline int rootClass(const String &name) {
    constexpr int natural[]{9, 11, 0, 2, 4, 5, 7};
    int pc = natural[juce::CharacterFunctions::toUpperCase(name[0]) - 'A'];
    return (pc + (name.endsWith("#") ? 1 : name.endsWith("b") ? -1 : 0) + 12) % 12;
}
inline MaybeChord findChord(String input, harmony::Scale scale) {
    auto query = normalizedSymbol(input);
    int letters = rootLength(query);
    if (!letters)
        return {};
    auto spelling = query.substring(0, 1).toUpperCase() + query.substring(1, letters);
    int root = scale.tonic + (rootClass(spelling) - scale.tonic % 12 + 12) % 12;
    String symbol = spelling + query.substring(letters).upToFirstOccurrenceOf("/", false, false);
    if (symbol == spelling)
        symbol += "maj";
    auto options = harmony::variations({spelling.toStdString(), root, {root}});
    auto it = std::find_if(options.begin(), options.end(),
                           [&](const auto &c) { return normalizedSymbol(c.name).equalsIgnoreCase(symbol); });
    if (it == options.end())
        it = std::find_if(options.begin(), options.end(),
                          [&](const auto &c) { return normalizedSymbol(c.name).startsWithIgnoreCase(symbol); });
    if (it == options.end())
        return {};
    auto result = *it;
    if (query.contains("/")) {
        auto bass = query.fromFirstOccurrenceOf("/", false, false);
        if (rootLength(bass) == 0 || rootLength(bass) != bass.length())
            return {};
        int pc = rootClass(bass), low = result.pitches.front();
        if (low % 12 != pc) {
            int pitch = low - ((low - pc + 12) % 12);
            if (pitch < 0)
                return {};
            result.pitches.insert(result.pitches.begin(), pitch);
        }
        result.name += "/" + bass.substring(0, 1).toUpperCase().toStdString() + bass.substring(1).toStdString();
    }
    return result;
}

struct VoicingOption {
    const char *name;
    harmony::VoicingFamily family;
    const char *label;
};
inline constexpr auto voicingOptions =
    std::to_array<VoicingOption>({{"Dynamic", harmony::VoicingFamily::All, ""},
                                  {"1st inversion", harmony::VoicingFamily::Inversions, "Inversion 1"},
                                  {"2nd inversion", harmony::VoicingFamily::Inversions, "Inversion 2"},
                                  {"Open 1", harmony::VoicingFamily::Open, "Open 1"},
                                  {"Open 2", harmony::VoicingFamily::Open, "Open 2"},
                                  {"Guitar", harmony::VoicingFamily::Guitar, "Guitar"},
                                  {"Drop 2", harmony::VoicingFamily::Drop, "Drop 2"},
                                  {"Drop 3", harmony::VoicingFamily::Drop, "Drop 3"}});
inline MaybeChord shape(const Chord &chord, int filter, const std::vector<int> &previous) {
    if (filter < 0)
        return chord;
    if (filter == 0)
        return harmony::dynamicVoicing(chord, previous);
    auto option = voicingOptions[size_t(filter)];
    for (auto &choice : harmony::voicings(chord, option.family))
        if (choice.label.starts_with(option.label))
            return choice.chord;
    return {};
}

// Discover ranks cadential/third-related destination degrees first. A chromatic pool fills out
// borrowed and adventurous suggestions. The grouping uses the notes, not the source template's name.
class DiscoverChoices {
  public:
    DiscoverChoices(harmony::Scale s, int selectedDegree) : scale(s) {
        constexpr int ordered[]{3, 4, 5, 2, 1, 6, 0};
        for (int distance : ordered)
            addDegree((selectedDegree - 1 + distance) % 7 + 1);
        for (int distance : ordered)
            add(harmony::degreeChord(scale, (selectedDegree - 1 + distance) % 7 + 1, harmony::Stack::Seventh));
        int base = harmony::degreeChord(s, selectedDegree).root;
        for (int distance : {7, 5, 3, 8, 10, 2, 9, 4, 1, 6, 11, 0})
            addChromatic(base + distance);
        for (auto &pool : groups) orderByFamiliarity(pool);
    }
    std::vector<Chord> get(int filter) const {
        std::vector<Chord> result;
        if (filter) {
            append(result, groups[size_t(filter - 1)], 16);
            return result;
        }
        append(result, groups[0], 5);
        append(result, groups[1], 5);
        append(result, groups[2], 6);
        orderByFamiliarity(result);
        return result;
    }

  private:
    static void orderByFamiliarity(std::vector<Chord> &chords) {
        // Equal tiers keep the cadential / scale-fit order established above.
        std::stable_sort(chords.begin(), chords.end(), [](const Chord &a,const Chord &b) {
            return harmony::familiarity(a) < harmony::familiarity(b);
        });
    }
    static void append(std::vector<Chord> &out, const std::vector<Chord> &pool, int n) {
        out.insert(out.end(), pool.begin(), pool.begin() + std::min(size_t(n), pool.size()));
    }
    void add(Chord chord) {
        size_t bucket = std::min(size_t(2), harmony::foreignNotes(scale, chord).size());
        auto &pool = groups[bucket];
        if (std::none_of(pool.begin(), pool.end(), [&](const Chord &c) { return c.name == chord.name; }))
            pool.push_back(std::move(chord));
    }
    void addDegree(int d) {
        add(harmony::degreeChord(scale, d));
        const auto other =
            harmony::scaleNotes(scale)[2] - scale.tonic == 4 ? harmony::Mode::NaturalMinor : harmony::Mode::Major;
        add(harmony::degreeChord({scale.tonic, other}, d));
    }
    void addChromatic(int r) {
        auto source = Chord{harmony::noteName(r), r, {r, r + 4, r + 7}};
        for (auto &choice : harmony::variations(source))
            add(choice);
    }
    harmony::Scale scale;
    std::array<std::vector<Chord>, 3> groups;
};

class SlotSuggestions : public juce::Component {
  public:
    explicit SlotSuggestions(CardState &state) : events(state) {
        addAndMakeVisible(discover);
        addAndMakeVisible(variations);
        addAndMakeVisible(search);
        addChildComponent(pageButton);
        pageButton.onClick = [this] { ++page; refresh(); };
        search.setComponentID("find-chord");
        search.setName("Find any Chord");
        search.setTextToShowWhenEmpty("Find any Chord", studio::dim);
        search.setColour(juce::TextEditor::backgroundColourId, studio::bg);
        search.setColour(juce::TextEditor::outlineColourId, studio::line);
        search.setColour(juce::TextEditor::focusedOutlineColourId, studio::aqua);
        search.setFont(juce::FontOptions(13.f));
        search.setIndents(8, 3);
        search.setInputRestrictions(48);
        search.onTextChange = [this] { page=0; refresh(); };
        discover.onClick = [this] { showTab(false); };
        variations.onClick = [this] { showTab(true); };
        for (int i = 0; i < 8; ++i) {
            auto &b = filters[size_t(i)];
            b.setButtonText(voicingOptions[size_t(i)].name);
            b.tint = true;
            addAndMakeVisible(b);
            b.onClick = [this, i] {
                voicing = i == voicing ? -1 : i;
                refresh();
            };
        }
        int n = 0;
        for (auto name : {"All", "Diatonic", "Borrowed", "Adventurous"}) {
            int id = n++;
            auto &b = discoverFilters[size_t(id)];
            b.setButtonText(name);
            addChildComponent(b);
            b.onClick = [this, id] {
                discoverFilter = id;
                refresh();
            };
        }
        for (auto &c : cards) {
            addChildComponent(c);
            c.connect(events, Card::suggestion);
        }
        cards.front().reference = true;
        for (auto &c : bubbles) {
            addChildComponent(c);
            c.connect(events, Card::bubble);
        }
        showTab(true);
    }
    void setContext(harmony::Scale s, int d, std::vector<int> prev, MaybeChord slot) {
        scale = s;
        degree = d;
        previous = std::move(prev);
        selectedSlot = std::move(slot);
        page=0;
        search.setText({}, false);
        refresh();
    }
    void open() {
        search.setText({}, false);
        showTab(true);
    }
    void resized() override {
        auto area = getLocalBounds();
        auto head = area.removeFromTop(34);
        auto tabs = head;
        discover.setBounds(tabs.removeFromLeft(84));tabs.removeFromLeft(7);
        variations.setBounds(tabs.removeFromLeft(93));
        search.setBounds(head.removeFromRight(286));area.removeFromTop(12);
        head.removeFromRight(7);
        pageButton.setBounds(head.removeFromRight(140));
        auto segment=area.removeFromTop(34);voicingLabel=segment.removeFromLeft(60);
        auto place=[&segment](Chip &b){int w=juce::GlyphArrangement::getStringWidthInt(studio::sans(16),b.getButtonText())+28;b.setBounds(segment.removeFromLeft(w));segment.removeFromLeft(7);};
        if(isVariations) for(auto &f:filters) place(f); else for(auto &f:discoverFilters) place(f);
        area.removeFromTop(12);
        auto grid=[area](int i){int col=i%6,row=i/6;int w=(area.getWidth()-5*12)/6,h=(area.getHeight()-2*12)/3;return juce::Rectangle<int>{area.getX()+col*(w+12),area.getY()+row*(h+12),w,h};};
        for(int i=0;i<int(cards.size());++i) cards[i].setBounds(grid(i));
        for(int i=0;i<int(bubbles.size());++i) bubbles[i].setBounds(grid(i));
    }
    void paint(Graphics &g) override {
        g.fillAll(studio::bg);
        g.setColour(studio::dim);
        g.setFont(juce::FontOptions(12.f));
        studio::caption(g,isVariations ? "VOICING" : "DISCOVER",voicingLabel);
        if (noResults)
            g.drawText("No chord found. Try a symbol such as F#m7 or Bbmaj9.", getLocalBounds(),
                       Justification::centred);
    }

  private:
    void showTab(bool variationsTab) {
        events.clear();
        isVariations = variationsTab;
        page=0;
        pageButton.setVisible(false);
        variations.active = isVariations;
        discover.active = !isVariations;
        search.setVisible(isVariations);
        for (auto &f : filters)
            f.setVisible(isVariations);
        for (auto &f : discoverFilters)
            f.setVisible(!isVariations);
        for (auto &c : cards)
            c.setVisible(false);
        for (auto &c : bubbles)
            c.setVisible(false);
        resized();
        refresh();
    }
    void refresh() {
        if (isVariations) {
            for (int i = 0; i < 8; ++i) {
                filters[size_t(i)].active = i == voicing;
                filters[size_t(i)].repaint();
            }
            auto input = search.getText().trim();
            auto target = input.isNotEmpty() ? findChord(input, scale) : selectedSlot;
            if (!target && input.isEmpty())
                target = harmony::degreeChord(scale, degree);
            auto choices = target ? rankedVariations(*target,input.isNotEmpty()) : std::vector<Chord>{};
            noResults = choices.empty();
            const size_t pages = (choices.size() + cards.size() - 1) / cards.size();
            if (page >= pages) page=0;
            pageButton.setVisible(pages>1);
            pageButton.setButtonText("Page " + String(int(page+1)) + " / " + String(int(pages)) + String::fromUTF8("   ›"));
            for (size_t i = 0; i < cards.size(); ++i) {
                const size_t index = page * cards.size() + i;
                if (index >= choices.size()) {
                    cards[i].display({}, scale);
                    continue;
                }
                if (auto voiced = shape(choices[index], voicing, previous))
                    cards[i].display(voiced, scale);
                else
                    cards[i].unavailable(choices[index], scale, voicingOptions[size_t(voicing)].name);
            }
        } else {
            for (int i = 0; i < 4; ++i) {
                discoverFilters[size_t(i)].active = i == discoverFilter;
                discoverFilters[size_t(i)].repaint();
            }
            noResults = false;
            auto choices = DiscoverChoices(scale, degree).get(discoverFilter);
            for (size_t i = 0; i < bubbles.size(); ++i)
                bubbles[i].display(i < choices.size() ? MaybeChord(choices[i]) : MaybeChord{}, scale);
        }
        repaint();
    }
    CardState &events;
    Chip discover{"Discover", Chip::tab}, variations{"Variations", Chip::tab};
    juce::TextEditor search;
    juce::TextButton pageButton;
    size_t page = 0;
    using Segment = std::array<Chip, 8>;
    Segment filters{Chip({}, Chip::pill), Chip({}, Chip::pill), Chip({}, Chip::pill), Chip({}, Chip::pill),
                    Chip({}, Chip::pill), Chip({}, Chip::pill), Chip({}, Chip::pill), Chip({}, Chip::pill)};
    std::array<Chip, 4> discoverFilters{Chip({}, Chip::pill), Chip({}, Chip::pill), Chip({}, Chip::pill),
                                        Chip({}, Chip::pill)};
    std::array<Card, 18> cards;
    std::array<Card, 16> bubbles;
    juce::Rectangle<int> voicingLabel;
    harmony::Scale scale;
    MaybeChord selectedSlot;
    int degree = 1, voicing = -1, discoverFilter = 0;
    std::vector<int> previous;
    bool isVariations = true, noResults = false;
};
} // namespace crest::palette_ui
