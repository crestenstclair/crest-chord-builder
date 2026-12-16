# Songwriting Cards

[Open in Crest Composer](https://crestenstclair.github.io/crest-chord-builder/composer/#cards) · [Original lists JSON](https://crestenstclair.github.io/crest-chord-builder/composer/original-lists.json) · [Library JSON](https://crestenstclair.github.io/crest-chord-builder/composer/songwriting-cards.json) · [Build Composer](../composer/browser/README.md)

Build a self-contained browser and a JSON library from `Songwriting Cards.xlsx`. Run from the repository root with [uv](https://docs.astral.sh/uv/):

```sh
uv run songwriting-cards/build.py "$HOME/Downloads/Songwriting Cards.xlsx" \
  --midi-dir songwriting-cards/study-midi
```

Open **Songwriting Cards.html** next to the workbook. The HTML embeds the library, so it works offline without a server or the original files. Only opening a source link requires a connection. Rebuild after changing the workbook. Use `--output DIRECTORY` to write both files elsewhere. Omit `--midi-dir` to build with written exercises alone.

- **Cards** opens on **Original lists**: 41 Melody cards and 12 General comp cards in workbook order. Short titles identify each idea; the original lists JSON preserves the exact wording. Select **All cards** to include the other collections. Use ← / → to browse in order or **Draw card** for a shuffled draw.
- Compare [Add energy with a progression](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K351) and [Remove energy with a retrogression](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K352). The melody holds F across bars 2 and 3. Only the order of the two chords changes.
- **Glossary** in the collection menu has 142 terms. Each has a definition, a scored example, a listening cue and the original exercise under **Try it yourself**. Try [hearing a tritone substitution](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K180) with just the bass, then with both parts.
- **Melody notes:** browse all 264 studies or filter by collection. **Play** starts all parts of a study together. Select a single part to solo it, or click an individual note. **MIDI** downloads the complete arrangement, including in the offline browser.
- **Lesson notes** contains 29 excerpts. Search by title, original wording, piece or card ID. On a lesson card, expand **Original note** for the exact marked lines. For example, [K070](https://crestenstclair.github.io/crest-chord-builder/composer/#cards/K070) demonstrates two four-bar phrases followed by a five-bar phrase.
- **Download JSON** saves the entire library, including the shuffled piles, notes, sources and studies. **Card JSON** saves the current card with its excerpts and study.

JSON v2 uses `collection` to distinguish the original lists, lessons, and supplementary material. The importer also restores the first workbook's original titles from its source fields. `cardId` joins `notes` and `studies` to `cards`; `sourceId` references the source index. Song Lab credits are on the cards themselves. MIDI `beat` and `duration` are in quarter notes, with the first onset at beat 0 in JSON and beat 1 in the browser. The builder reads the workbook's Bank, Card notes, MIDI studies, Source index, Draw and Piles sheets. It only looks up MIDI filenames inside the supplied directory.

The [glossary scores](glossary/) are keyed to the workbook's `gl-` source IDs. Edit the notation and listening guides there. The builder generates MIDI and reads it back for the roll. The browser interprets tempo changes, General MIDI percussion, expression (CC11) and pitch bends (±2 semitones). The synthesized sounds illustrate the parts; the exact instrument sound depends on the MIDI player.

For the public site, add `--pages --output /path/to/temporary-folder` to the build command. This writes a standalone `index.html` and `songwriting-cards.json` without personal Notion or Wispr Flow links. Copy the JSON here and the generated `study-midi/gl-*.mid` files into `study-midi/` alongside the workbook studies. Do not overwrite the source `index.html` template.

In the workbook, the optional `Description` column in Bank follows Card. `Lesson context` and `Piece` follow ID in Card notes. Reserve those fields for source material; the importer ignores the old editorial `Reading notes` column. New lesson studies use `lesson-kNNN` IDs so the existing notebook source IDs stay intact.
