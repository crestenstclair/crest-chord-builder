# Crest Chord Builder

**[Crest Composer](composer/README.md)** — a separate VST3 instrument with three pages: build progressions in **Sketch**, choose fingerings in **[Guitar Chords](composer/README.md#make-a-guitar-sheet-for-a-sketch)**, and practise them in **Play Guitar**. It supports MIDI drag-out, printable sheets and project exchange with this guitar workspace.

A browser-only guitar workspace: configure your instrument, build harmony for each part, edit individual chord fingerings, and play from a large scale map and printable chord sheet.

The website has no backend, accounts, analytics, or external font/CDN requests. GitHub Pages serves the static files. A bundled Marked parser renders Markdown without CDN requests. A Go WebAssembly worker runs the ergonomic chord engine locally; your project stays in browser storage until you download it as JSON.

**Ableton / VST3:** [Crest Chord Reference](plugin/README.md) is an offline macOS plug-in that displays your guitar parts and embeds pasted project JSON in each plug-in instance's saved host state.

**[Open Crest Composer in your browser](https://crestenstclair.github.io/crest-chord-builder/composer/)** — write sketches, audition performances, and play from guitar sheets. The [Songwriting Cards tab](https://crestenstclair.github.io/crest-chord-builder/composer/#cards) includes playable melody studies, lesson notes and JSON downloads. [Web build instructions](composer/browser/README.md) · [Workbook import](songwriting-cards/README.md)

## License and source

Crest Composer, Crest Chord Reference and Crest Chord Builder are free software under the [GNU Affero General Public License, version 3 only](LICENSE), without warranty. See [NOTICE](NOTICE) for scope and copyright. Both plug-ins use JUCE under AGPLv3.

This repository contains the Crest source, including the embedded web app, build scripts and installation instructions. See [third-party sources and the historical Chord Reference 1.0.0 build](plugin/THIRD_PARTY.md). When sharing a binary online, provide the license, notices and free access to the matching complete corresponding source alongside the download, including any changes and build instructions.

## Run locally

Install Go 1.26 and Node.js 20 or newer, then run:

```sh
npm ci
npm run build
npm start
```

Open <http://127.0.0.1:4173/crest-chord-builder/>. The preview server also serves the site at `/`. Rebuild and reload after source changes. `npm ci` installs the bundled Markdown parser and browser-test tools. Builds copy the parser into the static site; production requires no Node server.

## Publish on GitHub Pages

1. Push this repository to `crestenstclair/crest-chord-builder`, using the `main` branch.
2. Open **Settings → Pages → Build and deployment** and choose **GitHub Actions** as the source.
3. Run **Actions → Deploy GitHub Pages → Run workflow**, or push another commit to `main`.

The included workflow runs the unit tests, builds WebAssembly, and deploys `dist/` using GitHub's Pages artifact. The expected URL is <https://crestenstclair.github.io/crest-chord-builder/> once the workflow succeeds. The site is published from `main`; each push triggers this workflow.

The build versions the engine worker, Go runtime, and WebAssembly files together so cached engine files cannot ignore newer search options. All asset URLs are relative. The same `dist/` works at a repository subpath, a custom domain, or another static host that serves `.wasm` files. Serve it over HTTP(S), rather than opening `index.html` with `file://`. HTTPS is supplied by GitHub Pages. No paid hosting service or server process is required in production.

## Use the workspace

- **Guitars:** choose a tuning preset from the groups for 6, 7, and 8 strings, then customize pitch and octave in the editor below. The preset sets the string count and pitches together. New guitars use names such as “Guitar 1”; optional names and guitar selection are under **Saved guitars & name**. Treble string 1 appears at the top; physical storage order remains bass to treble, including re-entrant tunings. The interval column includes octave distance and direction; the smaller interval under each pitch is relative to the selected part’s root. Middle C is C4 (MIDI 60). [Tuning presets and sources](docs/tunings.md) document all 20 presets. Legacy imports with fewer strings remain supported.
- **Parts:** name each part, select its guitar, root, and scale, then select a triad to open the workshop. The catalog includes 23 scales: modes, harmonic and melodic minor, pentatonic, blues, symmetric, and other collections. **Custom scale** lets you name an interval collection. Triads stay inside the selected scale; changing a scale does not rewrite saved chords. Start new chords from the interval palette; scales without standard triads offer their individual intervals as starting notes. Each named part contains its own ordered progression, visible in the sidebar and selectable in Play & Print.
- **Chord order:** in Parts, drag a chord card or its numbered grip handle to a new position. The highlighted edge shows the insertion point, including across wrapped rows. Dropping saves the order immediately and updates the sidebar and generated chord sheet; Undo restores the previous order. Escape or dropping outside the progression cancels. Focus a numbered handle and use arrow keys, Home, or End for keyboard ordering; the earlier/later buttons remain available. Reordering does not change notes, fingerings, or other parts. Handwritten Markdown/HTML instructions are not rewritten.
- **Chord workshop:** choose root and quality with the visible buttons, then edit the interval grid. Columns run from 1 through 7 and cover all twelve pitches. Simple intervals lead: 2 (9th), 4 (11th), and 6 (13th), with extension names shown smaller. Raised and lowered variants stay in their degree columns. Each interval shows **In key** or **Out of key** against the part’s scale, including when selected. In-key choices have solid green borders; out-of-key choices have dashed amber borders and remain selectable. The hints update when the chord root changes. Selecting another variant replaces that degree; clicking an active interval removes it. Selecting 2, 4, or 6 adds only that interval; it does not replace the third or imply a seventh. Formula and fretboard labels use simple intervals; chord names retain conventional extensions. Each change regenerates and auditions the resulting grip. **Inversion** filters suggested grips by their lowest tone; **Current** reports the actual inversion of the displayed fingering. Fret edits, muting, and octave changes clear the filter and detect inversion from the lowest sounding pitch, including in re-entrant tunings. Select a hand position to constrain fretted notes; open strings remain available. The side panel shows the chord box, alternative grips, and per-string octave controls. [Workshop design and references](docs/workshop-design.md) explain the interaction choices.
- **Name from fretboard:** the option beside **Triads in scale** opens an empty fretboard. Place at least two distinct pitches to compare names across the roots you actually play. Suggestions never omit the root (`no1`). Complete common chords appear first, followed by altered chords and omitted-fifth interpretations. Each option marks **In key** / **Out of key** against the part’s scale and lists any implied, unplayed fifth; key checks include that implied note. Choosing a name changes the harmonic root and formula without moving a fret. Further note edits refresh the list and require a new choice before saving. The naming list works without the voicing engine, supports custom tunings and scales, and saves through the existing project JSON format.
- **Fretboard / Scale:** two views of the same chord. The **Fretboard** view lets you click any fret, including notes outside the current chord or scale, to add a note. Clicking it again removes it; another fret on that string replaces it. Other strings stay unchanged, including when editing a saved or suggested grip. The **Scale** view shows the interval grid. Switching views does not change notes, playback, filters, or the current grip. Names, intervals, and detected inversion follow direct fingering edits, using the selected harmonic root and the part scale’s note spellings. The root stays explicit so omitted roots and inversions remain intentional. An empty draft is allowed but cannot be saved.
- **Nearby voicings:** fret edits immediately update and audition the current grip, then search for alternatives containing the clicked positions. Suggestions are grouped by inversion, with six chord boxes per page. Click a card to use its grip; click it again to restore the grip from before that choice. A required-note chip removes its note. The selector’s × closes suggestions while keeping the grip. Search failure or an empty result never erases notes; **Retry search** preserves the current fingering. **Save chord** / **Add to part** saves the current grip even while background suggestions are loading. Interval edits use the engine to place the requested chord; compatible notes remain visible while it searches. Inversion and hand-position filters apply to suggestions.
- **Fingering controls:** per-string mute and octave controls use the same editing behavior as fret clicks. Octave buttons shift 12 frets on the same string, within frets 0–24. Clear removes all sounding notes. Cancel or Escape discards unsaved edits.
- **Themes and labels:** high-contrast light and dark themes work throughout the workspace and workshop. Intervals are the default; Play & Print also offers note names. Theme and label choices persist separately from project JSON.
- **Play & print:** shows the selected part's scale and six chord boxes at a time. Choose note names or intervals, select a fret window, increase size, and enter fullscreen/focus view. The default focus layout fits an eight-string scale and six chords at 1920×1080. Larger size settings intentionally use more space. Longer parts have chord-page arrows. **Print sheet** prints the scale and every chord in the selected part, including chords outside the current screen page. Browser “Save as PDF” also works; landscape and background graphics are recommended.
- **Custom sheets:** **Play & Print → Edit sheet** supports Markdown, full HTML/CSS/JavaScript in an isolated document, local file attachments, tabs, scale maps, chord sheets, and native custom elements. Each part can use its own layout. [Component syntax, tab JSON, and LLM instructions](docs/custom-sheets.md) cover the portable format.
- **Capo & fingering filters:** use **Capo**, **Hand position**, and **Allow open strings** in Guitars, Parts, or Play & Print. Choose a full capo at fret 1–12, then choose a four-fret hand position. **All displayed fret numbers and ranges are absolute, counted from the nut**: with capo 2, position 5–8 still means physical frets 5–8. Open-at-capo notes show fret 2, not 0. Diagrams, fretboard clicks, required-note chips, suggested grips and printed sheets use the same numbering. Moving the capo preserves the physical hand position when it remains playable. Chord names and the song stay at concert pitch; the app finds new shapes rather than transposing the song. Uncheck **Allow open strings** for strictly fretted shapes in the selected region. The filters also constrain previous/next arrows and custom-sheet chord components. **Frets** only moves the scale-map window. No-match chords show an explanation instead of an out-of-range grip, without deleting saved snapshots. Settings belong to each saved guitar and apply to all its parts. The workshop inherits them; edits apply when saving a chord, and Cancel discards them. Manual notes remain intact while searching; relax the filters before saving a grip outside them. Returning to an earlier capo restores its saved grips. Attached tablature retains its original tuning, absolute frets and playback; it is not automatically retabbed.
- **Standard tablature:** full 6/7/8-string staves with fret numbers, rests, rhythmic stems, beams, dots and ties, engraved with bundled VexFlow. Legacy partial-string sheets automatically show the full instrument. Custom-sheet chord boxes have previous/next voicing arrows; choices save immediately and support Undo.
- **Tab playback:** each tab can play its MIDI notes through a browser synth, with Play/Pause, Stop, playback tempo, seeking, a moving cursor, and sounding-note highlights. Pitches, rests, and durations follow the tab data; tempo adjustments do not alter the saved song. Playback controls are omitted from printed sheets.
- **Save JSON / Open JSON:** move projects between browsers and keep backups. Opening a project validates the complete document before replacing the current session. Undo restores the previous session. Browser storage is per origin; local preview and GitHub Pages have separate saved sessions. Private browsing or clearing site data can remove browser saves, so download JSON for durable storage.

Retuning does not delete saved fingerings. Each chord stores a grip for each exact tuning it has used. Returning to that tuning restores the grip. Drawing notes updates harmonic intervals; voicing selection and automatic generation keep the selected harmony when tones are omitted. An older tuning snapshot with pitches outside the current chord is displayed using its actual harmony. Slash-bass labels follow the lowest sounding pitch. If two tabs edit the same browser session, the receiving tab pauses autosave rather than overwriting the other version; download its JSON before reloading.

## JSON format

See [`examples/first-idea.json`](examples/first-idea.json) for a complete portable project. The format is versioned, with no YAML parser required:

```json
{
  "format": "crest-chord-builder",
  "version": 3,
  "title": "First idea",
  "guitars": [
    { "id": "guitar1", "name": "Guitar 1", "strings": [40, 45, 50, 55, 59, 64] }
  ],
  "parts": [
    {
      "id": "verse",
      "name": "Verse",
      "guitarId": "guitar1",
      "root": 9,
      "scale": "minor",
      "chords": [
        {
          "id": "am7",
          "root": 9,
          "intervals": [0, 3, 7, 10],
          "formula": ["1", "♭3", "5", "♭7"],
          "bass": -1,
          "label": "",
          "fingerings": { "40,45,50,55,59,64": [-1, 0, 2, 0, 1, 0] }
        }
      ]
    }
  ]
}
```

`strings` contains the base tuning's absolute MIDI pitches (0–103). Optional guitar fields are `capo` (integer 0–12, default 0), `position` (`"any"` or a stored integer offset starting a four-fret region, default `"any"`), and `allowOpen` (boolean, default true). Sounding open pitches (`strings + capo`) must remain at or below MIDI 103; hand positions must fit before physical fret 24. These optional fields extend version 3; older builds will discard them, so use an updated build for capo projects.

The UI always uses **absolute frets from the nut**. For backward compatibility, version 3 snapshots and engine requests retain offsets from the sounding open strings: `-1` is muted, `0` is open at the capo, and positive values count above it. The stored `position` uses the same offset convention (0 covers the capo plus its next four frets). Conversion happens at the UI boundary, preserving existing capo saves without changing their pitches. Fingering keys are comma-separated sounding open MIDI pitches; arrays match the key's string count. An empty `fingerings` object requests automatic generation when that part is opened.

Root and bass are pitch classes (C=0, A=9); bass `-1` allows any inversion. The workshop saves the actual bass of the selected grip. Its inversion filter is temporary and opens at **Any**; it is not part of JSON. Chord intervals are unique semitone offsets from the root within an octave (0–11). Root interval `0` may be omitted for rootless chords; the harmonic root remains the reference. The optional `formula` stores explicit interval spellings, such as `♯11` versus `♭5`. Its labels must match `intervals` exactly, without duplicate pitches. Files without it infer spelling from their harmony; existing v2 readers can ignore it without changing the pitches.

Preset scale IDs and interval collections are defined in [`web/music.js`](web/music.js). A custom scale uses `"scale": "custom"` and `"customScale": {"name": "My scale", "intervals": [0, 2, 3, 7, 10]}` on the part. Scale intervals must include `0` and have no duplicates. IDs contain letters, numbers, underscores, or hyphens. Limits are 16 guitars, 100 parts, 64 chords per part, 32 saved tunings per chord, and 2 MiB per formatted JSON project. Imports reject unknown versions, missing guitar references, invalid pitches, duplicate IDs, or malformed fret arrays. Extra fields are discarded. The schema differs from the original `chordgen` song-sheet format; that older format is not directly imported.

Version 2 added custom scales and rootless harmony. Version 3 adds optional per-part `sheet` documents and attachments. Imports accept versions 1, 2 and 3 and export version 3. Startup reads `crest-chord-builder.project.v3`; when absent, it migrates v2, then v1 if v2 is absent. Original slots remain untouched for rollback. An invalid newest save never silently falls back or overwrites its older versions. Older sites cannot read v3 exports and continue to use their preserved old storage. Download JSON to retain new sheet work; it is not copied backward. Changes to any of the three slots pause autosave in other open tabs.

## Engine and design

- `engine/` is the reusable Go voicing library, extracted from the existing `ableton-mcp/chordgen` engine. `engine.Generate` is the validated public entry point.
- `cmd/wasm/` exposes that library to a dedicated browser worker. Search is bounded to a four-fret hand span within the chosen region of frets 0–24, with twelve ranked alternatives. Extended chords with five or more tones may omit their perfect fifth. Search results are suggestions; some tunings or chords need manual fingering. Re-entrant bass is determined by the lowest sounding MIDI pitch, not string position.
- `web/music.js` owns scale spelling, harmonization, note matching, and chord naming. Ambiguous note sets prefer the selected root. Unrecognized chords display their explicit interval set instead of an invented name. Playback is a simple Web Audio audition, not a sampled guitar.
- `web/chord-formula.js` owns interval spellings, degree variants, and their validation. Manual fretboard edits retain the spellings of unchanged tones.
- `web/project.js` validates JSON and owns tuning-specific fingering snapshots. `web/voicings.js` manages worker requests and caching. UI modules render the workspace, diagrams, and editor.
- `scripts/build.mjs` copies static assets and compiles WebAssembly. `scripts/serve.mjs` is a development preview only.

The ergonomic rules and their original sources are preserved in [`engine/RESEARCH-voicing-sources.md`](engine/RESEARCH-voicing-sources.md). Core source was extracted from `ableton-mcp/chordgen` at commit `d678b1d`; the browser adapter, validation, and re-entrant bass correction are new. The generated WebAssembly binary is about 3.3 MB before HTTP compression.

## Verify

```sh
npm test
npm run build
npm ci
npm run test:browser
```

Browser tests use an installed Google Chrome in an isolated headless profile. They exercise the actual WebAssembly worker, 6/7/8-string tuning controls, interval previews and extensions, inversion, hand positions, themes, custom scales, named parts, octave edits, voicing selection and persistence, JSON migration and round trips, concurrent-tab protection, mobile navigation, 1080p focus layout, and print output. Screenshots and a print PDF are written to ignored `test-results/` folders. Unit tests cover music rules, malformed input, tuning snapshots, and the original ergonomic engine.
