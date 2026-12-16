import { esc, options } from "../ui.js";
import { NOTES, SCALES, scaleChords, pitchName } from "../music.js";
import { audible, hasContent, laneName, meters, modes, slotCount } from "./book.js";
import { appearance, icon, panorama } from "./appearance.js";

export const select = (field, label, entries, value) =>
  `<select data-field="${field}" aria-label="${label}" title="${label}">${options(entries, value)}</select>`;
export const btn = (action, title, attrs = "") => `<button data-act="${action}" ${attrs}>${title}</button>`;
export const two = n => String(n).padStart(2, "0");
export const numbered = entries => entries.map((name, i) => [i, name]);
export const laneSelect = book => select("lane", "Destination", numbered(book.sketches.map((lane, i) =>
  lane.name === laneName(i) ? lane.name : `${laneName(i)} · ${lane.name}`)), book.active);
const pageNames = { sketch: "Sketch", guitar: "Guitar Chords", play: "Play Guitar", cards: "Songwriting Cards" };
const pageIcons = { sketch:"grid_view", guitar:"library_music", play:"music_note", cards:"style" };

export function header({ book, page, history, picker }) {
  const view = appearance(book.appearance);
  const lane = book.sketches[book.active];
  const compact = picker || page !== "sketch";
  const tabs = Object.entries(pageNames).map(([key, name]) =>
    `<a href="#${key}" aria-label="${name}" ${page === key ? 'aria-current="page"' : ""}>
      ${icon(pageIcons[key])}${key === "cards" ? "Cards" : name}</a>`).join("");
  return `<header class="row global">
    ${btn("more", "crest <span>composer</span>", 'class="brandmark" aria-label="More…" title="Sketchbook & files"')}
    <nav aria-label="Composer">${tabs}${btn("views", icon("apps")+"Views")}</nav>
    <div class="row end global-actions">
      ${btn("new", icon("add")+"New song", 'class="quick-new"')}
      ${btn("undo", icon("undo"), `aria-label="Undo edit" title="Undo edit" ${history.length ? "" : "disabled"}`)}
      ${btn("save", icon("save"), 'title="Save JSON" aria-label="Save JSON"')}
      ${btn("export", icon("file_download")+"Export MIDI"+icon("expand_more"), 'class="primary"')}
    </div>
  </header>
  <section class="session ${compact ? "compact" : ""}">
    <div class="identity">
      <div class="row"><span class="song-title ${book.title.length > 12 ? "long" : ""}" title="${esc(book.title)}">${esc(book.title)}</span>
        ${btn("song", icon("edit"), 'aria-label="Edit song" title="Edit song" aria-haspopup="dialog"')}</div>
      <small>${esc(lane.name)} &nbsp; / &nbsp; ${NOTES[lane.tonic % 12]} ${SCALES[modes[lane.mode]].name}</small>
    </div>
    <div class="artwork">${panorama(view)}</div>
    <div class="row transport">
      <label>Tempo<input aria-label="BPM" type="number" data-field="bpm" value="${book.bpm}" min="20" max="400"></label>
      <label>Meter${select("meter", "Meter", meters, book.meter)}</label>
      ${btn("stop", icon("stop"), 'aria-label="Stop" title="Stop"')}
      ${btn("play", icon("play_arrow"), `aria-label="Play sketch" title="Play sketch" class="primary" ${hasContent(lane) ? "" : "disabled"}`)}
    </div>
  </section>`;
}

export function scaleBar({ book, catalog, palette, recipe, degree }) {
  const lane = book.sketches[book.active];
  const root = lane.tonic % 12, mode = SCALES[modes[lane.mode]];
  const romans = scaleChords(root, mode, recipe === 1 ? 4 : 3);
  const recipes = numbered(catalog.recipes).filter(([, title]) => title);
  recipes[0][1] = "Triads";
  recipes[1][1] = "7ths";
  return `<section class="scale-band band" aria-label="Chord pads">
    <div class="degrees">${palette.map((chord, i) => btn("degree",
      `<strong>${esc(chord.name)}</strong><small>${esc(romans[i].roman)}${chord.inKey ? "" : " •"}</small>`,
      `data-degree="${i}" aria-pressed="${degree === i}" title="Hear ${esc(chord.name)}"`)).join("")}</div>
    <div class="row">${select("recipe", "Chord palette", recipes, recipe)}
      ${select("octave", "Scale octave", [[2,"Oct 2"],[3,"Oct 3"],[4,"Oct 4"]], Math.floor(lane.tonic / 12) - 1)}</div>
  </section>`;
}

