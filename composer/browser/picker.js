import { NOTES, mod12, pitchName } from "../music.js";
import { esc } from "../ui.js";
import { btn, two } from "./views.js";
import { slot } from "./book.js";

export const pageSize = 18;
const normalize = s => s.replaceAll("♭", "b").replaceAll("♯", "#").replace(/[ ()]/g, "").toLowerCase();

function inScale(chord, scale) {
  // Saved slots, transpositions and Dynamic voicings don't carry the engine's inKey flag.
  return chord.inKey ?? chord.pitches.every(n => scale[mod12(n)]);
}

function notes(chord, scale) {
  return chord.pitches.map(n => scale[mod12(n)] ? pitchName(n) :
    `<span class="foreign-note">${pitchName(n)}</span>`).join(" ");
}

export function transpose(chord, delta) {
  const root = chord.root + delta;
  const pitches = chord.pitches.map(n => n + delta);
  if ([root, ...pitches].some(n => n < 0 || n > 127)) throw new Error("Outside the MIDI note range.");
  const name = delta % 12 === 0 ? chord.name : chord.name
    .replace(/^[A-G][#b♭♯]*/, NOTES[root%12])
    .replace(/\/[A-G][#b♭♯]*$/, `/${NOTES[pitches[0]%12]}`);
  return { ...slot(chord, chord.quarterBars), name, root, pitches };
}

export function startPicker(state, source) {
  const { palette, degree, book, index, engine } = state;
  const lane = book.sketches[book.active];
  const item = lane.slots[index];
  const chord = source ?? (item?.pitches.length ? item : palette[degree]);
  const scale = engine.modeView(lane, lane.tonic).inScale;
  state.picker = { chord, source: chord, scale, group: "Variations", query: "", offset: 0 };
}

function search(state) {
  const { book, picker, engine } = state;
  const lane = book.sketches[book.active];
  const term = normalize(picker.query);
  // Include chromatic roots, even when the parent scale does not contain them.
  const roots = NOTES.map((_, pc) => engine.palette({ tonic: 48+pc, mode: 0 }, 0)[0]);
  const results = roots.flatMap(root => engine.choices(lane, root, 0));
  return results.filter(c => c.group === "Variations" && normalize(c.name).includes(term))
    .sort((a, b) => Number(normalize(b.name) === term) - Number(normalize(a.name) === term));
}

function choices(state) {
  const { book, engine, picker, palette, index } = state;
  const lane = book.sketches[book.active];
  if (picker.query) return search(state);
  if (picker.group === "Discover") return [0, 1, 2, 5].flatMap(i => engine.palette(lane, i));
  const degree = palette.findIndex(c => mod12(c.root) === mod12(picker.source.root)) + 1;
  const items = engine.choices(lane, picker.source, degree);
  const list = items.filter(c => c.group === picker.group);
  if (picker.group === "Voicings") {
    const previous = lane.slots.slice(0, index).findLast(c => c.pitches.length);
    list.unshift({ ...engine.dynamic(picker.source, previous?.pitches ?? []), label: "Dynamic", group: "Voicings" });
  }
  return list;
}

function option(chord, i, scale) {
  const fits = inScale(chord, scale);
  const label = chord.group && chord.group !== "Variations" ? `${esc(chord.label)} · ` : "";
  return btn("choice", `<strong>${esc(chord.name)}</strong><small>${notes(chord, scale)}</small>
    <small>${label}<span>${fits ? "In scale" : "Outside scale"}</span></small>`,
    `data-choice="${i}" class="cell used${fits ? "" : " outside"}"`);
}

export function pickerResults(state) {
  const { picker } = state;
  // Group the full list before paging, preserving the existing rank within each group.
  const all = choices(state).sort((a, b) => Number(inScale(b, picker.scale)) - Number(inScale(a, picker.scale)));
  picker.list = all.slice(picker.offset, picker.offset + pageSize);
  const pages = Math.ceil(all.length/pageSize);
  const buttons = picker.list.map((chord, i) => option(chord, i, picker.scale)).join("");
  return `<div class="row">
      ${["Discover", "Variations", "Voicings", "Substitutions"].map(group =>
        btn("group", group, `data-group="${group}" aria-pressed="${!picker.query && group === picker.group}"`)).join("")}
      ${pages > 1 ? btn("choice-page", `Page ${1 + picker.offset/pageSize} / ${pages} &nbsp; ›`, `class="end" data-pages="${pages}"`) : ""}
    </div>
    <div class="choices">${buttons || "<p>No matches. Try a chord symbol like Am9.</p>"}</div>`;
}

export function selected(state) {
  const { book, picker, index } = state;
  const { chord, scale } = picker;
  const exists = book.sketches[book.active].slots[index];
  return `<small>Selected</small><b>${esc(chord.name)} &nbsp; / &nbsp; ${notes(chord, scale)}</b>
    ${inScale(chord, scale) ? "" : '<small class="outside">Outside scale</small>'}
    ${btn("preview", "Hear", 'class="end"')}
    ${btn("transpose", "Oct −", 'data-shift="-12"')}${btn("transpose", "Oct +", 'data-shift="12"')}
    ${btn("transpose", "Semi −", 'data-shift="-1"')}${btn("transpose", "Semi +", 'data-shift="1"')}
    ${btn("commit", `${exists ? "Replace" : "Add to"} slot ${index+1}`, 'class="primary"')}`;
}

export function pickerPage(state) {
  const { book, index, picker } = state;
  return `<div class="row page-title"><div><small>Sketch &nbsp; / &nbsp; ${esc(book.sketches[book.active].name)} &nbsp; / &nbsp; slot ${two(index+1)}</small>
    <h1>Chord picker</h1></div>${btn("builder", "Chord builder")}
    <input id="search-chord" class="end" type="search" aria-label="Find any chord" placeholder="Find any chord" value="${esc(picker.query)}">
    ${btn("back", "Back")}</div>
    <div id="picker-results">${pickerResults(state)}</div>
    <div id="selected" class="row panel">${selected(state)}</div>`;
}
