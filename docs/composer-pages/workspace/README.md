# Crest Composer 0.3 · native editor

These are captures of the built JUCE editor. The [terminal workspace in Figma](https://www.figma.com/design/E5NKIADXhokkjiM1rmT1tq/?node-id=3-2) is the design reference.

[All views](all-views.png) · [New song](new-song.png) · [Light mode](empty-song-daybreak.png) · [Color themes](color-themes.png) · [Banner gallery](banner-gallery.png)

| Write | Voice | Play |
| --- | --- | --- |
| [Sketch](example-sketch.png) | [Guitar Chords](example-guitar-chords.png) | [Play Guitar](example-play-guitar.png) |
| [Chord picker](example-picker.png) | [Grip browser](example-grips.png) | [Performances](motions.png) |
| [Chord builder · Scale](example-builder.png) | [Chord builder · Fretboard](example-builder-neck.png) | |

To reproduce the example screens, run `composer/build/workflow_tests_artefacts/Release/workflow_tests --gallery "$PWD/composer/build/figma-qa"` from the repo root. Add `--local-bank` to exercise the optional installed Scaler bank and capture its Performances page.
