#include "ColorRecipes.h"
#include "GuitarGrip.h"
#include "Performance.h"
#include "PreviewHarmony.h"
#include <emscripten/bind.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
using namespace crest;
using namespace crest::harmony;
using namespace crest::composer;
using emscripten::val;
using emscripten::vecFromJSArray;

Scale scale(const val &lane) {
    return {lane["tonic"].as<int>(), static_cast<Mode>(lane["mode"].as<int>())};
}

Chord readChord(const val &item) {
    return {item["name"].as<std::string>(), item["root"].as<int>(), vecFromJSArray<int>(item["pitches"])};
}

val chordValue(const Chord &chord) {
    auto item = val::object();
    item.set("name", chord.name);
    item.set("root", chord.root);
    item.set("pitches", val::array(chord.pitches));
    return item;
}

val catalog() {
    auto data = val::object(), styles = val::array(), recipes = val::array();
    for (const auto &preset : performanceCatalog()) {
        auto item = val::object();
        item.set("id", preset.id);
        item.set("name", preset.name);
        item.set("family", preset.family);
        styles.call<void>("push", item);
    }
    for (const auto &recipe : colorRecipes())
        recipes.call<void>("push", recipe.bankName.empty() ? recipe.family + " / " + recipe.name : "");
    data.set("styles", styles);
    data.set("recipes", recipes);
    return data;
}

val palette(val lane, int recipe) {
    const auto key = scale(lane);
    auto result = val::array();
    for (int i = 1; i <= 7; ++i) {
        auto chord = recipe < 0 ? degreeChord(key, i, recipe == -1 ? Stack::Triad : Stack::Seventh)
                                : recipeChord(key, i, recipe).value_or(degreeChord(key, i));
        auto item = chordValue(chord);
        item.set("inKey", inScale(key, chord));
        result.call<void>("push", item);
    }
    return result;
}

val choices(val lane, val source, int degree) {
    const auto chord = readChord(source);
    auto result = val::array();
    auto add = [&](const Chord &c, const std::string &group, const std::string &label) {
        auto item = chordValue(c);
        item.set("group", group);
        item.set("label", label);
        item.set("inKey", inScale(scale(lane), c));
        result.call<void>("push", item);
    };
    for (const auto &c : rankedVariations(chord, true)) add(c, "Variations", c.name);
    for (const auto &v : voicings(chord)) add(v.chord, "Voicings", v.label);
    if (degree >= 1 && degree <= 7)
        for (const auto &s : substitutions(scale(lane), degree)) add(s.chord, "Substitutions", s.label);
    return result;
}

guitar::Grip readGrip(val array) {
    guitar::Grip grip;
    for (unsigned i = 0; i < grip.size(); ++i) grip[i] = array[i].as<int>();
    return grip;
}

val describe(val frets, val source) {
    return chordValue(describeGrip(guitar::soundingPitches(readGrip(frets)), readChord(source)));
}

val grips(val item, val pins) {
    const auto chord = readChord(item);
    auto matches = pins.isNull() ? guitar::suggestedGrips(chord) : guitar::matchingGrips(chord, readGrip(pins));
    auto result = val::array();
    for (auto &match : matches) result.call<void>("push", val::array(match.begin(), match.end()));
    return result;
}

val modeView(val lane, int root) {
    auto mode = relativeMode(scale(lane), root);
    auto result = val::object();
    result.set("name", mode.modeName);
    auto membership = val::array();
    for (bool member : mode.inScale) membership.call<void>("push", member);
    result.set("inScale", membership);
    result.set("intervals", val::array(mode.intervals.begin(), mode.intervals.end()));
    result.set("notes", val::array(mode.notes.begin(), mode.notes.end()));
    return result;
}

std::vector<PerformanceSlot> slots(val lane, int meter, double speed) {
    std::vector<PerformanceSlot> result;
    std::vector<int> previous;
    auto items = lane["slots"];
    const bool group = lane["groupVoices"].as<bool>();
    for (unsigned i = 0; i < items["length"].as<unsigned>(); ++i) {
        auto chord = readChord(items[i]);
        if (group && !chord.pitches.empty()) {
            chord = dynamicVoicing(chord, previous);
            previous = chord.pitches;
        }
        result.push_back({chord.pitches, speed * timeSignature(meter).quarters() * items[i]["quarterBars"].as<int>() / 4.0});
    }
    return result;
}

