# Crest Composer

A MIDI composition tool for writing chord progressions, trying guitar fingerings and playing from chord sheets. New instances open on an empty **Sketch**. Existing sets recall their own lanes. The [terminal workspace](https://www.figma.com/design/E5NKIADXhokkjiM1rmT1tq/?node-id=3-2) shares its theme palettes and banner artwork with [Composer for the web](browser/README.md).

[Sketch](../docs/composer-pages/workspace/example-sketch.png) · [Chord builder](../docs/composer-pages/workspace/example-builder.png) · [Guitar Chords](../docs/composer-pages/workspace/example-guitar-chords.png) · [Play Guitar](../docs/composer-pages/workspace/example-play-guitar.png) · [All screens](../docs/composer-pages/workspace/README.md)

## Use in Live

**New song:** choose a title, key, scale, tempo and meter (4/4, 3/4, 6/8 or 5/4). **Host BPM** follows Live’s tempo; entering a local tempo turns sync off. **Create song** starts empty with the same key and scale on every lane and can be undone.

**Edit song:** click the pencil beside the song name to open [Song](../docs/composer-pages/workspace/song.png). Preview banners and themes at the top, rename the song, or change the selected lane’s key, scale and octave. Existing chords keep their pitches. **Cancel** discards the preview; **Apply** saves the changes as one undoable edit. Live saves the title, scene and colors with the project.

**Start a sketch:** choose a key and click the first `+`. Switch between **Chord picker** and **Chord builder** to compare variations with your own voicing. The builder edits the root, quality, bass and individual intervals. **Fretboard** lets you draw the grip directly. Switching tabs keeps your draft. **Back to Sketch** discards it; adding or replacing a slot commits one undoable edit.

**Try an authored study:** under **More… → Load Parts Zoo study into this lane**, choose the opening or closing four bars of *Misty forest*. These use the exact bass and upper voices from `parts-zoo/research/composition-kb-2026-09-05/07-worked-study.md`. Loading replaces only the destination lane, is undoable, and keeps the session tempo. The source study uses 72 BPM in 4/4. No sibling checkout is needed at runtime.

### Make a guitar sheet for a sketch

Open **Guitar Chords** in the top navigation. Choose your sketch in **Destination** and click a numbered slot. **Auto** uses the first ranked playable grip rather than forcing the exact MIDI register or its doublings. Complete, compact low-position shapes come first, with fewer strings preferred within a difficulty band. Saved fingerings override Auto. Click **Choose from…** to compare eight diagrams at a time. Choosing a diagram sends audition MIDI; saving is separate.

Click **Clear** or remove individual notes, then click a fret to pin that exact string and fret. For any sounding slot, Composer immediately previews a voicing of the slot’s chord containing that note. Outlines show the suggested notes. Click another fret to narrow the matches; click a pinned note again to release it, or choose another fret on the same string to move it. **‹ / ›** beside the grip list cycle and audition the matches. **Save match** keeps the displayed shape; **Save drawn** keeps your own notes. If no playable shape fits, your drawing is still available. Extended chords can omit the perfect fifth, as in Builder.

To build freestyle, draw any notes, including open strings or notes outside the scale. On an empty slot or rest, the drawing itself supplies the harmony for suggestions. **Add chord** or **Replace rest** keeps the drawing; **Add match** takes the suggested voicing. **Frets 0–12** switches to the upper octave; with keyboard focus on the neck, use arrows and Space. **Revert** discards the draft; switching slots or pages also discards unsaved edits. Saving a voicing on an existing chord changes the guitar sheet only.

Click a chord slot to hear its grip and centre the fretboard on its harmonic root. **Hear grip** or **Hear match** replays the fingering in the diagram with a short downstroke, skipping muted strings and picking doubled notes on both strings. You can compare grips before saving one.

The hint above the neck names the parent key and its mode from that root: **C Major · showing D Dorian** for Dm, for example. The same C-major notes stay highlighted, but D is now **1**. Click a chord in **Current scale** to explore its root, then click your slot to return. A chromatic root is marked **outside key**. The PDF scale map covers the whole sketch and uses the sketch tonic.

Each chord box numbers its frets from the nut (**0** = open, **x** = muted). Read the sounding strings left to right, low to high. **Intervals** is the default; select **Note names** next to **Save sheet PDF…** to switch. The labels beneath each chord box use that chord’s harmonic root, including for slash chords. An unusually wide grip that cannot fit a legible grid shows the exact fret above each string label instead.

**Save sheet PDF…** makes a one-page, landscape sheet for the selected sketch using the current labels and fret window, all assigned or suggested boxes, and any rests. An empty sketch produces a scale-only sheet. Grips follow slots through reordering, copying, Undo and host recall. [Guitar page](../docs/composer-pages/guitar-chords.png) · [Guitar project exchange](../docs/composer-guitar-projects.md).

### Practise across sheets

Open **Play Guitar** in the top navigation to see one aligned row for each used sketch, followed by Main Track if it has slots. Scroll through the sheets while the full **0–24 fretboard** stays in view. Click a chord box to hear its saved or suggested guitar voicing and see the exact frets against that sketch’s scale. **Previous / Next** or the left and right arrows step through the slots, including rests, across sheet boundaries. Intervals are the default; **Note names** switches the whole view. [Play Guitar screenshot](../docs/composer-pages/play-guitar.png).

### Set a performance on a Sketch row

Click the performance name under a row name (initially **Block chords**) or **Perform** in the bottom strip. Browse by family or search by name. Click a result to audition it, then **Apply to Sketch 2**, for example, to assign it to that row. **Close** leaves the song untouched. Empty rows use a temporary chord for preview. Once assigned, the pattern plays the chords you add later.

Use the power button beside **Perform** to bypass the pattern while keeping the assignment. Choose **Block chords** in the browser to reset it.

Each row saves its own choice. Scaler Performance phrases advance through chord changes and rests. Row playback, MIDI export, and **Send Sketch Clips** use that row's performed notes.

During preview, **Position** tracks playback and the status bar shows the current chord name (or **Rest**). A highlight follows its slot independently of which slot you are editing.

### Preview through an Ableton instrument preset

**Current build:** use **Crest Composer MIDI v2** from the User Library. Place it **before your instrument** on a MIDI track. Chord clicks, playback and bound keys emit MIDI only. Only the downstream instrument makes sound. This device loads its own engine even when an older Composer VST3 is still loaded in the same Set.

**Verified in Live 12.4.16:** the corrected library device loaded before Operator on the same MIDI track. Open Composer opened the hosted editor; clicking its blue Am card produced audible sound and a nonzero peak measured after Operator. The temporary meter was removed after verification. The earlier package with incomplete project metadata is retired. Device state recall after saving and reopening a Live Set was not part of this test.

Search Live's Browser for **Crest Composer MIDI** (the Max for Live MIDI Effect). Place it **before** the instrument on a MIDI track:

**Crest Composer MIDI → Ableton instrument or Instrument Rack preset → audio effects**

Click **Open Composer** on the device. Click a chord or **Play sketch**: the next instrument in the chain receives the notes. Swap that instrument's preset to hear the same sketch with a different sound. **Keys thru** passes incoming clips and controller MIDI to the preset alongside Crest's generated notes. To trigger a saved lane instead, click its **Bind** button in Composer and select **Lane bind** on the device.

The effect hosts the installed `Crest Composer.vst3` with Max's `vst~`; its stored-only state parameter belongs to the individual device. Keep the VST3 installed, but you don't need to place it separately on the track. Preview does not require the CrestTimeline Control Surface. `python3 composer/tools/build_midi_effect.py` **stages only** under `composer/build/MIDI Effect/`. After Live verification, `--install` explicitly promotes it to **User Library → Presets → MIDI Effects → Max MIDI Effect**; for a custom library pass `--user-library /path/to/library`.

**Send labeled Session clips (0.2.2):** The installer updates the **CrestTimeline** Control Surface in the standard macOS Live User Library. Save your Set and restart Live. In **Settings → Link, Tempo & MIDI**, select **CrestTimeline** in an unused Control Surface row if it isn't already enabled; leave Input and Output at **None**. For a custom User Library, copy `composer/live/CrestTimeline/` into its `Remote Scripts/` folder before restarting.

In **Session View**, single-click the first empty clip slot on your instrument’s MIDI track. In Crest's **C** strip, click **Send Sketch Clips**. Each used sketch becomes one editable clip, in lane order, starting at that slot: for example, `Sketch 1 | Am9 - F - C - G | Accento`. Empty lanes are skipped; explicit rests keep their duration. The batch excludes Main Track. Crest adds scenes at the bottom if needed, but if any destination slot is occupied it places nothing. Clips are not launched. Check the status line for the track and scene numbers; **Cmd-Z** undoes a successful send. Use **Keys thru** on the MIDI effect so the exported notes play your instrument directly.

**Live 12.4.16 slot check:** the 0.2.2 renderer and sender delivered two three-bar Am–Dm–C sketches to the installed receiver. Live reported Accento (36 notes) in scene 2 and Adagietto (21 notes) in scene 3 on the same MIDI track as Operator. Their names, durations and performed MIDI were read back from the Session clips; the existing block-chord clip in scene 1 was preserved.

**Updating from 0.1.0:** Live 12.4.16 rejected that build because it declared an instrument with no MIDI input bus. Version 0.1.1 exposes a default-active main MIDI input and output. Ableton’s scanner recognized the rebuilt bundle and Steinberg’s validator passed all 47 tests. In Live, rescan under **Settings → Plug-Ins**, remove the failed device and load a fresh instance. If Live still has the old module loaded, save your set and restart Live.

1. Enable VST3 system folders in **Settings → Plug-Ins**, rescan and put **Crest → Crest Composer** on a MIDI track. Use the plug-in’s **Play sketch** for a one-shot preview. Starting Live’s transport does not start the sketch.
2. **Sketch** shows seven independent rows of eight slots. Click a row name to target it. Use the pencil beside the song name to change that row’s key and mode. **Views → Show chord pads** lets you audition degrees and drag chords straight onto the grid. Each row has its own play and octave buttons. **Copy to empty** duplicates the row in the first free sketch. Its `...` menu can copy to another sketch or to the optional eight-slot Main Track.
3. Click a `+` or existing chord to open **Chord picker**. Search for a chord or select a voicing to hear alternatives. Double-click a chord or use **Add to slot / Replace slot** to commit. **Back** leaves the lane untouched. Inserting past an empty slot creates measured rests.
4. The **Destination** strip is available on Sketch and Guitar Chords. Choose Main Track or a sketch, select slot length, reorder, add a rest or export directly. **Bind** lets a MIDI controller play that lane's chords using eight white keys, MIDI 36–48, independently of which lane you edit. Bound chords emit on channel 2; ordinary playback emits on channel 1. The keyboard shows chord and playback notes; **Guitar** switches it to a standard-tuning fretboard. **More…** opens guitar project exchange and custom MIDI import.
5. **Perform** opens the [performance browser](Motions.md). **Built-in** includes 36 patterns. With a local bank installed, a row using Block chords opens at **Expressions → Performances → All subgroups**. This Mac’s index includes **233 Performances across 13 groups**.
6. Drag **Drag MIDI to DAW** onto a Live MIDI track or click **Save MIDI…**. The Main Track is optional; every sketch renders directly.

**Try it:** A / Natural minor → click slot 1 and double-click Am9 → **Perform** → **Built-in** → **Arpeggios** → **Prism** → **Apply to Sketch 1** → click the row's **▶**.

## Banks and guitar parts

- Crest includes 12 roots, eight modes/collections and 36 original playing styles. [Harmony rules](HARMONY.md) and [performance policies](PERFORMANCES.md).
- The optional local index combines this Mac’s Scaler 3.4.0 and Scaler 2.8.1. It holds **1,335 unique motions**, including **233 Performances**, **113 voiced progressions** across 16 patterns, and **14 color sets**. The default location is `~/Library/Application Support/Crest Composer/Local Bank/`. These assets are generated from the local installation and not distributed with the plug-in. Reindex with `python3 composer/tools/index_scaler.py`. Unknown builds fail verification rather than guessing offsets.
- **More… → Import guitar project (all rows)…** loads all Builder parts in order, starting at Sketch 1 for multi-part files. A single part still goes to the selected row. **Undo edit** undoes the whole import. **Save guitar parts…** exports each used lane containing chords, omitting rests, timing and motion. [Guitar exchange details](../docs/composer-guitar-projects.md).

## Build, test, install

**Live MIDI effect:** build its private host-compatible VST3, then package the `.amxd` against that installed path:

```sh
cmake -S composer -B composer/build/midi-engine -DCMAKE_BUILD_TYPE=Release -DCREST_COMPOSER_MIDI_ENGINE=ON
cmake --build composer/build/midi-engine --target CrestComposer_VST3 --parallel 4
python3 composer/tools/install_composer.py --midi-engine
python3 composer/tools/build_midi_effect.py --v2 --install
```

**Side-by-side install for an open Live Set:** build the v2 identity in its own directory, then install it in the user VST3 folder:

```sh
cmake -S composer -B composer/build/v2 -DCMAKE_BUILD_TYPE=Release -DCREST_COMPOSER_V2=ON
cmake --build composer/build/v2 --target CrestComposer_VST3 --parallel 4
python3 composer/tools/install_composer.py --v2
```

In **Live → Settings → Plug-Ins**, click **Rescan**, then search the browser for **Crest Composer v2**. Existing instances keep using **Crest Composer**.

From the repository root, with macOS Command Line Tools and CMake 3.22+:

```sh
cmake -S composer -B composer/build -DCMAKE_BUILD_TYPE=Release
cmake --build composer/build --parallel 4
ctest --test-dir composer/build --output-on-failure
python3 composer/tools/index_scaler.py          # optional local factory library
python3 composer/tools/index_motion_tags.py     # actual genre and mood tags
python3 composer/tools/install_composer.py
```

Set `-DCREST_JUCE_SOURCE=/path/to/JUCE` at configure time to use a local JUCE 8.0.12 checkout instead of fetching the pinned revision. The default build targets the current Mac architecture, macOS 13+, and is ad-hoc signed. It installs at `~/Library/Audio/Plug-Ins/VST3/Crest Composer.vst3`. Existing project builds and installs use different paths. See [upstream licensing](../plugin/THIRD_PARTY.md) for JUCE/VST3 terms.

For an additional check against the actual locally generated library:

```sh
composer/build/workflow_tests_artefacts/Release/workflow_tests --local-bank
CREST_VERIFY_SCALER_BANK="$HOME/Library/Application Support/Crest Composer/Local Bank" python3 -B -m unittest discover -s composer/tests -p 'test_index_scaler.py'
```

## Engineering notes

The plug-in editor and library are native JUCE controls. Music rules, performance transforms and SMF serialization are ordinary C++. File lookup, template parsing and render planning run off the audio callback. Audition swaps a prepared event sequence at a block boundary and emits note-offs when interrupted. Export is type-0 SMF, 480 PPQ, meter and tempo at tick zero, End of Track at the sketch boundary. Drag uses an OS file handoff; a host that does not accept the drag can import the saved `.mid`.

The [original feature study](../docs/scaler-workflow.md) documents earlier interface versions and the pitch-mapping investigation. Old seven-lane saves read into the current sketchbook with an empty Main Track and no controller binding.

**Verified on this Mac:** the 0.3.0 VST3 passed signature verification and pluginval strictness 5, including opening the editor during playback and restoring host state. All six CTest suites passed. The workflow test imported all 1,335 local files, applied Accento through the editor, restored it from saved state, and compared audition MIDI with SMF note times, pitches and velocities for a test sketch. It also exercised the built-in browser without a local bank and checked that auditioning another row leaves the song untouched. The physical drag into Live and a side-by-side render with Scaler were not exercised.
