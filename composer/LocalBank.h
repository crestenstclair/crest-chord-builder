#pragma once
#include "Harmony.h"
#include <juce_core/juce_core.h>

namespace crest {
struct Sketch;
struct BankMotion {
    juce::String name, family, group;
    juce::File midi;
    juce::StringArray path;
    juce::String id;
    juce::MemoryBlock embedded;
    juce::StringArray moods, genres;
    bool isBand() const { return family == "Bands"; }
    bool drums() const { return isBand() && group.equalsIgnoreCase("Drums"); }
    juce::String bandPath() const { return isBand() && path.isEmpty() ? "." : path.joinIntoString("/"); }
    std::vector<uint8_t> bytes() const;
    Sketch assignedTo(Sketch) const;
    juce::File dragFile() const;
};
struct BankSet {
    juce::String name, group;
    int tonic = 0;
    std::vector<harmony::Chord> reference;
    std::vector<harmony::Chord> transposeTo(int tonicPitchClass) const;
    std::optional<harmony::Chord> colorDegree(harmony::Scale, int column) const;
};
struct LocalBank {
    std::vector<BankMotion> motions;
    std::vector<BankSet> progressions, colors;
    static LocalBank library();
    std::vector<uint8_t> matchingGuitar(const BankMotion &) const;
    void addLocal(const LocalBank &);
    void loadBands(const juce::File &folder);
    static juce::File bandsPreference();
    static LocalBank read(const juce::File &directory);
    static juce::File defaultFolder();
};
} // namespace crest
