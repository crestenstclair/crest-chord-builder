# Songwriting Cards

[Open in Crest Composer](https://crestenstclair.github.io/crest-chord-builder/composer/#cards) · [Library JSON](https://crestenstclair.github.io/crest-chord-builder/composer/songwriting-cards.json) · [Build Composer](../composer/browser/README.md)

Build a self-contained browser and a JSON library from `Songwriting Cards.xlsx`. Run from the repository root with [uv](https://docs.astral.sh/uv/):

```sh
uv run songwriting-cards/build.py "$HOME/Downloads/Songwriting Cards.xlsx" \
  --midi-dir "$HOME/workspace/parts-zoo/composition-studio/public/zoo/study-midi"
```

Open **Songwriting Cards.html** next to the workbook. The HTML embeds the library, so it works offline without a server or the original files. Only opening a source link requires a connection. Rebuild after changing the workbook. Use `--output DIRECTORY` to write both files elsewhere. Omit `--midi-dir` to build with written exercises alone.

- **Cards:** search by ID, title, pitch or wording. Choose a deck and collection, then browse with ← / → or **Draw card** to step through the workbook's shuffled pile.
- **Melody notes:** select a MIDI study, choose a track and click a note to hear it. **Play** previews the selected track with its original timing. Open **Original exercise** for the worked example.
- **Lesson notes** and **Sources:** follow a related card to its prompt. The Melody deck filter applies to lesson excerpts too. On phones, use **Browse list** to see all matches.
- **Download JSON** saves the entire library, including the shuffled piles, notes, sources and studies. **Card JSON** saves the current card with its excerpts and study.

The JSON uses `cardId` to join `notes` and `studies` to `cards`, and `sourceId` to reference the source index. Song Lab credits are on the cards themselves. MIDI `beat` and `duration` are in quarter notes, with the first onset at beat 0 in JSON and beat 1 in the browser. The builder reads the workbook's Bank, Card notes, MIDI studies, Source index, Draw and Piles sheets. It only looks up MIDI filenames inside the supplied directory.

For the public site, add `--pages --output /path/to/temporary-folder` to the build command. This writes a standalone `index.html` and `songwriting-cards.json` without personal Notion or Wispr Flow links. Copy the JSON here and keep the matching study files in `study-midi/`. Do not overwrite the source `index.html` template.
