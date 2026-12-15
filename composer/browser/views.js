import { esc, options } from "../ui.js";
import { NOTES, SCALES, scaleChords, pitchName } from "../music.js";
import { laneName, modes, slotCount } from "./book.js";

export const select = (field, label, entries, value) =>
  `<select data-field="${field}" aria-label="${label}" title="${label}">${options(entries, value)}</select>`;
export const btn = (action, title, attrs = "") => `<button data-act="${action}" ${attrs}>${title}</button>`;
export const two = n => String(n).padStart(2, "0");
export const numbered = entries => entries.map((name, i) => [i, name]);
export const laneSelect = book => select("lane", "Destination", numbered(book.sketches.map((lane, i) =>
  lane.name === laneName(i) ? lane.name : `${laneName(i)} · ${lane.name}`)), book.active);
const pageNames = { sketch: "Sketch", guitar: "Guitar Chords", play: "Play Guitar", cards: "Songwriting Cards" };

export function header({ book, page, history }) {
  const tabs = Object.entries(pageNames).map(([key, name]) =>
    `<a href="#${key}" ${page === key ? 'aria-current="page"' : ""}>${name}</a>`).join("");
  return `<header class="row global">
    <div class="brandmark" title="Crest Composer">Parts Zoo <small>/ &nbsp; COMPOSER</small></div>
    <nav aria-label="Composer">${tabs}</nav>
    <div class="row end transport">
      ${btn("undo", "Undo edit", history.length ? "" : "disabled")}
      ${btn("play", "Play sketch", book.sketches[book.active].slots.length ? "" : "disabled")}
      ${btn("stop", "Stop")}
      <label class="tempo">BPM <input type="number" data-field="bpm" value="${book.bpm}" min="20" max="400"></label>
      ${select("meter", "Meter", [[3, "3/4"], [4, "4/4"]], book.meter)}
      ${btn("more", "More…")}
    </div>
  </header>`;
}

export function scaleBar({ book, catalog, palette, recipe, degree }) {
  const lane = book.sketches[book.active];
  const root = lane.tonic % 12, mode = SCALES[modes[lane.mode]];
  const romans = scaleChords(root, mode, recipe === 1 ? 4 : 3);
  const recipes = numbered(catalog.recipes).filter(([, title]) => title);
  recipes[0][1] = "Triads";
  recipes[1][1] = "7ths";
  return `<section class="scale-band band">
    <div><small>Current scale</small><div class="row">
      ${select("root", "Scale root", numbered(NOTES), root)}
      ${select("mode", "Scale", numbered(modes.map(id => SCALES[id].name)), lane.mode)}</div></div>
    <div class="degrees">${palette.map((chord, i) => btn("degree",
      `<strong>${esc(chord.name)}</strong><small>${esc(romans[i].roman)}${chord.inKey ? "" : " •"}</small>`,
      `data-degree="${i}" aria-pressed="${degree === i}" title="Hear ${esc(chord.name)}"`)).join("")}</div>
    <div class="row">${select("recipe", "Chord palette", recipes, recipe)}
      ${select("octave", "Scale octave", [[2,"Oct 2"],[3,"Oct 3"],[4,"Oct 4"]], Math.floor(lane.tonic / 12) - 1)}</div>
  </section>`;
}

function cells(lane, index, active, position) {
  return Array.from({ length: slotCount }, (_, i) => {
    const item = lane.slots[i];
    const size = item?.quarterBars / 4;
    return btn("slot", item
      ? `<strong>${esc(item.name)}</strong><small>${two(i+1)} &nbsp;/&nbsp; ${size} ${size === 1 ? "bar" : "bars"}</small>`
      : `<strong>${i === lane.slots.length ? "+" : ""}</strong>`,
    `class="cell ${item ? "used" : ""}" data-lane="${index}" data-slot="${i}"
      aria-label="${esc(lane.name)}, slot ${i+1}: ${esc(item?.name || "Add chord")}" aria-pressed="${active && i === position}"`);
  }).join("");
}

function sketchRow(lane, i, state) {
  const active = state.book.active === i;
  return `<div class="sketch-row ${active ? "active" : ""}">
    <div class="lane-head">
      ${btn("lane", `${two(i+1)} &nbsp;${esc(lane.name)}`, `class="lane-title" data-lane="${i}"`)}
      <div>${btn("shift", "−", `data-lane="${i}" data-shift="-12" aria-label="Octave down"`)}${btn("shift", "+", `data-lane="${i}" data-shift="12" aria-label="Octave up"`)}</div>
      ${btn("performance", esc(styleName(lane, state.catalog)), `class="style-name" data-lane="${i}"`)}
      ${btn("play", "▷ Play", `data-lane="${i}" ${lane.slots.length ? "" : "disabled"}`)}
    </div>
    ${cells(lane, i, active, state.index)}
    <div class="row">
      ${btn("bind", "Bind", `data-lane="${i}" aria-pressed="${state.bind === i}" title="Play with keys 1–8"`)}
      ${btn("lane-settings", "…", `data-lane="${i}" aria-label="Edit ${esc(lane.name)}"`)}
    </div>
  </div>`;
}

