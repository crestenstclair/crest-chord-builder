import { existsSync } from "node:fs";
import { mkdir, readFile, writeFile } from "node:fs/promises";
import { test, expect } from "@playwright/test";

test.skip(!existsSync("dist/composer/crest-engine.wasm"), "Build the Composer site with npm run build:composer");

async function download(page, name) {
  const [file] = await Promise.all([
    page.waitForEvent("download"),
    page.getByRole("button", { name, exact: true }).click(),
  ]);
  return readFile(await file.path());
}

async function addChord(page, slot = 1) {
  await page.getByRole("button", { name:`Sketch 1, slot ${slot}: Add chord`, exact:true }).click();
  await page.getByRole("button", { name:`Add to slot ${slot}`, exact:true }).click();
}

test("a performed sketch, its fingering and its prompt survive export and reopen", async ({ page }) => {
  const errors = [];
  page.on("pageerror", e => errors.push(e.message));
  const press = name => page.getByRole("button", { name, exact: true }).click();
  const tab = name => page.getByRole("link", { name, exact: true }).click();
  await page.goto("composer/");
  await addChord(page);
  await addChord(page, 2);
  const lanes = page.getByRole("region", { name: "Sketch lanes" });
  await lanes.getByRole("button", { name: "Edit Am in Sketch 1, slot 1" }).click();
  await page.getByRole("button", { name: /^Am9 / }).dblclick();
  await page.getByRole("button", { name:/^Perform / }).click();
  await page.getByRole("button", { name: /Triplet rain/ }).click();
  await expect(lanes.locator(".playing")).toHaveCount(1);
  await press("Apply to Sketch 1");
  const midi = await download(page, "Save MIDI…");
  expect(midi.toString("ascii", 0, 4)).toBe("MThd");
  expect(midi.readUInt16BE(12)).toBe(480);
  expect(midi.readUInt32BE(18)).toBe(midi.length - 22);
  await tab("Guitar Chords");
  await press("Clear");
  await page.getByRole("button", { name: /Choose from/ }).click();
  await page.getByRole("dialog").locator(".chart").nth(1).click();
  await press("Save grip");
  await tab("Play Guitar");
  await expect(page.locator(".chart").first()).toContainText("Saved");
  await press("Next");
  await expect(page.locator(".chart").nth(1)).toHaveAttribute("aria-pressed", "true");
  await tab("Songwriting Cards");
  await expect(page.getByText("53 cards", { exact: true })).toBeVisible();
  await expect(page.getByRole("article").getByRole("heading", { level: 2 })).toHaveText("appoggiaturas");
  await expect(page.getByRole("article").locator("blockquote")).toHaveText("MELODY CARD\nleap to a note, then leave it by a step");
  await press("Melody notes");
  await expect(page.getByText("264 studies", { exact: true })).toBeVisible();
  await press("Play");
  await expect(page.locator("#roll .sounding").first()).toBeVisible();
  await press("Pin to Sketch 1");
  await expect(page.locator(".pinned")).toContainText("appoggiaturas");
  const json = await download(page, "Save JSON");
  const lane = JSON.parse(json).sketches[0];
  expect(lane.card).toBe("K001");
  expect(lane.slots[0].grip).toHaveLength(6);
  expect(lane.slots[0].pitches).toEqual([57,60,64,67,71]);
  await press("More…");
  await page.getByRole("dialog").getByRole("button", { name: "New song" }).click();
  await press("Create song");
  await expect(lanes.getByRole("button", { name: "Sketch 1, slot 1: Add chord" })).toBeVisible();
  await press("More…");
  const chooser = page.waitForEvent("filechooser");
  await press("Open JSON…");
  await (await chooser).setFiles({ name: "book.json", mimeType: "application/json", buffer: json });
  await expect(page.locator(".pinned")).toContainText("K001");
  await page.reload();
  expect((await download(page, "Save MIDI…")).equals(midi)).toBe(true);
  expect(errors).toEqual([]);
});

test("New song previews are reversible and MIDI matches the saved time signature", async ({ page }) => {
  await page.goto("composer/");
  const press = name => page.getByRole("button", { name, exact:true }).click();
  const dialog = page.getByRole("dialog", { name:"New song" });
  const create = async () => {
    await press("Views");
    await page.getByRole("dialog").getByRole("button", {name:"New song"}).click();
    await dialog.getByRole("textbox", {name:"Song name"}).fill("Low tide");
    await dialog.getByRole("combobox", {name:"Theme"}).selectOption({label:"Nord"});
    await dialog.getByRole("button", {name:"Light"}).click();
    await dialog.getByRole("radio", {name:"D", exact:true}).check();
    await dialog.getByRole("radio", {name:"Dorian"}).check();
    await dialog.getByRole("radio", {name:"6/8"}).check();
    await dialog.getByRole("spinbutton").fill("106");
  };
  await addChord(page);
  const original = await download(page, "Save JSON");
  await create();
  await press("Cancel");
  expect(await download(page, "Save JSON")).toEqual(original);
  await create();
  await press("Create song");
  const book = JSON.parse(await download(page, "Save JSON"));
  expect(book).toMatchObject({ title:"Low tide", bpm:106, meter:6, appearance:{ light:true, theme:4 } });
  for (const lane of book.sketches) expect(lane).toMatchObject({ tonic:50, mode:1, slots:[] });
  await press("Undo edit");
  expect(await download(page, "Save JSON")).toEqual(original);
  await create();
  await press("Create song");
  await page.reload();
  await expect(page.locator("html")).toHaveAttribute("data-theme","light");
  await expect(page.getByRole("combobox",{name:"Meter"})).toHaveValue("6");
  await addChord(page);
  const compound = await download(page, "Save MIDI…");
  expect([...compound.subarray(33,37)]).toEqual([6,3,36,8]);
  await page.getByRole("combobox",{name:"Meter"}).selectOption("5");
  const odd = await download(page, "Save MIDI…");
  expect([...odd.subarray(33,37)]).toEqual([5,2,24,8]);
  await page.reload();
  expect(await download(page, "Save MIDI…")).toEqual(odd);
});

