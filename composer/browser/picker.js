import { NOTES, chordInterval, diatonicName, mod12, pitchName } from "../music.js";
import { esc } from "../ui.js";
import { btn, two } from "./views.js";
import { slot } from "./book.js";

export const pageSize = 18;
const normalize = s => s.replaceAll("♭", "b").replaceAll("♯", "#").replace(/[ ()]/g, "").toLowerCase();
const slashBass = /\/([A-G][#b♭♯]*)$/;

function inScale(chord, scale) {
  // Saved slots, transpositions and Dynamic voicings don't carry the engine's inKey flag.
  return chord.inKey ?? chord.pitches.every(n => scale[mod12(n)]);
}

function notes(chord, scale) {
  const bass = chord.name.match(slashBass)?.[1];
  return chord.pitches.map((n, i) => {
    const pitch = i === 0 && bass ? bass + (Math.floor(n / 12) - 1) : pitchName(n);
    return scale[mod12(n)] ? pitch : `<span class="foreign-note">${pitch}</span>`;
  }).join(" ");
}

// Keep the written symbol (including qualities like 6/9). Only the slash bass changes.
export function withBass(chord) {
  const { name, root, pitches } = chord;
  const bass = pitches[0];
  if (mod12(bass) === mod12(root) || slashBass.test(name)) return chord;
  const intervals = pitches.map(n => mod12(n - root));
  const degree = Number(chordInterval({ root, intervals }, bass).at(-1)) - 1;
  const letter = /^[A-G]/.test(name) ? name[0] : NOTES[mod12(root)][0];
  // Composer's native voicing engine recognizes ASCII accidentals in slash basses.
  const spelling = diatonicName(letter, degree, bass).replaceAll("♯", "#").replaceAll("♭", "b");
  return { ...chord, name: `${name}/${spelling}` };
}

export function invert(chord, direction) {
  const { pitches, name } = chord;
  const low = pitches[0], high = pitches.at(-1);
  if (pitches.every(n => mod12(n) === mod12(low))) throw new Error("An inversion needs two distinct notes.");
  // Keep the original span while auditioning so opposite steps undo even a wide bass gap.
  const span = chord.inversionSpan ?? 12 * (1 + Math.floor((high - low) / 12));
  const rotated = direction > 0
    ? [...pitches.slice(1), low + span]
    : [high - span, ...pitches.slice(0, -1)];
  if (rotated[0] < 0 || rotated.at(-1) > 127) throw new Error("Outside the MIDI note range.");
  return withBass({ ...slot(chord, chord.quarterBars), name: name.replace(slashBass, ""),
    pitches: rotated, inversionSpan: span });
}

export function transpose(chord, delta) {
  const root = chord.root + delta;
  const pitches = chord.pitches.map(n => n + delta);
  if ([root, ...pitches].some(n => n < 0 || n > 127)) throw new Error("Outside the MIDI note range.");
  const name = delta % 12 === 0 ? chord.name : chord.name
    .replace(/^[A-G][#b♭♯]*/, NOTES[root%12]).replace(slashBass, "");
  const shifted = { ...slot(chord, chord.quarterBars), name, root, pitches };
  if (chord.inversionSpan) shifted.inversionSpan = chord.inversionSpan;
  return withBass(shifted);
}

export function startPicker(state, source) {
  const { palette, degree, book, index, engine } = state;
  const lane = book.sketches[book.active];
  const item = lane.slots[index];
  const chord = withBass(source ?? (item?.pitches.length ? item : palette[degree]));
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
  picker.list = all.slice(picker.offset, picker.offset + pageSize).map(withBass);
  const pages = Math.ceil(all.length/pageSize);
  const buttons = picker.list.map((chord, i) => option(chord, i, picker.scale)).join("");
  return `<div class="row">
      ${["Discover", "Variations", "Voicings", "Substitutions"].map(group =>
        btn("group", group, `data-group="${group}" aria-pressed="${!picker.query && group === picker.group}"`)).join("")}
      ${pages > 1 ? btn("choice-page", `Page ${1 + picker.offset/pageSize} / ${pages} &nbsp; ›`, `class="end" data-pages="${pages}"`) : ""}
    </div>
    <div class="choices">${buttons || "<p>No matches. Try a chord symbol like Am9.</p>"}</div>`;
}

export function selected({ picker: { chord, scale } }) {
  return `<small>Selected</small><b>${esc(chord.name)} &nbsp; · &nbsp; ${notes(chord, scale)}</b>
    ${inScale(chord, scale) ? "" : '<small class="outside">Outside scale</small>'}`;
}

function pickerControls(state) {
  const { book, index } = state;
  const exists = book.sketches[book.active].slots[index];
  return `<div id="selection" class="row" aria-live="polite">${selected(state)}</div>
    ${btn("preview", "Hear", 'class="end"')}
    <div class="row" role="group" aria-label="Octave">
      ${btn("transpose", "Oct −", 'data-shift="-12"')}${btn("transpose", "Oct +", 'data-shift="12"')}</div>
    <div class="row" role="group" aria-label="Semitone">
      ${btn("transpose", "Semi −", 'data-shift="-1"')}${btn("transpose", "Semi +", 'data-shift="1"')}</div>
    <div class="row" role="group" aria-label="Inversion">
      ${btn("invert", "Inv −", 'data-direction="-1" title="Inversion down: move the highest note below the bass"')}
      ${btn("invert", "Inv +", 'data-direction="1" title="Inversion up: move the bass above the highest note"')}</div>
    ${btn("commit", `${exists ? "Replace" : "Add to"} slot ${index+1}`, 'class="primary"')}`;
}

export function pickerPage(state) {
  const { book, index, picker } = state;
  return `<div class="row page-title picker-title">
    <div class="slot-modes" role="group" aria-label="Slot editor">
      <button aria-pressed="true" disabled>Chord picker</button>${btn("builder", "Chord builder", 'aria-pressed="false"')}
    </div>
    <small>${esc(book.sketches[book.active].name)} &nbsp; / &nbsp; slot ${two(index+1)}</small>
    <input id="search-chord" class="end" type="search" aria-label="Find any chord" placeholder="Find any chord" value="${esc(picker.query)}">
    ${btn("back", "Back to Sketch")}</div>
    <div id="picker-results">${pickerResults(state)}</div>
    <div id="selected" class="row panel">${pickerControls(state)}</div>`;
}
