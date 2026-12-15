#include "WorkspaceStyle.h"
#include <BinaryData.h>
namespace crest::studio {
using namespace juce;
using namespace ComposerFonts;
Font sans(float height, bool bold) {
    static const auto regular = Typeface::createSystemTypefaceFor(DMSansRegular_ttf, DMSansRegular_ttfSize);
    static const auto heavy = Typeface::createSystemTypefaceFor(DMSansBold_ttf, DMSansBold_ttfSize);
    return Font(FontOptions(bold ? heavy : regular).withHeight(height));
}
Font mono(float height) {
    static const auto medium = Typeface::createSystemTypefaceFor(IBMPlexMonoMedium_ttf, IBMPlexMonoMedium_ttfSize);
    return Font(FontOptions(medium).withHeight(height));
}
} // namespace crest::studio
