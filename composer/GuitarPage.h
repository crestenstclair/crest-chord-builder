#pragma once
#include "GuitarCard.h"
#include "GripGallery.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace crest {
class GuitarPage final : public juce::Component {
public:
    GuitarPage();
    void setContext(int lane, const Sketch &, int slot, bool discardDraft = false);
    // A degree pad can temporarily centre the neck; null restores the slot's harmonic root.
    void setFretboardRoot(std::optional<int> padRoot);
    void auditionDisplayed() const;
    bool isBrowsing() const {return gallery.isVisible();}
    void closeGallery();
    std::function<void()> onBrowseChanged;
    std::function<void(int)> onSelectSlot;
    std::function<void(int, guitar::LabelMode)> onSheetPdf;
    std::function<void(guitar::Grip)> onSave;
    std::function<void(const guitar::Grip &, const juce::String &)> onAudition;
    void resized() override;
    void paint(juce::Graphics &) override;
private:
    static constexpr auto defaultLabels = guitar::LabelMode::intervals;
    struct Neck : juce::Component {
        harmony::Scale scale;
        harmony::ModalView view = harmony::relativeMode(scale, scale.tonic);
        guitar::LabelMode labels = defaultLabels;
        guitar::Grip draft = guitar::silentGrip;
        guitar::Grip pins = guitar::silentGrip;
        std::optional<guitar::Grip> preview;
        int firstFret = 0, string = 5, fret = 0;
        std::function<void(int, int)> onFret;
        guitar::NeckMap map() const;
        void paint(juce::Graphics &) override;
        void mouseDown(const juce::MouseEvent &) override;
        bool keyPressed(const juce::KeyPress &) override;
    } neck;
    std::array<GuitarCard, slotLimit> cards;
    struct GripMenu : juce::ComboBox {
        std::function<void()> onBrowse;
        void showPopup() override { if (isEnabled() && onBrowse) onBrowse(); }
        void paint(juce::Graphics &) override;
        void resized() override { for (auto *child : getChildren()) child->setVisible(false); }
    } suggestions;
    GripGallery gallery;
    juce::Label modeHint;
    juce::TextButton noteNames{"Note names"}, intervals{"Intervals"};
    std::vector<guitar::Grip> choices;
    juce::TextButton previous{"<"}, next{">"}, saveDrawn{"Save drawn"};
    juce::TextButton clear{"Clear"}, revert{"Revert"}, listen{"Hear grip"}, saveGrip{"Save grip"},
        range{"Frets 0-12"}, pdf{"Save sheet PDF..."};
    juce::String sketchName, gripStatus;
    harmony::Chord displayedChord;
    juce::Rectangle<int> boardPanel, detailPanel, sheetHeading;
    int lane = -1, slot = 0;
    void resetDraft();
    void setLabelMode(guitar::LabelMode);
    void editFret(int string, int fret);
    void rebuildChoices();
    void chooseGrip(int index);
    void stepGrip(int delta);
    void followGrip(const guitar::Grip &);
    void updateInspector();
    void saveDisplayed(guitar::Grip);
    guitar::Grip displayedGrip() const { return neck.preview.value_or(neck.draft); }
};
}
