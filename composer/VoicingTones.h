#pragma once
#include <bit>
#include <vector>

namespace crest::harmony {
inline int pitchBit(int midi) { return 1 << (midi % 12); }
inline int pitchClasses(const std::vector<int> &pitches) {
    int mask = 0;
    for (int note : pitches) mask |= pitchBit(note);
    return mask;
}
struct VoicingTones {
    int allowed, required;
    // Builder's rule: a five-tone or larger chord may omit its perfect fifth.
    // Never omit an alteration, extension or other defining chord tone.
    static VoicingTones forChord(const std::vector<int> &notes, int root) {
        const int mask = pitchClasses(notes);
        return {mask, std::popcount(unsigned(mask)) >= 5 ? mask & ~pitchBit(root + 7) : mask};
    }
    bool accepts(int played) const { return !(played & ~allowed) && !(required & ~played); }
};
}
