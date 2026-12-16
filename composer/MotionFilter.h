#pragma once
#include "MotionCatalogue.h"

namespace crest::motion {
inline const juce::StringArray categories{"All", "Library", "Built-in", "Bands", "Favourites", "Expressions", "Articulations", "Moods", "Genres"};
inline const juce::StringArray articulations{"Arpeggios", "Passages", "Strumming", "Chord Follow", "Bass Follow", "Divisi"};

struct Filter {
    juce::String category{"All"};
    bool byTag() const { return category == "Moods" || category == "Genres"; }
    bool acceptsCategory(const BankMotion &m, const Catalogue &catalogue) const {
        if (category == "Favourites") return catalogue.isFavourite(m);
        if (category == "Bands") return m.isBand();
        if (m.isBand()) return category == "All";
        if (category == "Expressions") return !articulations.contains(m.family);
        if (category == "Articulations") return articulations.contains(m.family);
        return category != "Built-in";
    }
    juce::StringArray foldersFor(const BankMotion &m) const {
        if (m.isBand()) {
            auto path = m.path;
            if (category != "Bands") path.insert(0, "Bands");
            return path;
        }
        auto path = juce::StringArray::fromTokens(m.group, "/", "");
        path.removeEmptyStrings();
        path.insert(0, m.family);
        return path;
    }
    juce::StringArray tagsFor(const Tags &tags) const {
        auto names = category == "Moods" ? tags.moods : tags.genres;
        if (names.isEmpty()) names.add("No linked tag");
        return names;
    }
    static bool matches(const BankMotion &m, const Catalogue &catalogue, const juce::String &search) {
        const auto &tags = catalogue.tags(m);
        return (m.name + " " + m.family + " " + m.group + " " + m.path.joinIntoString(" ") + " " + tags.moods.joinIntoString(" ") + " "
                + tags.genres.joinIntoString(" ")).containsIgnoreCase(search);
    }
};
} // namespace crest::motion
