#pragma once
#include "MotionCatalogue.h"

namespace crest::motion {
inline const juce::StringArray categories{"All", "Library", "Built-in", "Bands", "Favourites", "Expressions", "Articulations", "Moods", "Genres"};
inline const juce::StringArray articulations{"Arpeggios", "Passages", "Strumming", "Chord Follow", "Bass Follow", "Divisi"};
inline const juce::StringArray expressions{"Performances", "Phrases", "Rhythms", "Bass", "Melody", "Sequences", "StrummedSequences"};

struct Filter {
    juce::String category{"All"}, branch{"All families"}, group{"All subgroups"};
    juce::StringArray path;
    bool inPath(const BankMotion &m) const {
        if (m.path.isEmpty() || m.path.size() < path.size()) return false;
        for (int i = 0; i < path.size(); ++i)
            if (m.path[i] != path[i]) return false;
        return true;
    }
    bool byTag() const { return category == "Moods" || category == "Genres"; }
    static juce::String subgroup(const BankMotion &m) { return m.group.isEmpty() ? m.family : m.group; }
    const juce::StringArray &facet(const Tags &t) const { return category == "Moods" ? t.moods : t.genres; }
    bool acceptsCategory(const BankMotion &m, const Catalogue &catalogue) const {
        if (category == "Favourites") return catalogue.isFavourite(m);
        if (category == "Bands") return inPath(m);
        if (!m.path.isEmpty()) return category == "All";
        if (category == "Expressions") return !articulations.contains(m.family);
        if (category == "Articulations") return articulations.contains(m.family);
        return true;
    }
    bool acceptsBranch(const BankMotion &m, const Catalogue &catalogue) const {
        if (!acceptsCategory(m, catalogue)) return false;
        if (category == "Bands") return true;
        if (byTag()) {
            const auto &values = facet(catalogue.tags(m));
            return branch == "No linked tag" ? values.isEmpty() : values.contains(branch, true);
        }
        return branch == "All families" || branch == m.family;
    }
    bool accepts(const BankMotion &m, const Catalogue &catalogue, const juce::String &search) const {
        if (!acceptsBranch(m, catalogue)) return false;
        if (category != "Bands" && group != (byTag() ? "All families" : "All subgroups") && group != (byTag() ? m.family : subgroup(m)))
            return false;
        if (search.isEmpty()) return true;
        const auto &tags = catalogue.tags(m);
        return (m.name + " " + m.family + " " + m.group + " " + m.path.joinIntoString(" ") + " " + tags.moods.joinIntoString(" ") + " "
                + tags.genres.joinIntoString(" ")).containsIgnoreCase(search);
    }
    juce::StringArray branches(const LocalBank &bank, const Catalogue &catalogue) const {
        if (category == "Articulations") return articulations;
        juce::StringArray list;
        if (byTag()) {
            if (!catalogue.hasTagIndex()) return {};
            bool unlinked = false;
            for (const auto &m : bank.motions) {
                if (!acceptsCategory(m, catalogue)) continue;
                auto &values = facet(catalogue.tags(m));
                list.addArray(values);
                unlinked |= values.isEmpty();
            }
            list.removeDuplicates(true);
            list.sortNatural();
            if (unlinked) list.add("No linked tag");
            return list;
        }
        for (const auto &m : bank.motions)
            if (acceptsCategory(m, catalogue) && (category != "All" || m.path.isEmpty())) list.addIfNotAlreadyThere(m.family);
        list.sortNatural();
        if (category == "Expressions") {
            juce::StringArray ordered;
            for (const auto &family : expressions)
                if (list.contains(family)) ordered.add(family);
            return ordered;
        }
        if (list.contains("Performances")) {
            list.removeString("Performances");
            list.insert(0, "Performances");
        }
        list.insert(0, "All families");
        return list;
    }
    juce::StringArray groups(const LocalBank &bank, const Catalogue &catalogue) const {
        juce::StringArray list;
        for (const auto &m : bank.motions)
            if (acceptsBranch(m, catalogue) && (category != "All" || m.path.isEmpty()))
                list.addIfNotAlreadyThere(byTag() ? m.family : subgroup(m));
        list.sortNatural();
        if (!list.isEmpty()) {
            auto all = byTag() ? "All families" : "All subgroups";
            if (byTag() || branch == "All families" || list.size() > 1) list.insert(0, all);
        }
        return list;
    }
};
} // namespace crest::motion
