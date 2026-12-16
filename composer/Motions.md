# Performance browser

Click **Perform** or the performance name on a sketch. **All** searches 1,387 patterns before you add any of your own. Choose a collection to narrow the results:

| Collection | Patterns | Try |
|---|---:|---|
| Library | 1,335 | Performances → Adagio → Accento |
| Built-in | 36 | Arpeggios → Prism |
| Bands | 16 | Glass Harbor → Breakwater → Verse → Opening → Guitar |

**Library → Performances** has 233 patterns across 13 subgroups. The other families are Phrases, Rhythms, Bass, Melody, Sequences, StrummedSequences and Passages. Search matches names, families, subgroups, bands, folders and linked mood or genre tags within the current selection.

Click a pattern to audition on the destination lane, then **Apply** or double-click to assign it. An empty lane uses a temporary reference chord. The song retains the chosen MIDI even on another device. Choose **Block chords** to reset the lane.

## Bands

Choose **Bands** and select as many levels as you need. Each level shows only the choices available under its parent. Return to an **All…** option to hear everything under that part of the tree. The Glass Harbor examples cover two songs; compare Opening and Turnaround in the same verse.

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

Use up to 10,000 files, 128 KB each and 32 MB total. Opening another Bands folder replaces the previous folder selection. The [web app](browser/README.md#local-performances) stores the imported tracks locally in IndexedDB; the plug-in remembers the folder path. Reopen the folder to refresh the list after adding files.

## Existing libraries and VST3 controls

The web app can also open an indexed folder containing `index.json` and `motions/`. The plug-in checks `~/Library/Application Support/Crest Composer/Local Bank/`. Patterns already present in the bundled library appear only once.

In the VST3, drag a MIDI pattern to a DAW track for its original notes. Click its heart to save a favourite in `motion-favourites.txt` independently of song state. **Moods** and **Genres** use the 754 patterns with linked tags. **No linked tag** covers the other 581. **Expressions** and **Articulations** remain available as alternate views.

`BankBrowser::showMotions(playable, meter)` prepares the browser. `onMotion` receives a MIDI record and `onPreset` a stable built-in ID; the boolean distinguishes preview from application. `onClose` dismisses the browser. GUI automation can use `bank.search`, `bank.categories`, `bank.families`, `bank.groups`, `bank.level.0` and up, `bank.items` and `bank.heart`.