test("Song previews are isolated, and applying changes edits only the active lane's scale", async ({ page }) => {
  await page.goto("composer/");
  const press = name => page.getByRole("button", { name, exact:true }).click();
  const dialog = page.getByRole("dialog", { name:"Song", exact:true });
  const choose = name => dialog.getByRole("radio", { name, exact:true }).check();
  await addChord(page);
  await press("Copy to empty");
  const original = JSON.parse(await download(page, "Save JSON"));
  expect(original.active).toBe(1);
  const midi = await download(page, "Save MIDI…");
  await page.locator(".session").getByRole("img").click();
  await expect(page.getByRole("dialog")).toHaveCount(0);
  await expect(page.getByRole("region", { name:"Chord pads" })).toHaveCount(0);
  await press("Edit song");
  await expect(dialog.getByRole("group", { name:/Key · Sketch 2/ })).toBeVisible();
  await choose("C");
  await press("Random title");
  await press("Random banner");
  await press("Light");
  await press("Cancel");
  expect(JSON.parse(await download(page, "Save JSON"))).toEqual(original);
  await press("Edit song");
  await dialog.getByLabel("Song name").fill("Low water");
  await choose("F");
  await choose("Dorian");
  await choose("2");
  await press("Themes");
  await press("Nord");
  await press("Banners");
  await press("Whiteout");
  await press("Apply");
  const expected = structuredClone(original);
  expected.title = "Low water";
  expected.appearance = { theme:4, light:false, scene:expect.any(Number) };
  Object.assign(expected.sketches[1], { tonic:41, mode:1 });
  expect(JSON.parse(await download(page, "Save JSON"))).toEqual(expected);
  expect(await download(page, "Save MIDI…")).toEqual(midi);
  await press("Views");
  await press("Show chord pads");
  await expect(page.getByRole("region", { name:"Chord pads" }).getByRole("button").first()).toContainText("Fm");
  await press("Views");
  await press("Hide chord pads");
  await press("Edit song");
  await press("Apply");
  await press("Undo edit");
  expect(JSON.parse(await download(page, "Save JSON"))).toEqual(original);
});

test("Sketch tiles preview in place, with separate edit and undoable remove buttons", async ({page}) => {
  await page.goto("composer/");
  await page.getByRole("button", {name:/^Perform /}).waitFor();
  await page.evaluate(async () => {
    const {newBook, storageKey, rest} = await import("./book.js");
    const book = newBook();
    book.sketches[0].slots = [
      {name:"Am/C", root:57, pitches:[60,64,69], quarterBars:4},
      {name:"Dsus2", root:50, pitches:[50,52,57], quarterBars:4},
      {name:"Fmadd9", root:53, pitches:[53,56,60,67], quarterBars:4}, rest(),
    ];
    localStorage.setItem(storageKey, JSON.stringify(book));
  });
  await page.reload();
  const button = name => page.getByRole("button", {name,exact:true});
  const original = await download(page, "Save JSON");
  const chord = button("Sketch 1, slot 2: Dsus2");
  await chord.click();
  await expect(chord).toHaveClass(/\bplaying\b/);
  await expect(page.locator(".piano .playing")).toHaveCount(3);
  expect(await page.locator(".piano .playing").evaluateAll(keys => keys.map(k => +k.dataset.key))).toEqual([50,52,57]);
  await button("Sketch 1, slot 3: Fmadd9").click();
  await expect(chord).not.toHaveClass(/\bplaying\b/);
  await expect(page.locator(".piano .playing")).toHaveCount(4);
  await button("Sketch 1, slot 4: Rest").click();
  await expect(page.locator(".playing")).toHaveCount(0);
  expect(await download(page, "Save JSON")).toEqual(original);
  await page.setViewportSize({width:390, height:844});
  await button("Edit Dsus2 in Sketch 1, slot 2").click();
  await expect(button("Replace slot 2")).toBeVisible();
  await button("Back to Sketch").click();
  await button("Remove Am/C in Sketch 1, slot 1").click();
  await expect(button("Sketch 1, slot 1: Dsus2")).toBeVisible();
  await expect(button("Sketch 1, slot 4: Add chord")).toBeVisible();
  await button("Undo edit").click();
  expect(await download(page, "Save JSON")).toEqual(original);
});