export function styleName(lane, catalog) {
  if (!lane.perform) return "Block chords";
  if (lane.performance === "import") return lane.midiName;
  return catalog.styles.find(s => s.id === lane.performance).name;
}

export function sketchPage(state) {
  const { catalog, book, progression } = state;
  const lane = book.sketches[book.active];
  return `<div class="row page-title"><div><small>Sketchbook &nbsp; / &nbsp; 07 lanes</small><h1>Sketch</h1></div>
    <p>Click a slot to edit its chord.</p>
    <div class="row end">
      ${btn("copy", "Copy to empty")}
      ${select("progression", "Progression", numbered(catalog.progressions.map(p => p.name)), progression)}
      ${btn("load", "Load")}${btn("bank", "Progression bank")}</div></div>
    <section class="rows" aria-label="Sketch lanes">${book.sketches.slice(0, 7).map((row, i) => sketchRow(row, i, state)).join("")}</section>
    ${lane.card ? pinnedCard(lane.card, state.cards) : ""}`;
}

function pinnedCard(id, cards) {
  const card = cards.find(c => c.id === id);
  return `<div class="row pinned">${btn("card", `${esc(id)} · ${esc(card?.title ?? "Songwriting Card")} ↗`)}
    <small>${esc(card?.collection ?? "")}</small>${btn("unpin", "Unpin", 'class="end"')}</div>`;
}

export function destination(state) {
  const { book, index, catalog } = state, lane = book.sketches[book.active], item = lane.slots[index];
  const styles = catalog.styles.map(s => [s.id, s.name]);
  if (lane.midi) styles.push(["import", lane.midiName]);
  return `<section class="band destination"><div class="row">
    <small>Destination</small>${laneSelect(book)}
    ${btn("bind", "Bind", `aria-pressed="${state.bind === book.active}"`)}
    ${select("length", "Slot length", Array.from({length:16}, (_, i) => [i+1, `${(i+1)/4} bar${i === 3 ? "" : "s"}`]), item?.quarterBars ?? state.length)}
    ${btn("move-left", "‹", `aria-label="Move earlier" ${!item || !index ? "disabled" : ""}`)}
    ${btn("move-right", "›", `aria-label="Move later" ${!item || index >= lane.slots.length - 1 ? "disabled" : ""}`)}
    ${btn("rest", "Rest")}${btn("remove", "Remove", item ? "" : "disabled")}
    ${btn("save", "Save JSON", 'class="end"')}
    ${btn("clips", "Save sketch clips", `title="Download a multitrack MIDI file" ${book.sketches.some(s => s.slots.some(c => c.pitches.length)) ? "" : "disabled"}`)}
    ${btn("midi", "Save MIDI…", lane.slots.some(s => s.pitches.length) ? "" : "disabled")}
    </div>
    <div class="destination-slots"><small>${esc(lane.name)} &nbsp;/&nbsp; 08 slots</small>${cells(lane, book.active, true, index)}</div>
    <div class="row settings">
    ${btn("keys", "Keys", `aria-pressed="${!state.neck}"`)}${btn("neck", "Guitar", `aria-pressed="${state.neck}"`)}
    ${btn("perform", `Perform${lane.perform ? " ✓" : ""}`, `aria-pressed="${lane.perform}"`)}
    ${btn("performance", "Performances")}${select("performance", "Performance", styles, lane.performance)}
    ${select("speed", "Speed", [[0.5,"× ½"],[1,"× 1"],[2,"× 2"]], lane.speed)}
    ${select("swing", "Swing", [[50,"Straight"],[55,"55%"],[60,"60%"],[67,"67%"],[75,"75%"]], lane.swing)}
    ${btn("lock", "Keys lock", `aria-pressed="${state.lock}" title="Limit clicked instrument notes to this scale"`)}
    ${btn("groupVoices", "Voice grouping", `aria-pressed="${lane.groupVoices}"`)}
    <p>${state.bind >= 0 ? `Keys 1–8 play ${esc(book.sketches[state.bind].name)}` : "Select a chord above to audition. Click + to add a slot."}</p></div>
  </section>`;
}

export function keyboard(pitches) {
  const keys = [];
  let whites = 0;
  for (let key = 36; key < 84; key++) {
    const black = [1,3,6,8,10].includes(key % 12);
    const selected = pitches.includes(key);
    keys.push(btn("key", key % 12 ? "" : pitchName(key),
      `class="${black ? "black" : "white"} ${selected ? "lit" : ""}" data-key="${key}"
       aria-label="${pitchName(key)}" style="left:${100 * (whites - (black ? .3 : 0)) / 28}%"`));
    if (!black) whites++;
  }
  return `<div class="piano">${keys.join("")}</div>`;
}
