#pragma once
#include "Harmony.h"
#include <array>
#include <optional>
#include <vector>

namespace crest::guitar {
inline constexpr std::array standardTuning{40, 45, 50, 55, 59, 64};
using Grip = std::array<int, standardTuning.size()>; // bass to treble; -1 mutes, 0 opens
inline constexpr Grip silentGrip{-1, -1, -1, -1, -1, -1};
inline constexpr int lastFret = 24;
bool validGrip(const Grip &);
std::vector<int> soundingPitches(const Grip &); // sorted, including doubled pitches
std::optional<Grip> exactGrip(const std::vector<int> &pitches);
// Complete, comfortable voicings first; prefer fewer strings within each difficulty band.
std::vector<Grip> suggestedGrips(const harmony::Chord &);
// Search within the pins (-1 leaves a string free), using the same ranking.
// Existing inversions retain their bass. Extended chords may omit the perfect fifth as a fallback.
std::vector<Grip> matchingGrips(const harmony::Chord &, const Grip &pins);
}