test("a tile revoices a held part on the new chord and stops at the next slot", async ({page}) => {
  await page.goto("composer/");
  await addChord(page);
  const midi = await download(page, "Save MIDI…");
  await page.evaluate(async bytes => {
    const {storageKey} = await import("./book.js");
    const book = JSON.parse(localStorage.getItem(storageKey));
    const lane = book.sketches[0];
    // The exported Am lasts a whole bar, spanning all three quarter-bar slots.
    const g = {name:"G", root:55, pitches:[55,59,62], quarterBars:1};
    lane.slots = [{...lane.slots[0], quarterBars:1}, g, g];
    Object.assign(lane, {performance:"import", midi:bytes, midiName:"Sustain", midiPath:"Room/Sustain.mid"});
    localStorage.setItem(storageKey, JSON.stringify(book));
  }, [...midi]);
  await page.reload();
  const tile = page.getByRole("button", {name:"Sketch 1, slot 2: G", exact:true});
  await tile.click();
  await expect(tile).toHaveClass(/\bplaying\b/);
  expect(await page.locator(".piano .playing").evaluateAll(keys => keys.map(k => +k.dataset.key))).toEqual([55,59,62]);
  await expect(page.locator(".playing")).toHaveCount(0, {timeout:1200});
});

test("theme and artwork previews preserve the current chord draft and exported music", async ({ page }) => {
  await page.goto("composer/");
  const press = name => page.getByRole("button", { name, exact: true }).click();
  await addChord(page);
  const midi = await download(page, "Save MIDI…");
  await press("Edit Am in Sketch 1, slot 1");
  await page.getByRole("button", { name: /^Am7 / }).click();
  await press("Inv +");
  await press("Edit song");
  await press("Themes");
  await press("Nord");
  await press("Apply");
  await expect(page.locator("#selection b")).toContainText("Am7/C");
  await expect(page.getByRole("img", { name: "Fjord Light" })).toBeVisible();
  await press("Edit song");
  await press("Banners");
  await press("Whiteout");
  await press("Apply");
  await expect(page.locator("#selection b")).toContainText("Am7/C");
  expect(await download(page, "Save MIDI…")).toEqual(midi);
  await page.reload();
  await expect(page.getByRole("img", { name: "Whiteout" })).toBeVisible();
});

test("slot editor switches between independent picker and builder drafts without saving", async ({ page }) => {
  await page.goto("composer/");
  const press = name => page.getByRole("button", { name, exact:true }).click();
  await press("Sketch 1, slot 1: Add chord");
  await page.getByRole("button", { name:/^Am7 / }).click();
  await press("Inv +");
  await press("Chord builder");
  const dialog = page.getByRole("dialog");
  await dialog.getByRole("button", { name:"Quality Major", exact:true }).click();
  await dialog.getByPlaceholder("Chord label").fill("My chord");
  await dialog.getByRole("button", { name:"Chord picker" }).click();
  await expect(page.locator("#selection b")).toContainText("Am7/C");
  await press("Edit song");
  await dialog.getByRole("radio", { name:"Dorian" }).check();
  await press("Apply");
  await press("Chord builder");
  await expect(dialog.getByPlaceholder("Chord label")).toHaveValue("My chord");
  await expect(dialog.locator(".editor-scale-context")).toContainText("Dorian");
  await dialog.getByRole("button", { name:"Chord picker" }).click();
  await press("Back to Sketch");
  expect(JSON.parse(await download(page, "Save JSON")).sketches[0].slots).toEqual([]);
});

test("switching during a formula search never saves the old grip under the new name", async ({ page }) => {
  await page.goto("composer/");
  let engine;
  await page.route("**/chords*.wasm", route => { engine = route; });
  const press = name => page.getByRole("button", { name, exact:true }).click();
  await press("Sketch 1, slot 1: Add chord");
  await press("Chord builder");
  await expect.poll(() => Boolean(engine)).toBe(true);
  const editor = page.locator("#editor");
  await editor.getByRole("tab", { name:"Fretboard" }).click();
  await press("Clear grip");
  for (const [string, fret] of [[1,0],[2,2],[4,1]]) {
    await editor.locator(`[data-string="${string}"][data-fret="${fret}"]`).click();
  }
  const add = editor.getByRole("button", { name:"Add to slot", exact:true });
  await expect(add).toBeEnabled();
  await editor.getByRole("tab", { name:"Scale" }).click();
  await press("Chord interval ♭7");
  await editor.getByRole("button", { name:"Chord picker" }).click();
  await press("Chord builder");
  await expect(add).toBeDisabled();
  await engine.continue();
  await add.click();
  const chord = JSON.parse(await download(page, "Save JSON")).sketches[0].slots[0];
  expect(chord.pitches.map(p => p % 12)).toContain(7); // G is the new seventh of Am7.
});

const folderRow = (dialog, name) => dialog.getByRole("treeitem", {name, exact:true});
async function browseFolders(dialog, ...path) {
  for (const name of path) await folderRow(dialog, name).click();
}

