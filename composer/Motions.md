# Performance browser

Click **Perform** or the performance name on a sketch. **All** searches 8,665 patterns before you add any of your own. Choose a collection to narrow the results:

| Collection | Patterns | Try |
|---|---:|---|
| Library | 1,335 | Performances → Adagio → Accento |
| Built-in | 36 | Arpeggios → Prism |
| Bands | 7,294 | Foxing → The Medic → 02 Verse 1 → Bar 005 - 12.375 bars → Bass |

Click **Library → Performances** to see all 233 patterns and expand its 13 subfolders. Click **Adagio** to narrow the list to its 21 patterns. Click the arrow beside any open folder to collapse it. **All folders** returns to the full collection. Search matches pattern names, folders and linked mood or genre tags within the selected branch.

Click a result to hear up to three seconds from its first note. Click the large piano roll below the results, the selected name, or **Play full** to start at the beginning, including any leading silence. Click another result to switch immediately, or **Stop** to end playback.

The strip above the notes shows each chord and rest in order and highlights the current one. **Library** and **Built-in** use a temporary reference chord for empty lanes. Choose **Apply** or double-click a result to assign it. The song retains the chosen MIDI even on another device. Choose **Block chords** to reset the lane.

## Bands

Choose **Perform → Bands** to browse the built-in transcriptions. There are 7,278 instrument tracks across 2,237 parts from 176 recordings and two excerpts, plus 16 Glass Harbor examples. Select a song, numbered part and bar range, then switch instruments to find the matching bass, drums, guitar and other tracks. **Other** includes vocals. Guitar labels marked **(mixed)** identify the instrument inferred for a mixed stem.

Both preview lengths play the original notes at the recording's tempo. Try **American Football → Never Meant → 02 Opening theme → Guitar** for the opening riff. **01 Intro** contains the pre-roll and count-in.

**Estimated chords** are inferred from the MIDI when possible. Synchronized instruments in the bundled library share the guitar part's chord labels. Only the selected instrument plays. Estimates are for listening and never change the song or export.

**Apply** keeps the original pitches at the sketch tempo. Apply matching instruments to empty lanes to play or export the whole part with a shared start and loop length. On a lane with chords, the slots set the length and rests mute the part. Chord changes do not retune or restart the notes. Drag a result from the plug-in to a DAW for the original MIDI file.

**Open Bands…** reads `.mid` and `.midi` files in the selected folder and all its subfolders. Choose any layout. For example:

```text
Bands/
  Sketch.mid
  Ideas/
    Piano/Intro.mid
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

Folders keep their names and can nest to any depth. A parent lists its own files alongside all tracks in its subfolders. Use a **Drums** folder or a **Drums.mid** file for dedicated kit parts: key numbers are preserved and exported on MIDI channel 10. To map a single file onto your chords instead, use **Import MIDI…**.

Use up to 10,000 files, 128 KB each and 32 MB total. Opening another Bands folder replaces the previous folder selection alongside the built-in songs. The [web app](browser/README.md#local-performances) stores the imported tracks locally in IndexedDB; the plug-in remembers the folder path. Reopen the folder to refresh the list after adding files.

Both builds use the checked-in `composer/browser/bands.gz` archive. To update the bundled transcriptions, run `python3 composer/tools/pack_bands.py /path/to/Bands` from the repository root and rebuild. The packer embeds the MIDI bytes unchanged and derives stable IDs from the track paths.

## Existing libraries and VST3 controls

The web app can also open an indexed folder containing `index.json` and `motions/`. The plug-in checks `~/Library/Application Support/Crest Composer/Local Bank/`. Patterns already present in the bundled library appear only once. In the index, `family` names the top-level folder and `group` can contain a path such as `Slow/Room/Alternate`.

In the VST3, drag a MIDI pattern to a DAW track for its original notes. Click its heart to save a favourite in `motion-favourites.txt` independently of song state. **Moods** and **Genres** use the 754 patterns with linked tags. **No linked tag** covers the other 581. **Expressions** and **Articulations** remain available as alternate views.

`BankBrowser::showMotions(playable, meter)` prepares the browser. `onPreview` starts a sample or full playback, `onStop` stops it and `onClose` dismisses the browser. For assignments, `onMotion` receives a MIDI record and `onPreset` a stable built-in ID. GUI automation can use `bank.search`, `bank.categories`, `bank.folders`, `bank.items`, `bank.heart`, `bank.roll`, `bank.selection` and `bank.stop`.