void warpTime(PerformanceRender &clip, double speed, double swing) {
    clip.totalTicks = std::lround(clip.totalTicks / speed);
    const auto warp = [&](int source) {
        double beats = source / (speed * performancePPQ), f = beats - std::floor(beats);
        double fraction = f < .5 ? 2 * f * swing : swing + 2 * (f - .5) * (1. - swing);
        return int(std::lround((std::floor(beats) + fraction) * performancePPQ));
    };
    for (auto &tick : clip.slotStarts) tick = std::clamp(warp(tick), 0, clip.totalTicks - 1);
    for (auto &n : clip.notes) {
        n.startTick = std::clamp(warp(n.startTick), 0, clip.totalTicks - 1);
        n.endTick = std::clamp(warp(n.endTick), n.startTick + 1, clip.totalTicks);
    }
}

val clipView(const PerformanceRender &clip) {
    auto output = val::object(), events = val::array();
    for (const auto &n : clip.notes)
        events.call<void>("push", val::array(std::vector<int>{n.startTick, n.endTick, n.pitch, n.velocity}));
    output.set("events", events);
    output.set("drums", clip.drums);
    output.set("ticks", clip.totalTicks);
    output.set("slotStarts", val::array(clip.slotStarts));
    output.set("ppq", performancePPQ);
    output.set("bpm", clip.bpm);
    return output;
}

val previewBand(val midi, bool drums, bool labelChords, val guitar) {
    try {
        auto clip = previewBandMidi(vecFromJSArray<uint8_t>(midi), drums);
        if (!labelChords) return clipView(clip);
        const auto names = guitar.isUndefined() ? labelBandPreview(clip)
                                               : labelBandPreview(clip, vecFromJSArray<uint8_t>(guitar));
        auto output = clipView(clip);
        output.set("chords", val::array(names));
        return output;
    } catch (const std::exception &error) {
        auto output = val::object();
        output.set("error", std::string(error.what()));
        return output;
    }
}

PerformanceRender laneClip(const val &lane, const std::string &id, const std::vector<PerformanceSlot> &notes,
                           int bpm, int meter) {
    if (id != "import") return renderPerformance(notes, id, bpm, meter);
    const auto bytes = vecFromJSArray<uint8_t>(lane["midi"]);
    const bool drums = lane["midiDrums"].isTrue();
    if (lane["midiPath"].as<bool>()) return renderBandMidi(bytes, drums, notes, bpm, meter);
    return renderPerformance(notes, importPerformanceMidi(bytes, drums), bpm, meter);
}

val render(val lane, int bpm, int meter, bool exportMidi) {
    auto output = val::object();
    try {
        const bool perform = lane["perform"].as<bool>();
        const double speed = perform ? lane["speed"].as<double>() : 1.;
        const auto id = perform ? lane["performance"].as<std::string>() : "block";
        auto clip = laneClip(lane, id, slots(lane, meter, speed), bpm, meter);
        warpTime(clip, speed, lane["swing"].as<int>() / 100.);
        if (exportMidi) {
            const auto bytes = performanceMidi(clip);
            output.set("midi", val(emscripten::typed_memory_view(bytes.size(), bytes.data())).call<val>("slice"));
            return output;
        }
        return clipView(clip);
    } catch (const std::exception &error) {
        output.set("error", std::string(error.what()));
    }
    return output;
}

std::string checkMidi(val bytes, bool drums) {
    try {
        importPerformanceMidi(vecFromJSArray<uint8_t>(bytes), drums);
        return {};
    } catch (const std::exception &error) {
        return error.what();
    }
}

val dynamic(val chord, val previous) {
    return chordValue(dynamicVoicing(readChord(chord), vecFromJSArray<int>(previous)));
}
}

EMSCRIPTEN_BINDINGS(crest) {
    emscripten::function("catalog", &catalog);
    emscripten::function("palette", &palette);
    emscripten::function("choices", &choices);
    emscripten::function("grips", &grips);
    emscripten::function("describe", &describe);
    emscripten::function("modeView", &modeView);
    emscripten::function("renderLane", &render);
    emscripten::function("previewBand", &previewBand);
    emscripten::function("checkMidi", &checkMidi);
    emscripten::function("dynamic", &dynamic);
}