test("performance rolls preview without editing; only Apply assigns the selected lane", async ({ page }) => {
  await page.goto("composer/");
  await addChord(page);
  const original = await download(page, "Save JSON");
  const open = () => page.locator('[data-act="performance"][data-lane="1"]').click();
  const dialog = page.getByRole("dialog", {name:"Performances"});
  await open();
  await expect(dialog.locator("#style-count")).toHaveText("8665 patterns");
  await expect(dialog.locator(".thumbnail svg").first()).toBeVisible();
  const shape = dialog.locator("#current-roll path").last();
  const block = await shape.getAttribute("d");
  await dialog.getByRole("searchbox").fill("prism");
  await dialog.getByRole("button", {name:/Prism/}).click();
  await expect(shape).not.toHaveAttribute("d", block);
  await expect(dialog.locator(".roll-chords .playing")).toHaveText("Am");
  await expect(dialog.locator(".preview-label")).toContainText("Reference chord");
  await expect(dialog.locator(".roll i")).toBeVisible();
  await page.keyboard.press("Escape");
  expect(await download(page, "Save JSON")).toEqual(original);
  await open();
  await browseFolders(dialog, "Arpeggios");
  await dialog.getByRole("button", {name:/Prism/}).click();
  await dialog.getByRole("button", {name:"Apply to Sketch 2"}).click();
  await page.reload();
  const book = JSON.parse(await download(page, "Save JSON"));
  expect(book.sketches[0]).toEqual(JSON.parse(original).sketches[0]);
  expect(book.sketches[1]).toMatchObject({ performance:"arp-prism", slots:[] });
  await open();
  await dialog.getByRole("button", {name:"Library", exact:true}).click();
  await expect(dialog.locator("#style-count")).toHaveText("1335 patterns");
  await expect(dialog.getByRole("combobox")).toHaveCount(0);
  const performances = folderRow(dialog, "Performances");
  await performances.click();
  await expect(dialog.locator("#style-count")).toHaveText("233 patterns");
  await expect(performances).toHaveAttribute("aria-expanded","true");
  await expect(dialog.getByRole("treeitem", {level:3})).toHaveCount(13);
  await performances.click();
  await expect(folderRow(dialog, "Adagio")).toHaveCount(0);
  await performances.press("ArrowRight");
  await browseFolders(dialog, "Adagio");
  await expect(dialog.locator(".styles button")).toHaveCount(21);
  await dialog.getByRole("button", {name:"Go to Performances"}).click();
  await expect(dialog.locator("#style-count")).toHaveText("233 patterns");
  await browseFolders(dialog, "Adagio");
  await dialog.getByRole("button", {name:/Accento/}).click();
  await dialog.getByRole("button", {name:"Apply to Sketch 2"}).click();
  await page.reload();
  await open();
  await expect(folderRow(dialog, "Adagio")).toHaveAttribute("aria-selected","true");
  await expect(dialog.getByRole("button", {name:/Accento/})).toHaveAttribute("aria-pressed","true");
});

test("row samples skip a lead-in and stop in three seconds; the roll plays every written slot", async ({page}) => {
  await page.goto("composer/");
  await page.getByRole("button", {name:/^Perform /}).waitFor();
  await page.evaluate(async () => {
    const {newBook, storageKey, rest} = await import("./book.js");
    const book = newBook();
    book.bpm = 120;
    book.sketches[0].slots = [
      {...rest(), quarterBars:2},
      {name:"Am9", root:57, pitches:[57,60,64,67,71], quarterBars:4},
      {name:"F/A", root:53, pitches:[57,60,65], quarterBars:4},
      {name:"G7", root:55, pitches:[55,59,62,65], quarterBars:4},
    ];
    localStorage.setItem(storageKey, JSON.stringify(book));
  });
  await page.reload();
  const original = await download(page, "Save JSON");
  await page.getByRole("button", {name:/^Perform /}).click();
  const dialog = page.locator("#performances");
  const labels = dialog.locator(".roll-chords span");
  const playing = dialog.locator(".roll-chords .playing");
  await expect(labels).toHaveText(["Rest", "Am9", "F/A", "G7"]);
  await dialog.getByRole("button", {name:/Prism/}).click();
  await expect(playing).toHaveText("Am9");
  await expect(playing).toHaveText("F/A");
  await expect(playing).toHaveCount(0, {timeout:2000});
  await dialog.locator("#current-roll").click();
  await expect(playing).toHaveText("Rest");
  await expect(playing).toHaveText("Am9");
  await expect(playing).toHaveText("F/A");
  await expect(playing).toHaveText("G7");
  await dialog.getByRole("button", {name:"Stop"}).click();
  await expect(playing).toHaveCount(0);
  await page.keyboard.press("Escape");
  expect(await download(page, "Save JSON")).toEqual(original);
});

test("bundled transcriptions are available without imports and reopen on the same song part", async ({ page }) => {
  await page.goto("composer/");
  await addChord(page);
  const open = () => page.locator('[data-act="performance"][data-lane="0"]').click();
  const dialog = page.locator("#performances");
  await open();
  await dialog.getByRole("button", {name:"Bands", exact:true}).click();
  await expect(dialog.locator("#style-count")).toHaveText("7294 patterns");
  await browseFolders(dialog, "AC/DC", "Back In Black", "02 Main riff");
  await expect(dialog.locator(".styles button")).toHaveCount(3);
  await browseFolders(dialog, "Bar 011.4375 - 8.3125 bars", "Drums");
  await dialog.getByRole("button", {name:/02 Main riff - Drums/}).click();
  await dialog.getByRole("button", {name:"Apply to Sketch 1"}).click();
  await page.reload();
  await open();
  await expect(folderRow(dialog, "AC/DC")).toHaveAttribute("aria-expanded","true");
  await expect(folderRow(dialog, "02 Main riff")).toHaveAttribute("aria-expanded","true");
  await expect(folderRow(dialog, "Drums")).toHaveAttribute("aria-selected","true");
  await browseFolders(dialog, "Bass");
  await expect(dialog.locator(".styles button")).toContainText("02 Main riff - Bass");
});

