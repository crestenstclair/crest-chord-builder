import { existsSync } from "node:fs";
import { readFile } from "node:fs/promises";
import { test, expect } from "@playwright/test";

test.skip(!existsSync("dist/composer/crest-engine.wasm"), "Build the Composer site with npm run build:composer");

async function download(page, name) {
  const [file] = await Promise.all([
    page.waitForEvent("download"),
    page.getByRole("button", { name, exact: true }).click(),
  ]);
  return readFile(await file.path());
}

test("a performed sketch, its fingering and its prompt survive export and reopen", async ({ page }) => {
  const errors = [];
  page.on("pageerror", e => errors.push(e.message));
  const press = name => page.getByRole("button", { name, exact: true }).click();
  const tab = name => page.getByRole("link", { name, exact: true }).click();
  await page.goto("composer/");
  await press("Load");
  const lanes = page.getByRole("region", { name: "Sketch lanes" });
  await lanes.getByRole("button", { name: "Sketch 1, slot 1: Am" }).click();
  await page.getByRole("button", { name: /^Am9 / }).dblclick();
  await press("Performances");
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
  await expect(page.getByText("51 cards", { exact: true })).toBeVisible();
  await expect(page.getByRole("article").getByRole("heading", { level: 2 })).toHaveText("appoggiaturas");
  await expect(page.getByRole("article").locator("blockquote")).toHaveText("MELODY CARD\nleap to a note, then leave it by a step");
  await press("Melody notes");
  await expect(page.getByText("112 studies", { exact: true })).toBeVisible();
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
  await press("New sketchbook");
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
  expect(JSON.parse(await download(page, "Download JSON")).cards).toHaveLength(350);
  for (const name of ["Sketch", "Guitar Chords", "Play Guitar", "Songwriting Cards"]) {
    await page.getByRole("link", { name, exact: true }).click();
    await expect(page.getByRole("heading", { name, exact: true })).toBeVisible();
    expect(await page.evaluate(() => document.documentElement.scrollWidth)).toBe(390);
  }
  await expect(page.getByRole("searchbox", { name: "Search library" })).toHaveValue("K002");
});