function sketchTile(button, item, lane, index, position) {
  const target = `data-lane="${index}" data-position="${position}"`;
  const label = `${esc(item.name)} in ${esc(lane.name)}, slot ${position + 1}`;
  return `<div class="sketch-tile">${button}
    ${btn("edit-slot", icon("edit"), `${target} title="Edit ${label}" aria-label="Edit ${label}"`)}
    ${btn("remove-slot", icon("close"), `${target} title="Remove ${label}" aria-label="Remove ${label}"`)}
  </div>`;
}

function cells(lane, index, active, position, grid = false) {
  return Array.from({ length: slotCount }, (_, i) => {
    const item = lane.slots[i];
    const preview = grid && item;
    const size = item?.quarterBars / 4;
    const notes = item?.pitches.slice(0,6).map(n => `<i style="margin-left:${n % 12}px"></i>`).join("");
    const button = btn(preview ? "preview-slot" : "slot", item
      ? `<strong>${esc(item.name)}</strong><small>${size} ${size === 1 ? "bar" : "bars"}</small><span class="voicing">${notes}</span>`
      : `<strong>${i === lane.slots.length ? "+" : "·"}</strong>`,
    `class="cell ${item ? "used" : ""}" data-lane="${index}" data-slot="${i}"
      ${preview ? `title="${item.pitches.length ? `Preview ${esc(item.name)}` : "Rest"}"` : ""}
      aria-label="${esc(lane.name)}, slot ${i+1}: ${esc(item?.name || "Add chord")}" aria-pressed="${active && i === position}"`);
    return preview ? sketchTile(button, item, lane, index, i) : button;
  }).join("");
}

function sketchRow(lane, i, state) {
  const active = state.book.active === i;
  return `<div class="sketch-row ${active ? "active" : ""} ${hasContent(lane) ? "occupied" : ""}">
    <div class="lane-head">
      ${btn("lane", `<small>${two(i+1)}</small>${esc(lane.name)}`, `class="lane-title" data-lane="${i}"`)}
      <div>${btn("shift", "−", `data-lane="${i}" data-shift="-12" aria-label="Octave down"`)}${btn("shift", "+", `data-lane="${i}" data-shift="12" aria-label="Octave up"`)}</div>
      ${btn("performance", `${icon("graphic_eq")}${esc(styleName(lane, state.catalog))}`, `class="style-name" data-lane="${i}" aria-haspopup="dialog" title="Choose a performance for ${esc(lane.name)}"`)}
      ${btn("play", icon("play_arrow"), `aria-label="Play ${esc(lane.name)}" data-lane="${i}" ${hasContent(lane) ? "" : "disabled"}`)}
    </div>
    ${cells(lane, i, active, state.index, true)}
    <div class="row">
      ${btn("bind", "Bind", `data-lane="${i}" aria-pressed="${state.bind === i}" title="Play with keys 1–8"`)}
      ${btn("lane-settings", "…", `data-lane="${i}" aria-label="Edit ${esc(lane.name)}"`)}
    </div>
  </div>`;
}

function styleName(lane, catalog) {
  if (!lane.perform) return "Block chords";
  return assignedStyle(lane, catalog);
}

function assignedStyle(lane, catalog) {
  if (lane.performance === "import") return lane.midiName;
  return catalog.styles.find(s => s.id === lane.performance).name;
}

export function sketchPage(state) {
  const { book } = state;
  const lane = book.sketches[book.active];
  const columns = Array.from({length:slotCount}, (_, i) => `<small>${two(i+1)}<span>${"▪ ".repeat(book.meter)}</span></small>`).join("");
  return `<div class="row page-title sketch-title"><h1>Sketch</h1><small>07 lanes</small>
    ${btn("copy", icon("content_copy")+"Copy to empty", 'class="end"')}</div>
    <section class="rows" aria-label="Sketch lanes"><div class="ruler"><small>Lane</small>${columns}<small>MIDI</small></div>
      ${book.sketches.slice(0, 7).map((row, i) => sketchRow(row, i, state)).join("")}</section>
    ${lane.card ? pinnedCard(lane.card, state.cards) : ""}`;
}

function pinnedCard(id, cards) {
  const card = cards.find(c => c.id === id);
  return `<div class="row pinned">${btn("card", `${esc(id)} · ${esc(card?.title ?? "Songwriting Card")} ↗`)}
    <small>${esc(card?.collection ?? "")}</small>${btn("unpin", "Unpin", 'class="end"')}</div>`;
}