test("Never Meant maps the picking pattern to the lane tonic and then to each written chord", async ({ page }) => {
  await page.goto("composer/");
  const dialog = page.locator("#performances");
  const open = () => page.locator('[data-act="performance"][data-lane="0"]').click();
  await open();
  await dialog.getByRole("button", {name:"Bands", exact:true}).click();
  await browseFolders(dialog, "American Football", "Never Meant", "02 Opening theme");
  const guitar = dialog.getByRole("button", {name:/02 Opening theme - Clean electric guitar/});
  await guitar.click();
  await expect(dialog.locator(".preview-label")).toContainText("Reference chord · 90 BPM");
  await expect(dialog.locator(".roll-chords .playing")).toHaveText("Am");
  expect((await dialog.locator("#current-roll path").last().getAttribute("d")).match(/M/g)).toHaveLength(217);
  await dialog.getByRole("button", {name:"Apply to Sketch 1"}).click();
  const attacks = bytes => Array.from(bytes.keys()).filter(i => bytes[i] === 0x90 && bytes[i+2] === 100)
    .map(i => bytes[i+1]);
  const reference = attacks(await download(page, "Save MIDI…"));
  expect(reference).toHaveLength(217);
  expect(reference.slice(0, 9)).toEqual([64,60,60,60,60,60,64,60,60]);
  expect(JSON.parse(await download(page, "Save JSON")).sketches[0].slots).toEqual([]);
  await page.evaluate(async () => {
    const {storageKey, rest} = await import("./book.js");
    const book = JSON.parse(localStorage.getItem(storageKey));
    book.bpm = 120;
    book.sketches[0].slots = [
      {name:"Dm7", root:50, pitches:[50,53,57,60], quarterBars:4},
      {name:"G/B", root:43, pitches:[47,50,55], quarterBars:4},
      rest(),
      {name:"Cm", root:60, pitches:[60,63,67], quarterBars:4},
    ];
    localStorage.setItem(storageKey, JSON.stringify(book));
  });
  await page.reload();
  const original = await download(page, "Save JSON");
  await open();
  await expect(guitar).toHaveAttribute("aria-pressed", "true");
  const names = ["Dm7", "G/B", "Rest", "Cm"];
  await expect(dialog.locator(".roll-chords span")).toHaveText(names);
  await browseFolders(dialog, "02 Opening theme");
  await dialog.getByRole("button", {name:/02 Opening theme - Drums/}).click();
  await expect(dialog.locator(".roll-chords span")).toHaveText(names);
  await guitar.click();
  await expect(dialog.locator(".preview-label")).toContainText("120 BPM");
  await expect(page.locator(".rows .playing")).toHaveAttribute("aria-label", "Sketch 1, slot 1: Dm7");
  await expect(dialog.locator(".roll-chords .playing")).toHaveText("G/B");
  await dialog.locator("#current-roll").click();
  await expect(dialog.locator(".roll-chords .playing")).toHaveText("Dm7");
  await page.keyboard.press("Escape");
  expect(await download(page, "Save JSON")).toEqual(original);
  const performed = attacks(await download(page, "Save MIDI…"));
  // Index 2 plays the fifth on Dm7, not its seventh or a source guitar note.
  expect(performed).toEqual([57,53,53,53,53,53,57,53,53, 50,55,50,50,50,55,55, 67,63,63,63,63,63,67,63,63]);
  await page.getByRole("button", {name:"Sketch 1, slot 2: G/B",exact:true}).click();
  await expect(page.locator('.piano [data-key="50"]')).toHaveClass(/\bplaying\b/);
  await page.getByRole("button", {name:"Octave up"}).first().click();
  expect(attacks(await download(page, "Save MIDI…"))).toEqual(performed.map(pitch => pitch + 12));
});

test("Bands drills through the arrangement, resets descendants and keeps drum keys on export", async ({ page }) => {
  await page.setViewportSize({width:390, height:844});
  await page.goto("composer/");
  await addChord(page);
  const open = () => page.locator('[data-act="performance"][data-lane="0"]').click();
  const dialog = page.locator("#performances");
  await open();
  await dialog.getByRole("button", {name:"Bands", exact:true}).click();
  await browseFolders(dialog, "Glass Harbor", "Breakwater", "Verse", "Opening");
  await expect(dialog.getByRole("treeitem", {level:6})).toHaveCount(4);
  await browseFolders(dialog, "Bass");
  await expect(dialog.locator(".styles button")).toHaveCount(1);
  await browseFolders(dialog, "Chorus");
  await expect(dialog.locator("#style-count")).toHaveText("4 patterns");
  await expect(dialog.locator(".folder-path button")).toHaveText(["Bands","Glass Harbor","Breakwater","Chorus"]);
  await browseFolders(dialog, "Hook");
  await dialog.getByRole("treeitem", {name:"Drums", exact:true}).first().click();
  await dialog.getByRole("button", {name:/Open hats/}).click();
  await expect(dialog.locator(".roll i")).toBeVisible();
  await dialog.getByRole("button", {name:"Apply to Sketch 1"}).click();
  await page.reload();
  const midi = await download(page, "Save MIDI…");
  expect(midi.includes(Buffer.from([0x99, 36, 109]))).toBe(true);
  await open();
  await expect(folderRow(dialog, "Drums")).toHaveAttribute("aria-selected","true");
  await expect(folderRow(dialog, "Hook")).toHaveAttribute("aria-expanded","true");
  await expect(dialog.locator(".styles button")).toHaveCount(1);
  expect(await dialog.evaluate(el => el.scrollWidth <= el.clientWidth)).toBe(true);
});

