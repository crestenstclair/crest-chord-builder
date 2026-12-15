#pragma once
#include "Sketch.h"

namespace crest {
// UI/QA fixture for the Verse 01 design state, never applied at processor startup.
inline Book composerExample() {
    Book book;
    book.bpm = 96;
    for (auto &part : book.sketches)
        part.scale = {50, harmony::Mode::NaturalMinor};
    auto &verse = book.sketches[0];
    verse.name = "Verse";
    verse.slots = {{{"Dm(add9)", 50, {50, 53, 57, 64}}, 4, guitar::Grip{-1, 5, 3, 2, 3, 0}},
                   {{"Bbmaj7", 46, {46, 53, 57, 62, 65}}, 4},
                   {{"Fadd9", 53, {53, 57, 60, 67}}, 4},
                   {{"Csus2", 48, {48, 50, 55, 60, 67}}, 4}};
    auto &chorus = book.sketches[1];
    chorus.name = "Chorus";
    chorus.slots = {
        {{"Am", 45, {45, 52, 57, 60, 64}}, 4}, {{"G", 43, {43, 47, 50, 55, 59, 67}}, 4}, {{"Rest", 0, {}}, 2}};
    return book;
}

// The two cadences from parts-zoo/research/composition-kb-2026-09-05/07-worked-study.md.
// Preserve the written bass and upper voices rather than regenerating generic triads.
inline Sketch forestStudy(bool ending) {
    Sketch s;
    s.name = juce::String::fromUTF8(ending ? "Misty forest · ending" : "Misty forest");
    s.scale = {50, harmony::Mode::NaturalMinor};
    const Slot dm7{{"Dm7", 38, {38, 53, 57, 60}}, 4}, bb{{"Bb", 34, {34, 53, 58, 62}}, 4},
        gm7{{"Gm7", 31, {31, 53, 58, 62}}, 4}, a7{{"A7", 33, {33, 52, 55, 61}}, 4}, dm{{"Dm", 38, {38, 53, 57, 62}}, 4};
    s.slots = {dm7, bb, ending ? a7 : gm7, ending ? dm : a7};
    return s;
}
} // namespace crest
