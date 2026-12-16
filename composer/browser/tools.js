import { esc } from "../ui.js";
import { btn, numbered, select } from "./views.js";
import { laneName, slot } from "./book.js";
import { icon } from "./appearance.js";

const heading = name => `<div class="row"><h2>${esc(name)}</h2>${btn("close","Back",'class="end"')}</div>`;

export function more(book) {
  return `${heading("Sketchbook")}
    <label>Sketchbook name<input maxlength="120" data-field="title" value="${esc(book.title)}"></label>
    <div class="row">${btn("open", "Open JSON…")}${btn("save", "Save JSON")}${btn("new", "New song", 'class="primary"')}${btn("gallery","Title & banner")}</div>
    <h3>Load Parts Zoo study into this lane</h3>
    <div class="row">${btn("opening", "Misty forest · opening")}${btn("ending", "Misty forest · ending")}</div>
    <h3>Exchange</h3>
    <div class="row">${btn("import-midi", "Import MIDI performance…")}${btn("export-guitar", "Save guitar parts…")}
    <a href="../">Open Chord Builder ↗</a></div>
    <p>Open JSON accepts Composer sketchbooks and Chord Builder projects. Edits save in this browser.</p>
    <div class="row"><a href="https://github.com/crestenstclair/crest-chord-builder/tree/main/composer/browser" target="_blank" rel="noreferrer">Source & documentation ↗</a>
      <a href="../NOTICE.txt" target="_blank">Notices</a><a href="../LICENSE.txt" target="_blank">AGPLv3 · No warranty</a></div>`;
}
export function exportMenu(book) {
  const audible = row => row.slots.some(slot => slot.pitches.length);
  return `${heading("Export MIDI")}<div class="row">
    ${btn("midi", "Save MIDI…", audible(book.sketches[book.active]) ? "" : "disabled")}
    ${btn("clips", "Save sketch clips", book.sketches.some(audible) ? "" : "disabled")}</div>
    <p>Save the active lane or combine all sounding lanes in a multitrack MIDI file.</p>`;
}

function viewGroup([name, glyph, entries]) {
  return `<section><h3>${icon(glyph)}${name}</h3>${entries.map(([act, label]) =>
    btn(act, `${label}${icon("chevron_right")}`, "data-route")).join("")}</section>`;
}

export function allViews() {
  const groups = [
    ["Harmony", "piano", [["sketch","Sketch"],["picker","Chord picker"],["Discover","Discover"],
      ["Voicings","Voicings"],["Substitutions","Substitutions"],["open-builder","Chord builder"]]],
    ["Compose", "graphic_eq", [["performance","Performances"],
      ["import-midi","Import performance"],["lane-settings","Lane settings"],["export","Export MIDI"]]],
    ["Guitar & session", "library_music", [["guitar","Guitar chords"],["play-guitar","Play guitar"],
      ["export-guitar","Save guitar parts…"],["more","Sketchbook files"],["open","Open JSON…"]]],
    ["Songwriting", "menu_book", [["new","New song"],["cards","Songwriting cards"],
      ["gallery","Title & banner"],["themes","Color themes"],["light","Switch light / dark"]]],
  ];
  return `${heading("All views")}<div class="view-index">${groups.map(viewGroup).join("")}</div>`;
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
