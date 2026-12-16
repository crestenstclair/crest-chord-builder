# Motions browser

Click **Perform** below the grid or the performance name on a lane. The [built-in browser](../docs/composer-pages/workspace/built-in-performances.png) has 36 original patterns. Its miniature note rolls show each pattern played on the target lane. An empty lane supplies a temporary reference chord for preview. Click a pattern to audition, then **Apply to Sketch 1** (or the named destination row) to assign it. Double-clicking also assigns. Reopen the browser to see the current assignment.

## Optional local bank

Run `python3 composer/tools/index_scaler.py` from the repository root with a supported local installation. The VST3 reads `~/Library/Application Support/Crest Composer/Local Bank/`. With this bank, a lane using Block chords opens at [Expressions → Performances → All subgroups](../docs/composer-pages/workspace/motions.png), showing all 233 Performances in the installed Scaler 3.4.0 bank. Select one of the 13 subgroups to narrow the list. Search matches names, groups, families and linked tags *within the current selection*. Choose **All → All families → All subgroups** to search the entire local motion library.

In the VST3, drag a local motion’s name or note roll to a MIDI track for the **original source MIDI**. The heart toggles a local favourite without applying or auditioning the motion. **Block chords** clears the assignment.

In the [web app](browser/README.md#local-performances), choose **Open local bank…** and select the indexed folder. Search by name, group or family. The web previews show the notes rendered on the target lane. To reset a lane, apply **Built-in → Block chords**.

## Evidence and coverage

- [Image 7 observations](../docs/scaler-workflow.md) and the installed **Scaler 3 User Guide**, PDF pp. 75–76: categories, expression and articulation families, heart, search, graph and title interactions. Crest uses single-click audition and explicit apply so the user can compare gestures without overwriting a sketch.
- [Versioned installation evidence](../docs/scaler-installation.md): 1,335 UUID MIDI files across the two installed builds. Each motion thumbnail decodes the corresponding SMF's note-on → matching channel/pitch note-off gates, with X measured against the source's full cycle. No random or name-derived graphics. Only Passages has stored MIDI among the six documented articulations. The other five branches explain why no source clip is available; Crest doesn't silently substitute an expression MIDI for native generated output.
- **Optional real tag index:** after `python3 composer/tools/index_scaler.py`, run `python3 composer/tools/index_motion_tags.py`, then reopen the editor. Both accept `--output /path/to/local/bank`. The second script verifies the Scaler 3.4.0 executable and table before generating `motion-tags.json` alongside the existing index. No factory tag data is checked in. The plugin reads this sidecar on opening the browser for the first time. Without it all source motions remain available.
- Shipped `tagging_json`: 1,969 rows, whole-file byte range `[41848288,42675871)`, SHA-256 `aa50cb889073f40a36b5c414b742ed77310834e555a651c197a0d4240da90316`. The table contains no UUID. Join the eight identified motion `Type` strings to ZIP families, then require a single matching display `Name` on **both** sides after case-folding, trimming/collapsing whitespace and `colour` → `color`. Split comma-separated `Feel/Mood` and `Genre` values. No fuzzy matching, variant inheritance, or S2-only attributions. This produces **754 linked motions**, **42 moods**, **17 genres**; **581** union motions remain available in **No linked tag**. These are conservative joins of actual tags, not a recovered Scaler runtime query algorithm.
- Favourites are persisted by MIDI UUID in `motion-favourites.txt` in the Crest bank directory. They are independent of Scaler's favourites.

## Integration and verification

Call `BankBrowser::showMotions(playable, meter)` before making the component visible. `onMotion` receives the local bank record and `onPreset` receives a stable style ID. The boolean is `true` for preview and `false` for application. `onClose` dismisses the browser.

Native GUI automation can use component IDs `bank.search`, `bank.categories`, `bank.families`, `bank.groups` and `bank.items`. Use `ListBox::getListBoxModel()->getNameForRow(row)` to inspect exact row names and `selectRow(row)` to navigate; the result's native button `bank.heart` toggles that specific motion. `motion::Roll::read(file).noteCount()` counts the literal pairs used by the preview.
