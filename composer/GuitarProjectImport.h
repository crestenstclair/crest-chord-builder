#pragma once
#include "Sketch.h"

namespace crest::guitar {
// Import all parts in file order. A single part targets the active lane; multiple
// parts start at Sketch 1. Validation errors leave the entire book untouched.
int importProjectRows(Book &, const juce::String &json);
}