test("opening a Bands directory retains deeper takes independently of the indexed bank", async ({ page }, info) => {
  await page.goto("composer/");
  await addChord(page);
  const midi = await download(page, "Save MIDI…");
  const folder = info.outputPath("Bands");
  const section = `${folder}/Quarry/Tracks/Verse/Outro`;
  const take = `${section}/Guitar/Room/Take 3`;
  await mkdir(take, {recursive:true});
  await mkdir(`${section}/Guitar/Room/Take 1`);
  await writeFile(`${section}/Guitar/Room/Take 1/Riff.mid`, midi);
  await writeFile(`${take}/Riff.mid`, midi);
  await writeFile(`${section}/Bass.midi`, midi);
  await mkdir(`${section}/Keys/Custom`, {recursive:true});
  await writeFile(`${section}/Keys/Custom/Pad.mid`, midi);
  await writeFile(`${folder}/Quarry/Loose.mid`, midi);
  await writeFile(`${folder}/Standalone.mid`, midi);
  const open = () => page.getByRole("button", {name:/^Perform /}).click();
  const dialog = page.locator("#performances");
  await open();
  const chooser = page.waitForEvent("filechooser");
  await dialog.getByRole("button", {name:"Open Bands…"}).click();
  await (await chooser).setFiles(folder);
  await expect(dialog.getByRole("button", {name:/Standalone/})).toBeVisible();
  await browseFolders(dialog, "Quarry");
  await expect(dialog.locator(".styles button")).toHaveCount(5);
  await browseFolders(dialog, "Tracks", "Verse", "Outro", "Keys", "Custom");
  await expect(dialog.locator(".styles button")).toContainText("Pad");
  await browseFolders(dialog, "Guitar", "Room", "Take 3");
  await expect(dialog.locator(".styles button")).toHaveCount(1);
  await dialog.getByRole("button", {name:/Riff/}).click();
  await dialog.getByRole("button", {name:"Apply to Sketch 1"}).click();
  await page.reload();
  await open();
  await expect(folderRow(dialog, "Take 3")).toHaveAttribute("aria-selected", "true");
  await expect(dialog.locator(".folder-path button")).toHaveText(["Bands","Quarry","Tracks","Verse","Outro","Guitar","Room","Take 3"]);
  await browseFolders(dialog, "Outro");
  await expect(dialog.locator(".styles button")).toHaveCount(4);
  await expect(dialog.getByRole("button", {name:/Bass/})).toBeVisible();
  await dialog.getByRole("button", {name:"Library", exact:true}).click();
  await expect(dialog.locator("#style-count")).toHaveText("1335 patterns");
});

test("a local bank stays in the browser; the chosen MIDI travels with the song", async ({ page }, info) => {
  await page.goto("composer/");
  await addChord(page);
  const midi = await download(page, "Save MIDI…");
  const folder = info.outputPath("Local Bank");
  await mkdir(`${folder}/motions`, { recursive:true });
  await writeFile(`${folder}/motions/example.mid`, midi);
  await writeFile(`${folder}/index.json`, JSON.stringify({ version:1, motions:[
    { name:"Test riff", family:"Performances", group:"Slow/Room/Alternate", midi:"motions/example.mid" },
  ] }));
  const open = () => page.getByRole("button", {name:/^Perform /}).click();
  const dialog = page.getByRole("dialog", {name:"Performances"});
  await open();
  await dialog.locator("[webkitdirectory]").setInputFiles(folder);
  await expect(dialog.getByRole("button", {name:"Local", exact:true})).toHaveAttribute("aria-pressed", "true");
  await browseFolders(dialog, "Performances", "Slow", "Room", "Alternate");
  await dialog.getByRole("button", {name:/Test riff/}).click();
  await dialog.getByRole("button", {name:"Apply to Sketch 1"}).click();
  await page.reload();
  const book = JSON.parse(await download(page, "Save JSON"));
  expect(book.sketches[0]).toMatchObject({ performance:"import", midiName:"Test riff", midi:[...midi] });
  await open();
  await expect(dialog.getByRole("button", {name:"Local", exact:true})).toHaveAttribute("aria-pressed", "true");
  await expect(folderRow(dialog, "Alternate")).toHaveAttribute("aria-selected", "true");
  await expect(dialog.getByRole("button", {name:/Test riff/})).toHaveAttribute("aria-pressed", "true");
});

