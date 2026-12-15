import { esc } from "../ui.js";
import { btn, numbered, select } from "./views.js";
import { laneName, slot } from "./book.js";

const heading = name => `<div class="row"><h2>${esc(name)}</h2>${btn("close","Back",'class="end"')}</div>`;

export function more(book) {
  return `${heading("Crest Composer")}
    <label>Sketchbook name<input maxlength="120" data-field="title" value="${esc(book.title)}"></label>
    <div class="row">${btn("open", "Open JSON…")}${btn("save", "Save JSON")}${btn("new", "New sketchbook")}</div>
    <h3>Load Parts Zoo study into this lane</h3>
    <div class="row">${btn("opening", "Misty forest · opening")}${btn("ending", "Misty forest · ending")}</div>
    <h3>Exchange</h3>
    <div class="row">${btn("import-midi", "Import MIDI performance…")}${btn("export-guitar", "Save guitar parts…")}
    <a href="../">Open Chord Builder ↗</a></div>
    <p>Open JSON accepts Composer sketchbooks and Chord Builder projects. Edits save in this browser.</p>
    <div class="row"><a href="https://github.com/crestenstclair/crest-chord-builder/tree/main/composer/browser" target="_blank" rel="noreferrer">Source & documentation ↗</a>
      <a href="../NOTICE.txt" target="_blank">Notices</a><a href="../LICENSE.txt" target="_blank">AGPLv3 · No warranty</a></div>`;
}

export function forest(ending) {
  const dm7 = slot({name:"Dm7", root:38, pitches:[38,53,57,60]});
  const bb = slot({name:"Bb", root:34, pitches:[34,53,58,62]});
  const gm7 = slot({name:"Gm7", root:31, pitches:[31,53,58,62]});
  const a7 = slot({name:"A7", root:33, pitches:[33,52,55,61]});
  const dm = slot({name:"Dm", root:38, pitches:[38,53,57,62]});
  return { name: ending ? "Misty forest · ending" : "Misty forest",
    tonic: 50, mode: 5, slots: ending ? [dm7, bb, a7, dm] : [dm7, bb, gm7, a7] };
}

export function laneTools(book) {
  const lane = book.sketches[book.active];
  const targets = numbered(book.sketches.map((s,i) => `${laneName(i)} · ${s.name}`)).filter(([i]) => i !== book.active);
  return `${heading(laneName(book.active))}
    <label>Lane name<input data-field="name" value="${esc(lane.name)}" maxlength="120"></label>
    <div class="row">${btn("rename", "Rename")}${btn("clear", "Clear lane")}</div>
    <div class="row">${select("target", "Copy destination", targets, targets[0][0])}${btn("copy-to", "Copy to destination")}</div>`;
}

export function progression(state, index) {
  const { catalog, palette } = state;
  const degrees = catalog.progressions[index].degrees;
  return degrees.map(d => slot(palette[d-1]));
}

export function bank(state) {
  const entries = state.catalog.progressions.map((p, i) => {
    const chords = progression(state, i).map(c => esc(c.name)).join(" &nbsp; ");
    return `<div class="row bank-entry"><strong>${esc(p.name)}</strong><p>${chords}</p>
      ${btn("hear-progression", "Hear", `data-value="${i}" class="end"`)}
      ${btn("load", "Load", `data-value="${i}"`)}</div>`;
  });
  return `${heading("Progression bank")}<p>Uses the current scale and chord palette.</p>${entries.join("")}`;
}

export function performances(state) {
  const lane = state.book.sketches[state.book.active];
  const styles = [...state.catalog.styles];
  if (lane.midi) styles.push({ id:"import", name:lane.midiName, family:"Imported" });
  const entries = styles.map(s =>
    btn("preview-style", `<small>${esc(s.family)}</small><strong>${esc(s.name)}</strong>`,
      `data-id="${s.id}" aria-pressed="${lane.performance === s.id}"`));
  return `${heading("Performances")}
    <div class="row"><input type="search" id="find-style" placeholder="Find a performance" aria-label="Find a performance">
    ${btn("import-midi", "Import MIDI…")}${btn("stop", "Stop", 'class="end"')}</div>
    <div class="styles">${entries.join("")}</div>
    ${btn("apply-style", `Apply to ${esc(lane.name)}`, 'class="primary"')}`;
}
