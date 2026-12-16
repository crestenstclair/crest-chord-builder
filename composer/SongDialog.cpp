#include "SongDialog.h"

using namespace juce;
namespace crest {
namespace {
constexpr std::array<int, 8> scaleOrder{0, 5, 7, 1, 2, 3, 4, 6};
void placeRow(auto &buttons, Rectangle<int> r, int columns) {
    for (int i = 0; i < int(buttons.size()); ++i) {
        int col = i % columns;
        int x = r.getX() + col * (r.getWidth() + 8) / columns;
        int end = r.getX() + (col + 1) * (r.getWidth() + 8) / columns;
        buttons[i].setBounds(x, r.getY() + (i / columns) * 46, end - x - 8, r.getHeight());
    }
}
}
SongDialog::SongDialog() {
    setLookAndFeel(&look);
    setFocusContainerType(FocusContainerType::keyboardFocusContainer);
    setWantsKeyboardFocus(true);
    for (auto *c : std::initializer_list<Component *>{&name, &tempo, &themes, &banners, &previous, &next,
             &light, &random, &shuffle, &close, &slower, &faster, &cancel, &create, &host,
             &harmonyTab, &bannersTab, &themesTab})
        addAndMakeVisible(*c);
    name.setComponentID("song-name");
    tempo.setComponentID("song-tempo");
    name.setInputRestrictions(120);
    tempo.setInputRestrictions(3, "0123456789");
    for (auto *field : {&name, &tempo}) {
        field->setFont(studio::sans(19, true));
        field->setSelectAllWhenFocused(true);
        field->onEscapeKey = [this] { setVisible(false); };
        field->onReturnKey = [this] { submit(); };
    }
    tempo.setJustification(Justification::centred);
    tempo.onTextChange = [this] { host.setToggleState(false, dontSendNotification); };
    slower.onClick = [this] { tempo.setText(String(jlimit(30, 300, tempo.getText().getIntValue()-1))); };
    faster.onClick = [this] { tempo.setText(String(jlimit(30, 300, tempo.getText().getIntValue()+1))); };
    themes.addItemList(studio::themeNames(), 1);
    banners.addItemList(studio::sceneNames(), 1);
    themes.setName("Theme");
    banners.setName("Banner");
    themes.setTooltip("Theme");
    banners.setTooltip("Banner");
    for (int i = 0; i < themes.getNumItems(); ++i) {
        auto *tile = tiles.add(new ArtworkButton);
        addChildComponent(tile);
        tile->onClick = [this, tile] { draft.appearance = tile->view; preview(); };
    }
    themes.onChange = [this] {
        draft.appearance.theme = themes.getSelectedItemIndex();
        draft.appearance.scene = studio::firstScene(draft.appearance.theme);
        preview();
    };
    banners.onChange = [this] { draft.appearance.scene = banners.getSelectedItemIndex(); preview(); };
    light.onClick = [this] { draft.appearance.light = !draft.appearance.light; preview(); };
    shuffle.getProperties().set("glyph", 0xe043);
    shuffle.setTooltip("Random banner");
    shuffle.onClick = [this] {
        auto &scene = draft.appearance.scene;
        scene = studio::cycleScene(scene, 1 + Random::getSystemRandom().nextInt(scene < 31 ? 30 : 7));
        preview();
    };
    harmonyTab.onClick = [this] { showSection(Section::harmony); };
    bannersTab.onClick = [this] { showSection(Section::banners); };
    themesTab.onClick = [this] { showSection(Section::themes); };
    previous.onClick = [this] { draft.appearance.scene = studio::cycleScene(draft.appearance.scene, -1); preview(); };
    next.onClick = [this] { draft.appearance.scene = studio::cycleScene(draft.appearance.scene, 1); preview(); };
    random.onClick = [this] { name.setText(studio::randomTitle(name.getText())); };
    const auto addChoice = [this](TextButton &b, String title, int group) {
        addChildComponent(b);
        b.setButtonText(title);
        b.setRadioGroupId(group);
        b.setClickingTogglesState(true);
    };
    for (int i = 0; i < 12; ++i)
        addChoice(keys[i], std::array{"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"}[i], 1);
    for (int i = 0; i < int(scales.size()); ++i)
        addChoice(scales[i], modes()[scaleOrder[i]].name, 2);
    for (int i = 0; i < int(meters.size()); ++i)
        addChoice(meters[i], composer::meters[i].label(), 3);
    for (int i = 0; i < int(octaves.size()); ++i)
        addChoice(octaves[i], String(i + 2), 4);
    close.getProperties().set("glyph", 0xe5cd);
    cancel.onClick = close.onClick = [this] { setVisible(false); };
    create.onClick = [this] { submit(); };
    studio::primary(create);
}
SongDialog::~SongDialog() { setLookAndFeel(nullptr); }
void SongDialog::open(const Book &book, Mode page) {
    mode = page;
    const bool creating = mode == Mode::create;
    draft = creating ? Book{} : book;
    draft.appearance = studio::checked(book.appearance);
    if (creating) draft.appearance.scene = studio::firstScene(draft.appearance.theme);
    name.setText(draft.title, false);
    tempo.setText(String(draft.bpm), false);
    host.setToggleState(draft.hostTempo, dontSendNotification);
    create.setButtonText(creating ? "Create song" : "Apply");
    for (auto *c : std::initializer_list<Component *>{&slower, &tempo, &faster, &host}) c->setVisible(creating);
    for (auto *tab : {&harmonyTab, &bannersTab, &themesTab}) tab->setVisible(!creating);
    const auto scale = draft.sketches[draft.active].scale;
    keys[scale.tonic % 12].setToggleState(true, dontSendNotification);
    for (int i = 0; i < int(scales.size()); ++i)
        scales[i].setToggleState(scaleOrder[i] == int(scale.mode), dontSendNotification);
    octaves[scale.tonic / 12 - 3].setToggleState(true, dontSendNotification);
    for (int i = 0; i < int(meters.size()); ++i) {
        meters[i].setVisible(creating);
        meters[i].setToggleState(composer::meters[i].id == draft.meter, dontSendNotification);
    }
    showSection(Section::harmony);
    setVisible(true);
    toFront(true);
    if (isShowing()) {
        enterModalState(false);
        name.grabKeyboardFocus();
    }
}
void SongDialog::showSection(Section page) {
    section = page;
    const bool settings = section == Section::harmony;
    harmonyTab.setToggleState(settings, dontSendNotification);
    bannersTab.setToggleState(section == Section::banners, dontSendNotification);
    themesTab.setToggleState(section == Section::themes, dontSendNotification);
    for (auto &b : keys) b.setVisible(settings);
    for (auto &b : scales) b.setVisible(settings);
    for (auto &b : octaves) b.setVisible(settings && mode == Mode::edit);
    preview();
    resized();
}
void SongDialog::ArtworkButton::paintButton(Graphics &g, bool hot, bool down) {
    const auto &ui = studio::theme(*this);
    const auto edge = getToggleState() || hot || down || hasKeyboardFocus(false) ? ui.accent : ui.line;
    palette.surface(g, getLocalBounds(), palette.panel, edge);
    auto area = getLocalBounds().reduced(2);
    const bool compact = getHeight() < 100;
    g.setFont(studio::pixel(compact ? 17 : 21));
    g.setColour(palette.text);
    g.drawFittedText(getButtonText(), area.removeFromTop(compact ? 26 : 36).reduced(7, 0), Justification::centredLeft, 1);
    auto stripe = area.removeFromBottom(compact ? 22 : 30).reduced(6, compact ? 7 : 10);
    int width = stripe.getWidth() / 6;
    for (auto swatch : {palette.fill, palette.peach, palette.accent, palette.warm, palette.ivory, palette.dim}) {
        g.setColour(swatch);
        g.fillRoundedRectangle(stripe.removeFromLeft(width).reduced(2, 0).toFloat(), 2);
    }
    g.setColour(palette.hero);
    g.fillRect(area);
    palette.panorama(g, area);
}
void SongDialog::updateGallery() {
    const bool byTheme = section == Section::themes;
    const auto &view = draft.appearance;
    const int count = section == Section::harmony ? 0 : byTheme ? themes.getNumItems() : 8;
    for (int i = 0; i < tiles.size(); ++i) {
        auto &tile = *tiles[i];
        tile.setVisible(i < count);
        if (!tile.isVisible()) continue;
        const int scene = byTheme ? studio::firstScene(i) : studio::firstScene(view.theme) + i;
        const Appearance target{byTheme ? i : view.theme, scene, view.light};
        if (tile.view != target || tile.getButtonText().isEmpty()) {
            tile.view = target;
            tile.palette.load(target);
            tile.setButtonText(byTheme ? themes.getItemText(i) : banners.getItemText(scene));
            tile.repaint();
        }
        tile.setToggleState(byTheme ? i == view.theme : scene == view.scene, dontSendNotification);
    }
}
void SongDialog::preview() {
    look.apply(draft.appearance);
    sendLookAndFeelChange();
    name.applyColourToAllText(look.text);
    tempo.applyColourToAllText(look.text);
    light.setButtonText(draft.appearance.light ? "Dark" : "Light");
    themes.setSelectedItemIndex(draft.appearance.theme, dontSendNotification);
    banners.setSelectedItemIndex(draft.appearance.scene, dontSendNotification);
    updateGallery();
    repaint();
}
void SongDialog::submit() {
    draft.title = name.getText().trim();
    if (draft.title.isEmpty()) draft.title = "Untitled";
    auto &scale = draft.sketches[draft.active].scale;
    int octave = 3;
    for (int i = 0; i < int(octaves.size()); ++i)
        if (octaves[i].getToggleState()) octave = i + 2;
    for (int i = 0; i < 12; ++i) if (keys[i].getToggleState()) scale.tonic = (octave + 1) * 12 + i;
    for (int i = 0; i < int(scales.size()); ++i)
        if (scales[i].getToggleState()) scale.mode = modes()[scaleOrder[i]].mode;
    if (mode == Mode::create) {
        draft.bpm = jlimit(30, 300, tempo.getText().getIntValue());
        draft.hostTempo = host.getToggleState();
        for (int i = 0; i < int(meters.size()); ++i)
            if (meters[i].getToggleState()) draft.meter = composer::meters[i].id;
        for (auto &lane : draft.sketches) lane.scale = scale;
    }
    setVisible(false);
    onAccept(draft, mode == Mode::create);
}
bool SongDialog::keyPressed(const KeyPress &k) {
    if (k != KeyPress::escapeKey) return false;
    setVisible(false);
    return true;
}
Rectangle<int> SongDialog::panel() const {
    return getLocalBounds().withSizeKeepingCentre(704, mode == Mode::create ? 728 : 782);
}
void SongDialog::resized() {
    const auto p = panel();
    const auto x = p.getCentreX() - 324, y = p.getY();
    close.setBounds(p.getRight() - 64,y + 24,36,36);
    previous.setBounds(x + 12, y + 117, 32, 32);
    next.setBounds(x + 604, y + 117, 32, 32);
    themes.setBounds(x, y + 196, 220, 38);
    banners.setBounds(x + 228, y + 196, 268, 38);
    shuffle.setBounds(x + 504, y + 196, 38, 38);
    light.setBounds(x + 550, y + 196, 98, 38);
    name.setBounds(x, y + 278, 474, 44);
    random.setBounds(x + 484, y + 278, 164, 44);
    harmonyTab.setBounds(x, y + 342, 211, 34);
    bannersTab.setBounds(x + 219, y + 342, 210, 34);
    themesTab.setBounds(x + 437, y + 342, 211, 34);
    const int settings = p.getBottom() - 362;
    placeRow(keys, {x, settings, 648, 38}, 12);
    placeRow(scales, {x, settings + 82, 648, 38}, 4);
    placeRow(octaves, {x, settings + 210, 196, 38}, 3);
    slower.setBounds(x, y + 576, 40, 40);
    tempo.setBounds(x + 46, y + 576, 130, 40);
    faster.setBounds(x + 182, y + 576, 40, 40);
    placeRow(meters, {x + 246, y + 576, 402, 40}, 4);
    host.setBounds(x + 151, p.getBottom()-62, 118, 36);
    cancel.setBounds(x + 366, p.getBottom()-68, 108, 44);
    create.setBounds(x + 484, p.getBottom()-68, 164, 44);
    const int columns = section == Section::themes ? 5 : 4;
    const int height = section == Section::themes ? 94 : 141;
    for (int i = 0; i < tiles.size(); ++i) {
        const int col = i % columns;
        const int start = col * 656 / columns, end = (col + 1) * 656 / columns;
        tiles[i]->setBounds(x + start, y + 396 + i / columns * height, end - start - 8, height - 8);
    }
}
void SongDialog::paint(Graphics &g) {
    g.fillAll(look.bg.withAlpha(.80f));
    auto p = panel();
    look.surface(g, p);
    const int x = p.getCentreX() - 324, y = p.getY();
    g.setColour(look.text);
    g.setFont(studio::pixel(37));
    g.drawText(mode == Mode::create ? "New song" : "Song", x,y+20,500,44,Justification::centredLeft);
    g.setColour(look.hero);
    g.fillRoundedRectangle(float(x),float(y+80),648,106,4);
    look.panorama(g, {x+46,y+80,556,106});
    look.caption(g, "SONG NAME", {x,y+253,200,20});
    if (section == Section::harmony) {
        const String key = mode == Mode::create ? "KEY" : "KEY   /   " + draft.sketches[draft.active].name.toUpperCase();
        look.caption(g, key, {x,keys.front().getY()-25,648,20});
        look.caption(g, "SCALE", {x,scales.front().getY()-25,200,20});
    }
    if (mode == Mode::create) {
        look.caption(g, "TEMPO   /   BPM", {x,y+551,200,20});
        look.caption(g, "TIME SIGNATURE", {x+246,y+551,200,20});
        look.caption(g, "07 EMPTY LANES", {x,p.getBottom()-68,145,44});
    } else if (section == Section::harmony) {
        look.caption(g, "OCTAVE", {x,octaves.front().getY()-25,200,20});
        look.caption(g, "Existing chords keep their pitches.", {x+220,octaves.front().getY(),428,38});
    }
    g.setColour(look.line);
    g.drawHorizontalLine(p.getBottom()-88, float(x), float(x+648));
}
} // namespace crest