test("the picker groups chords by the active scale before paging, including search", async ({ page }) => {
  await page.goto("composer/");
  const lanes = page.getByRole("region", { name: "Sketch lanes" });
  const open = () => lanes.getByRole("button", { name: "Sketch 1, slot 1: Add chord" }).click();
  await open();
  const choices = page.locator(".choices");
  const names = choices.locator("strong");
  const first = await names.allTextContents();
  expect(first.slice(0, 5)).toEqual(["Am", "Asus2", "Asus4", "Am7", "Am9"]);
  expect(first.indexOf("Amaj")).toBeGreaterThan(first.indexOf("Am11"));
  const major = choices.getByRole("button", { name: /^Amaj .*Outside scale/ });
  await expect(major.locator(".foreign-note")).toHaveText("D♭4");
  const color = el => el.evaluate(node => getComputedStyle(node).color);
  expect(await color(major.locator("strong"))).not.toBe(await color(names.first()));
  await major.click();
  await expect(page.locator("#selected")).toContainText("Amaj");
  await page.getByRole("button", { name: "Voicings" }).click();
  await expect(choices.getByRole("button", { name: /Dynamic · Outside scale/ })).toBeVisible();
  await page.getByRole("button", { name: "Substitutions" }).click();
  await expect(choices.getByRole("button").last()).toContainText("Parallel mode · Outside scale");

  await page.getByRole("searchbox", { name: "Find any chord" }).fill("m");
  await expect(choices.getByRole("button", { name: /In scale/ })).toHaveCount(18);
  await page.getByRole("button", { name: /^Page 1 \// }).click();
  const labels = await choices.locator("small:last-child").allTextContents();
  expect(labels).toContain("In scale");
  expect(labels).toContain("Outside scale");
  expect(labels).toEqual([...labels].sort());

  await page.getByRole("button", { name:"Edit song" }).click();
  await page.getByRole("radio", { name:"Major", exact:true }).check();
  await page.getByRole("button", { name:"Apply", exact:true }).click();
  await page.getByRole("button", { name:"Back to Sketch" }).click();
  await open();
  await expect(choices.getByRole("button").first()).toHaveAccessibleName(/^A .*In scale/);
  await expect(choices.getByRole("button", { name: /^Am .*Outside scale/ }).locator(".foreign-note")).toHaveText("C4");
});

test("inversion controls preserve the chosen chord and save the sounding bass", async ({ page }) => {
  const press = name => page.getByRole("button", { name, exact: true }).click();
  const lanes = page.getByRole("region", { name: "Sketch lanes" });
  const selection = page.locator("#selection b");
  await page.goto("composer/");
  await lanes.getByRole("button", { name: "Sketch 1, slot 1: Add chord" }).click();
  await page.getByRole("button", { name: /^Am7 / }).click();
  await press("Inv +");
  // The same four pitches could be named C6, but the chosen harmony is Am7.
  await expect(selection).toHaveText("Am7/C · C4 E4 G4 A4");
  await press("Inv +");
  await expect(selection).toHaveText("Am7/E · E4 G4 A4 C5");
  await press("Inv −");
  await press("Oct −");
  await expect(selection).toHaveText("Am7/C · C3 E3 G3 A3");
  await press("Add to slot 1");
  const saved = JSON.parse(await download(page, "Save JSON")).sketches[0].slots[0];
  expect(saved).toEqual({ name: "Am7/C", root: 45, pitches: [48,52,55,57], quarterBars: 4 });
  await page.reload();
  await lanes.getByRole("button", { name: "Edit Am7/C in Sketch 1, slot 1" }).click();
  await expect(selection).toHaveText("Am7/C · C3 E3 G3 A3");
  await press("Inv −");
  await expect(selection).toHaveText("Am7 · A2 C3 E3 G3");
  await press("Voicings");
  await page.getByRole("button", { name: /^Am7\/E .*Inversion 2/ }).dblclick();
  await expect(lanes.getByRole("button", { name: "Sketch 1, slot 1: Am7/E" })).toBeVisible();
});

test("lesson context is searchable and stays separate from the original excerpt", async ({ page }) => {
  await page.goto("composer/#cards/K070");
  const title = "Extend the last phrase from 4 bars to 5";
  const quote = "first phrase is 4 bars long\nthis is useful…\nmelody cards";
  const detail = page.locator("#detail");
  await expect(detail.locator("h2")).toHaveText(title);
  await detail.getByText("Original note · 2026/07/14").click();
  await expect(detail.locator("details blockquote")).toHaveText(quote);
  await page.getByRole("button", { name: "Lesson notes", exact: true }).click();
  await page.getByRole("searchbox").fill("first phrase is 4 bars long");
  await expect(page.locator("#results strong")).toHaveText(title);
  await expect(detail.locator("h2")).toHaveText(title);
  await expect(detail.locator("blockquote.lesson")).toHaveText(quote);
  await page.getByRole("searchbox").fill("drags the chord out");
  await expect(detail.locator("cite")).toHaveText("Hallelujah");
  await expect(detail.locator("p").first()).toContainText("four-bar phrases");
  await expect(detail.locator(".lesson-context")).toContainText("the last phrase is a 5 measure phrase");
  await detail.locator(".related").click();
  await expect(detail.locator(".lesson-context")).toContainText("drags the chord out");
  const card = JSON.parse(await download(page, "Card JSON"));
  expect(card.title).toBe(title);
  expect(card.notes[0].excerpt).toBe(quote);
  expect(card.notes[0].context).toContain("drags the chord out");
  expect(card.study.score.beats).toBe(52);
  expect(card.tryIt).toBeNull();
});

test("the study plays melody and accompaniment together and can solo a part", async ({ page }) => {
  await page.addInitScript(() => {
    window.attacks = [];
    const start = OscillatorNode.prototype.start;
    OscillatorNode.prototype.start = function (at) {
      window.attacks.push([at, Math.round(69 + 12 * Math.log2(this.frequency.value / 440))]);
      start.call(this, at);
    };
  });
  await page.goto("composer/#cards");
  const track = page.getByRole("combobox", { name: "Study track" });
  const play = page.getByRole("button", { name: "Play", exact: true });
  await expect(track).toHaveValue("all");
  await play.click();
  await expect(page.locator("#roll .sounding")).toHaveCount(4);
  const events = await page.evaluate(() => window.attacks.splice(0));
  expect(events.filter(([at]) => at === events[0][0]).map(([, n]) => n).sort()).toEqual([50,57,65,69]);
  await track.selectOption({ label: "Lead only" });
  await expect(page.locator("#roll .sounding")).toHaveCount(0);
  await play.click();
  expect(await page.evaluate(() => window.attacks.map(([, n]) => n))).toEqual([69,76,74,74]);
  await page.getByRole("button", { name: "Lesson notes", exact: true }).click();
  await page.getByRole("searchbox").fill("oblique motion");
  await expect(track).toHaveValue("all");
  await play.click();
  await expect(page.locator("#roll .sounding")).toHaveCount(2);
  const [file] = await Promise.all([
    page.waitForEvent("download"),
    page.getByRole("link", { name: "MIDI", exact: true }).click(),
  ]);
  expect(await readFile(await file.path())).toEqual(await readFile("songwriting-cards/study-midi/lesson-k323.mid"));
});

test("glossary examples are searchable, playable at the written tempos, and downloadable with the card", async ({ page }) => {
  await page.addInitScript(() => {
    window.onsets = [];
    const start = OscillatorNode.prototype.start;
    OscillatorNode.prototype.start = function (time) {
      window.onsets.push(time);
      start.call(this, time);
    };
  });
  await page.goto("composer/#cards/K146");
  const detail = page.locator("#detail");
  await expect(page.locator("#filter")).toHaveValue("Glossary");
  await expect(page.locator("#count")).toHaveText("142 cards");
  await expect(page.locator("#results [aria-current]")).toBeInViewport();
  await expect(detail.locator("h2")).toHaveText("Metric modulation");
  await expect(detail.locator(".example")).toContainText("dotted quarters");
  await expect(detail.locator(".cue")).toBeVisible();
  await page.getByLabel("Study track").selectOption({ label: "Quarter notes only" });
  await detail.getByRole("button", { name: "Play", exact: true }).click();
  const onsets = await page.evaluate(() => window.onsets);
  expect(onsets).toHaveLength(12);
  expect(onsets[6] - onsets[0]).toBeCloseTo(3);
  expect(onsets[11] - onsets[6]).toBeCloseTo(3.75);
  await page.getByRole("searchbox").fill("F and B (spelled");
  await expect(detail.locator("h2")).toHaveText("Tritone substitution");
  await expect(detail.locator("#roll .sounding")).toHaveCount(0);
  await detail.getByText("Try it yourself").click();
  await expect(detail.locator("details")).toContainText("Swap G7 for D♭7");
  const card = JSON.parse(await download(page, "Card JSON"));
  expect(card.study.cardId).toBe("K180");
  expect(card.study.score.tracks[0].notes.map(n => n.name)).toEqual(["G2", "C3", "D♭3", "C3"]);
  const [file] = await Promise.all([
    page.waitForEvent("download"),
    detail.getByRole("link", { name: "MIDI", exact: true }).click(),
  ]);
  expect(await readFile(await file.path())).toEqual(await readFile("songwriting-cards/study-midi/gl-tritone-substitution.mid"));
  await page.getByRole("button", { name: "Melody notes", exact: true }).click();
  await page.locator("#filter").selectOption({ label: "Glossary" });
  await expect(page.locator("#count")).toHaveText("142 studies");
});

test("phone layout keeps the cards and the sketch in the same workspace", async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto("composer/#cards");
  await page.getByRole("searchbox", { name: "Search library" }).fill("K002");
  const card = JSON.parse(await download(page, "Card JSON"));
  expect(card.id).toBe("K002");
  expect(card.title).toBe("Trill");
  expect(card.tryIt).toBeNull();
  expect(card.listenFor).toBeNull();
  expect(card.study.score.tracks[0].notes.length).toBeGreaterThan(0);
  expect(JSON.parse(await download(page, "Download JSON")).cards).toHaveLength(352);
  for (const name of ["Sketch", "Guitar Chords", "Play Guitar", "Songwriting Cards"]) {
    await page.getByRole("link", { name, exact: true }).click();
    await expect(page.getByRole("heading", { name, exact: true })).toBeVisible();
    expect(await page.evaluate(() => document.documentElement.scrollWidth)).toBe(390);
  }
  await expect(page.getByRole("searchbox", { name: "Search library" })).toHaveValue("K002");
});
