import { INTERVALS, NOTES, SCALES, mod12, pitchName, soundingNotes } from "../music.js";
import { esc } from "../ui.js";
import { emptyGrip, modes, rest, slot, slotCount, tuning } from "./book.js";
import { btn, two } from "./views.js";

const hasNotes = grip => grip?.some(f => f >= 0);
const frets = grip => grip.map(f => f < 0 ? "×" : f).join("  ");
const scaleName = lane => `${NOTES[lane.tonic % 12]} ${SCALES[modes[lane.mode]].name}`;
const range = (length, first = 0) => Array.from({ length }, (_, i) => i + first);
const musical = label => label.replaceAll("b", "♭").replaceAll("#", "♯");
const gripCache = new WeakMap();

function suggestions(engine, item) {
  if (!item?.pitches.length) return [];
  if (!gripCache.has(item)) gripCache.set(item, engine.grips(item, null));
  return gripCache.get(item);
}

export function assigned(engine, item) {
  return item?.grip ?? suggestions(engine, item)[0];
}

export function workshop({ book, index, engine, pins, match }) {
  const lane = book.sketches[book.active];
  const item = lane.slots[index];
  const written = !!item?.pitches.length;
  const drawing = hasNotes(pins);
  const basis = written ? item : drawing ? engine.describe(pins, rest()) : null;
  const matches = drawing ? engine.grips(basis, pins) : suggestions(engine, item);
  const saved = assigned(engine, item);
  const grip = (match !== null ? matches[match] : pins ?? saved) ?? emptyGrip();
  const played = hasNotes(grip) ? engine.describe(grip, basis ?? rest()) : null;
  return { lane, item, written, drawing, matches, grip, played, saved };
}

export function saveGrip(state, drawn) {
  const { written, item, grip } = workshop(state);
  const chosen = drawn ? state.pins : grip;
  if (!hasNotes(chosen)) throw new Error("Select a fingering first.");
  const harmony = written ? item : slot(state.engine.describe(chosen, rest()), item?.quarterBars ?? state.length);
  return { ...harmony, grip: chosen.slice() };
}

function stringRow(string, context) {
  const { view, grip, pins, root, labels, numbers, editable } = context;
  const open = tuning[string];
  const cells = numbers.map(f => {
    const midi = open + f, pc = midi % 12;
    const active = grip?.[string] === f;
    const cls = active ? (pins && pins[string] !== f ? "suggested" : "sounding")
      : pc === mod12(root) ? "root" : view.inScale[pc] ? "inside" : "outside";
    return btn(editable ? "pin-fret" : "key", `<span>${musical(view[labels][pc])}</span>`,
      `class="${cls}" aria-label="String ${6-string}, fret ${f}, ${pitchName(midi)}" data-key="${midi}" data-string="${string}" data-fret="${f}"`);
  });
  return `<small>${NOTES[open % 12]}</small>${cells.join("")}`;
}

export function neck(state, root, grip, editable = false) {
  const { engine, book, labels, page, pins, upper } = state;
  const view = engine.modeView(book.sketches[book.active], root);
  const numbers = page === "play" ? range(25) : range(13, upper ? 12 : 0);
  const context = { view, grip, pins: editable ? pins : null, root, labels, numbers, editable };
  return `<div class="neck-scroll"><div class="neck-map" style="--frets:${numbers.length}">
    ${[5,4,3,2,1,0].map(s => stringRow(s, context)).join("")}
    <span></span>${numbers.map(n => `<small>${n}</small>`).join("")}
  </div></div>`;
}

function diagram(grip, root, labels) {
  const stopped = grip.filter(f => f > 0);
  const first = stopped.length ? Math.min(...stopped) : 1;
  const span = Math.max(4, Math.max(...grip) - first + 1);
  if (span > 7) return `<code>${frets(grip)}</code>`;
  const height = 102 / span;
  const horizontal = range(span + 1).map(i => `<path d="M30 ${22+i*height}h115"/>${
    i < span ? `<text x="11" y="${26+(i+.5)*height}">${first+i}</text>` : ""}`);
  const strings = grip.map((f, i) => {
    const x = 30 + i*23;
    const marker = f <= 0 ? `<text x="${x}" y="15">${f < 0 ? "×" : "○"}</text>` :
      `<circle cx="${x}" cy="${22+(f-first+.5)*height}" r="${Math.min(8,height*.43)}"/>`;
    const pc = (tuning[i] + f) % 12;
    const label = labels === "notes" ? NOTES[pc] : INTERVALS[mod12(pc-root)];
    return `<path d="M${x} 22v102"/>${marker}${f >= 0 ? `<text class="tone-label" x="${x}" y="140">${label}</text>` : ""}`;
  });
  return `<svg class="diagram" viewBox="0 0 164 149" role="img" aria-label="${frets(grip)}">
    ${horizontal.join("")}${strings.join("")}</svg>`;
}

function chordBox(state, lane, i) {
  const item = state.book.sketches[lane].slots[i];
  const grip = assigned(state.engine, item);
  const played = grip ? state.engine.describe(grip, item) : null;
  const status = !item ? "Empty" : !item.pitches.length ? "Rest" : item.grip ? "Saved" : "Auto";
  const fallback = !item ? "+" : item.pitches.length ? "Draw a grip" : `${item.quarterBars / 4} bar`;
  const active = state.book.active === lane && state.index === i;
  return btn("sheet-slot", `<small class="row">${two(i+1)} <span class="end">${status}</span></small>
    <strong>${esc(played?.name ?? item?.name ?? "Empty")}</strong>
    ${grip ? diagram(grip, played.root, state.labels) : `<span class="fallback">${fallback}</span>`}`,
    `class="chart" data-lane="${lane}" data-slot="${i}" aria-pressed="${active}"`);
}