export function destination(state) {
  const { book, index, catalog } = state, lane = book.sketches[book.active], item = lane.slots[index];
  const style = assignedStyle(lane, catalog);
  const showSlots = book.active === 7 || state.picker || state.page === "guitar";
  return `<section class="band destination">
    ${showSlots ? `<div class="destination-slots"><small>${esc(lane.name)} &nbsp;/&nbsp; 08 slots</small>${cells(lane, book.active, true, index)}</div>` : ""}
    <div class="settings">
      <div class="row slot-controls">
        <div class="focus-slot">${laneSelect(book)}<strong title="${item?.pitches.map(n => pitchName(n)).join(" ") ?? ""}">${esc(item?.name ?? "Empty")}</strong></div>
        ${book.active === 7 ? btn("bind", "Bind", `aria-pressed="${state.bind === book.active}"`) : ""}
        ${select("length", "Slot length", Array.from({length:16}, (_, i) => [i+1, `${(i+1)/4} bar${i === 3 ? "" : "s"}`]), item?.quarterBars ?? state.length)}
        ${btn("move-left", icon("chevron_left"), `aria-label="Move earlier" ${!item || !index ? "disabled" : ""}`)}
        ${btn("move-right", icon("chevron_right"), `aria-label="Move later" ${!item || index >= lane.slots.length - 1 ? "disabled" : ""}`)}
        ${btn("rest", "Rest")}${btn("remove", icon("delete_outline"), `aria-label="Remove" title="Remove" ${item ? "" : "disabled"}`)}
      </div>
      <div class="row performance-controls">
        ${btn("performance", `${icon("graphic_eq")}Perform<span>${esc(style)}</span>`, `aria-haspopup="dialog" title="Choose performance: ${esc(style)}"`)}
        ${btn("perform", icon("power_settings_new"), `aria-pressed="${lane.perform}" aria-label="Enable performance" title="Toggle performance"`)}
        ${select("speed", "Speed", [[0.5,"× ½"],[1,"× 1"],[2,"× 2"]], lane.speed)}
        ${select("swing", "Swing", [[50,"Straight"],[55,"55%"],[60,"60%"],[67,"67%"],[75,"75%"]], lane.swing)}
      </div>
      <div class="row instrument-controls">
        ${btn("keys", icon("piano")+"Keys", `aria-pressed="${!state.neck}"`)}${btn("neck", "Guitar", `aria-pressed="${state.neck}"`)}
        ${btn("lock", icon(state.lock ? "lock" : "lock_open"), `aria-label="Keys lock" aria-pressed="${state.lock}" title="Limit clicked instrument notes to this scale"`)}
        ${btn("groupVoices", icon("account_tree"), `aria-label="Voice grouping" title="Voice grouping" aria-pressed="${lane.groupVoices}"`)}
      </div>
      ${btn("midi", icon("file_download")+"Save MIDI…", audible(lane) ? "" : "disabled")}
    </div>
  </section>`;
}

export function statusBar(state) {
  const hint = state.bind >= 0 ? `Keys 1–8 play ${esc(state.book.sketches[state.bind].name)}`
    : state.picker ? "Double-click a chord to keep it. Escape returns to Sketch."
    : state.page === "play" ? "Use the arrow keys to follow your sheets."
    : state.page === "guitar" ? "Click a string to pin a note. Choose a grip to see other fingerings."
    : "Click a chord to preview   /   Pencil to edit   /   + to add";
  return `<footer class="terminal-status row"><b>&gt;_</b> ${hint}<span class="end">[SPACE] Play sketch</span>
    <span>${state.book.bpm} BPM &nbsp; / &nbsp; ${meters.find(([id]) => id === state.book.meter)[1]}</span></footer>`;
}

export function keyboard(pitches) {
  const keys = [];
  let whites = 0;
  for (let key = 36; key < 84; key++) {
    const black = [1,3,6,8,10].includes(key % 12);
    const selected = pitches.includes(key);
    keys.push(btn("key", key % 12 && !selected ? "" : pitchName(key),
      `class="${black ? "black" : "white"} ${selected ? "lit" : ""}" data-key="${key}"
       aria-label="${pitchName(key)}" style="left:${100 * (whites - (black ? .3 : 0)) / 28}%"`));
    if (!black) whites++;
  }
  return `<div class="piano">${keys.join("")}</div>`;
}
