# Songwriting Cards

[Open in Crest Composer](https://crestenstclair.github.io/crest-chord-builder/composer/#cards) · [Original lists JSON](https://crestenstclair.github.io/crest-chord-builder/composer/original-lists.json) · [Library JSON](https://crestenstclair.github.io/crest-chord-builder/composer/songwriting-cards.json) · [Build Composer](../composer/browser/README.md)

Build a self-contained browser and a JSON library from `Songwriting Cards.xlsx`. Run from the repository root with [uv](https://docs.astral.sh/uv/):

```sh
uv run songwriting-cards/build.py "$HOME/Downloads/Songwriting Cards.xlsx" \
  --midi-dir "$HOME/workspace/parts-zoo/composition-studio/public/zoo/study-midi"
```

Open **Songwriting Cards.html** next to the workbook. The HTML embeds the library, so it works offline without a server or the original files. Only opening a source link requires a connection. Rebuild after changing the workbook. Use `--output DIRECTORY` to write both files elsewhere. Omit `--midi-dir` to build with written exercises alone.

- **Cards** opens on **Original lists**: 39 Melody cards and 12 General comp cards in their original order and wording. Select **All cards** to include the other collections. Use ← / → to browse in order or **Draw card** for a shuffled draw.
- **Melody notes:** search by pitch, select a study and click a note to hear it. **Play** previews the selected track. Open **Example exercise** for the separate worked example.
- **Lesson notes** contains 29 excerpts. Each line is a selection from a lesson, with the spelling retained. **Sources** lists related cards. On phones, use **Browse list** to see all matches.
- **Download JSON** saves the entire library, including the shuffled piles, notes, sources and studies. **Card JSON** saves the current card with its excerpts and study.

JSON v2 uses `collection` to distinguish the original lists, lessons, and supplementary material. The importer also restores the first workbook's original titles from its source fields. `cardId` joins `notes` and `studies` to `cards`; `sourceId` references the source index. Song Lab credits are on the cards themselves. MIDI `beat` and `duration` are in quarter notes, with the first onset at beat 0 in JSON and beat 1 in the browser. The builder reads the workbook's Bank, Card notes, MIDI studies, Source index, Draw and Piles sheets. It only looks up MIDI filenames inside the supplied directory.

For the public site, add `--pages --output /path/to/temporary-folder` to the build command. This writes a standalone `index.html` and `songwriting-cards.json` without personal Notion or Wispr Flow links. Copy the JSON here and keep the matching study files in `study-midi/`. Do not overwrite the source `index.html` template.
