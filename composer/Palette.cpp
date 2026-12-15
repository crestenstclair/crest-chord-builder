#include "Palette.h"
#include "ColorSuggestions.h"

namespace crest {
struct Palette::Content {
    explicit Content(Palette &owner) : state(owner), picker(state) {}
    palette_ui::CardState state;
    palette_ui::SlotSuggestions picker;
};
Palette::Palette() : content(std::make_unique<Content>(*this)) {
    addAndMakeVisible(content->picker);
}
Palette::~Palette() = default;
void Palette::setContext(harmony::Scale scale, int degree, std::vector<int> previous) {
    content->picker.setContext(scale, degree, std::move(previous), {});
}
void Palette::setContext(harmony::Scale scale, int degree, std::vector<int> previous, const harmony::Chord &slot) {
    content->picker.setContext(scale, degree, std::move(previous),
                        slot.pitches.empty() ? std::nullopt : std::optional(slot));
}
void Palette::openSlotPicker() {
    content->picker.open();
}
void Palette::openDiscover() {
    content->picker.open(false);
}
std::optional<harmony::Chord> Palette::selectedChord() const {
    return content->state.selected ? content->state.selected->sound : std::nullopt;
}
std::optional<harmony::Chord> Palette::hoveredChord() const {
    return content->state.hovered ? content->state.hovered->sound : std::nullopt;
}
void Palette::resized() {
    content->picker.setBounds(getLocalBounds());
}
} // namespace crest
