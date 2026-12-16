# Crest Composer for the web

[Open Sketch](https://crestenstclair.github.io/crest-chord-builder/composer/) · [Songwriting Cards](https://crestenstclair.github.io/crest-chord-builder/composer/#cards) · [Public library JSON](https://crestenstclair.github.io/crest-chord-builder/composer/songwriting-cards.json)

- **Views → New song:** preview the title, banner, theme, key, scale, tempo and meter. **Create song** starts empty with the same key and scale on every lane and can be undone.
- **Song:** click the pencil beside the song name. Preview banners and themes, rename the song, or set the active lane’s key, scale and octave. Existing chords keep their pitches. **Apply** saves everything in one undoable edit; **Cancel** discards the preview. The title and appearance travel with your JSON file.
- **Sketch:** click a chord to hear just that slot. Click its pencil to edit, **×** to remove it, or **+** to add a chord. **Undo** restores a removed slot. **Views → Show chord pads** also puts the picker’s degree pads above the grid. **Copy to empty** duplicates the current lane. **Bind** maps number keys 1–8 to a lane. Set **Tempo** and **Meter** (4/4, 3/4, 6/8 or 5/4) for playback and MIDI export.
- **Chord picker:** in-scale chords come first, including in search results. Outside-scale chords are peach, with the notes outside the current scale underlined. Double-click a chord to commit it, or switch to **Chord builder** to edit the intervals or draw a grip. Switch back to **Chord picker** to compare without saving.
- **Perform:** click the performance name on a lane or **Perform** below the grid. Search across 8,665 patterns, or choose **Library**, **Built-in** or **Bands**. Click a result for a three-second preview. Click the lower piano roll, selected name or **Play full** to hear the entire performance and follow the highlighted chords and rests. **Apply** or double-click assigns it. **Back** cancels. The power button beside **Perform** bypasses the pattern.
- **Inversions:** beside **Oct** and **Semi**, **Inv +** moves the bass above the highest note and **Inv −** moves the top note below the bass. **Add to slot** or **Replace slot** saves the pitches and the original chord symbol with its new bass, e.g. **Am7/C**.
- **Guitar Chords:** choose or draw a fingering. Saving a grip on an existing chord changes the sheet without replacing the sketch's MIDI pitches. Use **Save sheet PDF…** and choose PDF in the print dialog.
- **Play Guitar:** step through the used sketches and Main Track with the arrow keys or click a chart to hear its grip.
- **Songwriting Cards:** starts with the [53 original cards](https://crestenstclair.github.io/crest-chord-builder/composer/original-lists.json). Choose **All cards** for the full library or **Lesson notes** for the excerpts. **Melody notes** has 264 studies. Play all parts together, solo a part or download the complete MIDI. **Pin to…** puts a card on your active sketch. Click its title to return to the card. Link to any card using its ID, e.g. [#cards/K070](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K070).
- **Glossary:** select this collection in Cards or Melody notes for 142 illustrated terms. Try [three against two](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K143), [metric modulation](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K146) or a [full 12-bar blues](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K234). Each example includes a listening cue and a practice prompt.

The sketchbook saves locally in the browser. **Save JSON** backs up all lanes, grips, performance settings and card pins. Open a saved book or Chord Builder project through **More… → Open JSON**. **Save MIDI…** exports the active lane; **Save sketch clips** exports all sounding lanes as separate tracks in one MIDI file.

### Local performances

Expand **Library → Performances** to see 233 patterns in 13 subfolders. Select a folder to see all patterns inside it, or click a name in the path above the results to jump back. **Bands** includes 7,278 [transcribed instrument tracks](../Motions.md#bands) and 16 Glass Harbor examples. Try **Foxing → The Medic → 02 Verse 1** and select the same bar range to compare bass, drums, guitar and vocals.

**Bands** maps the part’s rhythm and dynamics onto your chords and inversions at sketch tempo. The piano roll follows the written chords and rests. Drums keep their kit keys. On an empty lane, hear one complete cycle over the tonic chord without writing any slots.

Use **Open Bands…** for your own [MIDI folders](../Motions.md#bands) at any depth, **Import MIDI…** for one template (up to 128 KB), or **Open local bank…** for an indexed folder containing `index.json` and `motions/`. The two collections are remembered separately in this browser when IndexedDB is available. The selected MIDI travels with the song.

The web app compiles Composer's C++ harmony, color, fingering and performance engines to WebAssembly. Playback uses Web Audio. The native plug-in handles Ableton host sync, controller routing and sending clips directly to Live.

## Build

Use the repository's Node and Go setup plus Emscripten 4.0.23. With `em++` on PATH (or set `EMXX`), run from the repository root:

```sh
npm ci
npm run build:composer
npm start
```

Open `http://127.0.0.1:4173/crest-chord-builder/composer/`. After JS, CSS or library changes, `node scripts/build-composer.mjs --assets-only` refreshes the static files. Run `npm run test:browser -- composer.spec.js` with Chrome installed. GitHub Pages builds both the existing Chord Builder and Composer on pushes to `main`.

The [workbook builder](../../songwriting-cards/README.md) generates the public JSON and glossary MIDI with `--pages`. Use a temporary output directory, copy `songwriting-cards.json` into `songwriting-cards/`, and copy the generated `study-midi/gl-*.mid` files into `songwriting-cards/study-midi/`. The browser uses the shared card browser markup and interactions with a Composer theme.