function sheet(state, i) {
  const lane = state.book.sketches[i];
  const practice = state.page === "play";
  const count = practice ? lane.slots.length : slotCount;
  if (!count) return "";
  return `<section class="chord-sheet"><div class="row"><h2>${esc(lane.name)}${practice ? "" : " · Chord sheet"}</h2>
    <small class="end">${two(count)} slots &nbsp; / &nbsp; ${practice ? scaleName(lane) : "Select a box to edit"}</small></div>
    <div class="charts" style="--columns:${Math.max(4,count)}">${range(count).map(n => chordBox(state, i, n)).join("")}</div>
    </section>`;
}

function gripPanel(state, work) {
  const { pins, match, index, labels } = state;
  const { matches, played, written, grip, item, drawing } = work;
  const off = matches.length ? "" : "disabled";
  const dirty = pins !== null || match !== null;
  return `<div class="panel grip-panel">
    <small>Slot ${two(index+1)} &nbsp; / &nbsp; ${dirty ? "Preview" : item?.grip ? "Saved" : "Auto"}</small>
    <div class="grip-preview"><div><h2>${esc(played?.name ?? item?.name ?? "Empty")}</h2>
      <code>${frets(grip)}</code></div>${played ? diagram(grip, played.root, labels) : "<p>Click frets to draw a grip.</p>"}</div>
    <div class="row">
      ${btn("prev-grip", "‹", `aria-label="Previous grip" ${off}`)}
      ${btn("grips", matches.length ? `Choose from ${matches.length}…` : "No matches", `class="primary" ${off}`)}
      ${btn("next-grip", "›", `aria-label="Next grip" ${off}`)}
    </div><div class="row">
      ${btn("clear-grip", "Clear")}${btn("revert-grip", "Revert", dirty ? "" : "disabled")}
      ${btn("hear-grip", "Hear grip", played ? "" : "disabled")}
      ${btn("save-grip", written ? (drawing ? "Save match" : "Save grip") : (match !== null ? "Add match" : "Add chord"),
        `class="primary" ${played && (!drawing || match !== null || !written) ? "" : "disabled"}`)}
      ${drawing && (written || match !== null) ? btn("drawn", written ? "Save drawn" : "Add drawn") : ""}
    </div></div>`;
}

export function gallery(state, offset) {
  const { matches, played, item } = workshop(state);
  const root = played?.root ?? item.root;
  const items = matches.slice(offset, offset+8).map((grip, i) =>
    btn("choose-grip", `${diagram(grip, root, state.labels)}<code>${frets(grip)}</code>`, `class="chart" data-match="${i+offset}"`));
  return `<div class="row"><h2>Choose a grip</h2><small>${offset+1}–${offset+items.length} / ${matches.length}</small>
    ${btn("grip-page", "Previous", `class="end" data-offset="${offset-8}" ${offset ? "" : "disabled"}`)}
    ${btn("grip-page", "Next", `data-offset="${offset+8}" ${offset+8 < matches.length ? "" : "disabled"}`)}
    ${btn("close", "Back")}</div><div class="charts gallery">${items.join("")}</div>`;
}

export function guitarPage(state) {
  const { book, engine, index, page, labels, upper } = state;
  const practice = page === "play";
  const work = workshop(state);
  const { lane, item, grip, played } = work;
  const root = state.exploreRoot ?? (item?.pitches.length ? item.root : played?.root ?? lane.tonic);
  const view = engine.modeView(lane, root);
  const content = practice ? book.sketches.map((_, i) => sheet(state, i)).join("") : sheet(state, book.active);
  const actions = practice
    ? btn("previous", "Previous", content ? "" : "disabled") + btn("next", "Next", `class="primary" ${content ? "" : "disabled"}`)
    : btn("print", "Save sheet PDF…");
  return `<div class="row page-title"><div><small>${practice ? "Practice &nbsp; / &nbsp; Chord sheets" : `Fingering workshop &nbsp; / &nbsp; ${esc(lane.name)}`}</small>
    <h1>${practice ? "Play Guitar" : "Guitar Chords"}</h1></div>
    <p>${esc(lane.name)} &nbsp; / &nbsp; ${two(index+1)} · ${esc(item?.name ?? "Empty")}</p>
    <div class="row end">${btn("notes", "Note names", `aria-pressed="${labels === "notes"}"`)}
      ${btn("intervals", "Intervals", `aria-pressed="${labels === "intervals"}"`)}${actions}</div></div>
    <div class="${practice ? "practice" : "workshop"}">
      <div class="panel neck-panel"><div class="row"><h3>${scaleName(lane)} · ${view.notes[root%12]} ${view.name || "outside key"}</h3>
      ${practice ? '<small class="end">Frets 00–24 &nbsp; / &nbsp; Standard E A D G B E</small>' :
        btn("frets", upper ? "Frets 12–24" : "Frets 0–12", 'class="end"')}</div>
      ${neck(state, root, grip, !practice)}
      ${practice ? "" : "<small>Filled &nbsp; / &nbsp; sounding notes &nbsp; &nbsp; · &nbsp; Click a fret to pin</small>"}
      </div>${practice ? "" : gripPanel(state, work)}
    </div>
    ${content || `<div class="panel empty"><h2>No chords yet</h2><p>Load a progression or add a chord in Sketch to start a sheet.</p><a href="#sketch">Open Sketch →</a></div>`}`;
}

export function hearGrip(grip, audition) {
  if (hasNotes(grip)) audition(soundingNotes(tuning, grip), true);
}
