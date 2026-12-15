#include "WorkspaceStyle.h"
#include <BinaryData.h>
namespace crest::studio {
using namespace juce;
using namespace ComposerFonts;
Font sans(float height, bool bold) {
    static const auto heavy = Typeface::createSystemTypefaceFor(IBMPlexMonoSemiBold_ttf, IBMPlexMonoSemiBold_ttfSize);
    return bold ? Font(FontOptions(heavy).withHeight(height)) : mono(height);
}
Font mono(float height) {
    static const auto medium = Typeface::createSystemTypefaceFor(IBMPlexMonoMedium_ttf, IBMPlexMonoMedium_ttfSize);
    return Font(FontOptions(medium).withHeight(height));
}
Font pixel(float height) {
    static const auto face = Typeface::createSystemTypefaceFor(PixelifySansSemiBold_ttf, PixelifySansSemiBold_ttfSize);
    return Font(FontOptions(face).withHeight(height));
}
Font icons(float height) {
    static const auto face = Typeface::createSystemTypefaceFor(MaterialIconsRegular_ttf, MaterialIconsRegular_ttfSize);
    return Font(FontOptions(face).withHeight(height));
}
namespace {
const var &workspace() {
    static const var data = JSON::parse(String::fromUTF8(workspace_json, workspace_jsonSize));
    return data;
}
}
StringArray themeNames() {
    StringArray names;
    for (const auto &t : *workspace()["themes"].getArray()) names.add(t[0].toString());
    return names;
}
StringArray sceneNames() {
    StringArray names;
    for (const auto &s : *workspace()["scenes"].getArray()) names.add(s.toString());
    return names;
}
Appearance checked(Appearance a) {
    if (!isPositiveAndBelow(a.theme, workspace()["themes"].size())) a.theme = 0;
    if (!isPositiveAndBelow(a.scene, workspace()["scenes"].size())) a.scene = 0;
    return a;
}
int firstScene(int theme) { return 31 + theme * 8; }
int cycleScene(int scene, int delta) {
    const int start = scene < 31 ? 0 : firstScene((scene - 31) / 8);
    const int count = scene < 31 ? 31 : 8;
    return start + (scene - start + count + delta) % count;
}
String randomTitle(const String &current) {
    auto names = sceneNames();
    names.removeString(current);
    names.removeString("Original");
    return names[Random::getSystemRandom().nextInt(names.size())];
}
void Theme::load(Appearance a) {
    a = checked(a);
    const auto row = workspace()["themes"][a.theme][a.light ? 2 : 1].toString();
    const auto hex = StringArray::fromTokens(row, " ", "");
    const auto colour = [&](int index) { return Colour::fromString("ff" + hex[index]); };
    int i = 0;
    for (auto *c : {&bg, &panel, &cell, &line, &text, &dim, &accent, &fill, &onFill, &tint, &hero, &peach, &warm,
                    &ivory, &ebony, &keyLabel})
        *c = colour(i++);

    // Each Figma band is [palette token index, SVG path, opacity] in a 600 x 114 scene.
    static const auto scenes = JSON::parse(String::fromUTF8(banners_json, banners_jsonSize));
    artwork.clear();
    for (const auto &band : *scenes[a.scene].getArray())
        artwork.emplace_back(colour(int(band[0])).withAlpha(float(band[2])), Drawable::parseSVGPath(band[1].toString()));
}
const Theme &theme(const Component &c) {
    if (auto *t = dynamic_cast<const Theme *>(&c.getLookAndFeel())) return *t;
    static const auto fallback = [] { Theme t; t.load({}); return t; }();
    return fallback;
}
void Theme::panorama(Graphics &g, Rectangle<int> area) const {
    if (!g.clipRegionIntersects(area)) return;
    const auto fit = AffineTransform::scale(area.getWidth() / 600.f, area.getHeight() / 114.f)
                         .translated(float(area.getX()), float(area.getY()));
    for (const auto &[colour, path] : artwork) {
        g.setColour(colour);
        g.fillPath(path, fit);
    }
}
} // namespace crest::studio
