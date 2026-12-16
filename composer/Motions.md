# Performance browser

Click **Perform** or the performance name on a sketch. **All** searches 8,665 patterns before you add any of your own. Choose a collection to narrow the results:

| Collection | Patterns | Try |
|---|---:|---|
| Library | 1,335 | Performances → Adagio → Accento |
| Built-in | 36 | Arpeggios → Prism |
| Bands | 7,294 | Foxing → The Medic → 02 Verse 1 → Bar 005 - 12.375 bars → Bass |

**Library → Performances** has 233 patterns across 13 subgroups. The other families are Phrases, Rhythms, Bass, Melody, Sequences, StrummedSequences and Passages. Search matches names, families, subgroups, bands, folders and linked mood or genre tags within the current selection.

Click a pattern to audition on the destination lane, then **Apply** or double-click to assign it. An empty lane uses a temporary reference chord. The song retains the chosen MIDI even on another device. Choose **Block chords** to reset the lane.

## Bands

Choose **Perform → Bands** to browse the built-in transcriptions. There are 7,278 instrument tracks across 2,237 parts from 176 recordings and two excerpts, plus 16 Glass Harbor examples. Select a song, numbered part and bar range, then switch instruments to find the matching bass, drums, guitar and other tracks. **Other** includes vocals. Guitar labels marked **(mixed)** identify the instrument inferred for a mixed stem.

Matching tracks share a start point and loop length, including rests. Applying them follows the sketch clock across chord changes. Pitched performances follow your chords, while drums keep their original kit keys. Drag a pattern from the plug-in to a DAW for the original MIDI pitches.

**Open Bands…** reads a folder of `.mid` or `.midi` files. Select the outer **Bands** folder, with one folder for each band inside it. For example:

```text
Bands/
  My Band/
    My Song/
      Verse/
        Opening/
          Guitar/Lead/Take 1.mid
          Guitar/Lead/Take 2.mid
          Bass.mid
          Drums/Backbeat.mid
          Other/Keys.mid
```

The first four levels are band, song, part and section. Instrument names are **Guitar**, **Bass**, **Drums** and **Other**. An instrument can be a file or a folder. Additional folders become further selectors. Unrecognized instruments appear under **Other**. Each drum file should be a dedicated kit part: key numbers are preserved and exported on MIDI channel 10. The other parts follow the sketch's voicing.

Use up to 10,000 files, 128 KB each and 32 MB total. Opening another Bands folder replaces the previous folder selection alongside the built-in songs. The [web app](browser/README.md#local-performances) stores the imported tracks locally in IndexedDB; the plug-in remembers the folder path. Reopen the folder to refresh the list after adding files.

Both builds use the checked-in `composer/browser/bands.gz` archive. To update the bundled transcriptions from a five-level export, run `python3 composer/tools/pack_bands.py /path/to/Bands` from the repository root and rebuild. The packer embeds the MIDI bytes unchanged and derives stable IDs from the track paths.

## Existing libraries and VST3 controls

The web app can also open an indexed folder containing `index.json` and `motions/`. The plug-in checks `~/Library/Application Support/Crest Composer/Local Bank/`. Patterns already present in the bundled library appear only once.

In the VST3, drag a MIDI pattern to a DAW track for its original notes. Click its heart to save a favourite in `motion-favourites.txt` independently of song state. **Moods** and **Genres** use the 754 patterns with linked tags. **No linked tag** covers the other 581. **Expressions** and **Articulations** remain available as alternate views.

`BankBrowser::showMotions(playable, meter)` prepares the browser. `onMotion` receives a MIDI record and `onPreset` a stable built-in ID; the boolean distinguishes preview from application. `onClose` dismisses the browser. GUI automation can use `bank.search`, `bank.categories`, `bank.families`, `bank.groups`, `bank.level.0` and up, `bank.items` and `bank.heart`.
