import createEngine from "./crest-engine.js";
import { SCALES, scaleNotes } from "../music.js";
import { downloadJSON } from "../ui.js";
import { openChordEditor } from "../editor.js";
import { mountCards } from "./cards.js";
import {
  audible, builderChord, emptyGrip, fromBuilderChord, guitarProject, hasContent, laneName, modes, newBook,
  putSlot, readBook, rest, slot, storageKey, tuning,
} from "./book.js";
import { audition, play, playSlot, stop } from "./player.js";
import { destination, header, keyboard, scaleBar, sketchPage, statusBar } from "./views.js";
import { appearance, paintTheme } from "./appearance.js";
import { songDialog } from "./song.js";
import { invert, pageSize, pickerPage, pickerResults, selected, startPicker, transpose, withBass } from "./picker.js";
import { assigned, gallery, guitarPage, hearGrip, neck, saveGrip, workshop } from "./guitar.js";
import { allViews, exportMenu, forest, laneTools, more } from "./tools.js";
import { openPerformances } from "./performances.js";
import { readMidi } from "./performance-bank.js";

const $ = selector => document.querySelector(selector);
const studio = $("#studio"), tools = $("#tools"), cardsPanel = $("#cards-panel");
const state = {
  book: newBook(), history: [], cards: [], page: "sketch", index: 0, length: 4,
  bind: -1, neck: false, lock: false, recipe: 0, degree: 0, picker: null, sketchPads: false,
  labels: "intervals", upper: false, pins: null, match: null, exploreRoot: null,
};
const lane = () => state.book.sketches[state.book.active];
const item = () => lane().slots[state.index];
const chosen = () => state.picker?.chord ?? item();
let toastTimer, library, pendingCard;

function notify(message) {
  clearTimeout(toastTimer);
  $("#toast").textContent = message;
  $("#toast").classList.add("visible");
  toastTimer = setTimeout(() => $("#toast").classList.remove("visible"), 4200);
}

function parse(text) {
  return readBook(text, state.engine, state.catalog.styles);
}

function persist() {
  try {
    localStorage.setItem(storageKey, JSON.stringify(state.book));
  } catch {
    notify("Browser storage is full or disabled. Save JSON to keep your work.");
  }
}

function resetPreview() {
  state.picker = state.pins = state.match = state.exploreRoot = null;
}

function target(index, position = 0) {
  resetPreview();
  state.book.active = index;
  state.index = position;
  state.degree = Math.max(0, state.engine.palette(lane(), 0)
    .findIndex(chord => chord.root % 12 === item()?.root % 12));
}

function remember(book, bind) {
  if (state.history.length === 40) state.history.shift();
  state.history.push({ book, bind });
}

function edit(change, { keepDraft = false } = {}) {
  const before = structuredClone(state.book);
  const beforeBind = state.bind;
  try {
    change(lane());
  } catch (error) {
    state.book = before;
    throw error;
  }
  remember(before, state.bind === beforeBind ? undefined : beforeBind);
  if (!keepDraft) resetPreview();
  stop();
  persist();
  draw();
}

function undo() {
  if (!state.history.length) return;
  stop();
  const previous = state.history.pop();
  state.book = previous.book;
  if (previous.bind !== undefined) state.bind = previous.bind;
  target(state.book.active);
  persist();
  draw();
}

function renderContent() {
  if (state.page === "cards") return "";
  if (state.page === "play") return guitarPage(state);
  state.palette = state.engine.palette(lane(), state.recipe).map(withBass);
  const content = state.picker ? pickerPage(state) : state.page === "sketch" ? sketchPage(state) : guitarPage(state);
  const chord = chosen();
  const instrument = state.neck ?
    neck(state, chord?.root ?? lane().tonic, assigned(state.engine, chord)) : keyboard(chord?.pitches ?? []);
  const pads = state.picker || state.page === "guitar" || state.sketchPads;
  return `${pads ? scaleBar(state) : ""}${content}${destination(state)}<div id="instrument">${instrument}</div>`;
}

function draw() {
  const scroll = $(".rows")?.scrollLeft ?? 0;
  const neckScroll = $(".neck-panel .neck-scroll")?.scrollLeft ?? 0;
  paintTheme(document.documentElement, appearance(state.book.appearance));
  studio.innerHTML = `<div id="chrome">${header(state)}</div>` + renderContent() + (state.page === "cards" ? "" : statusBar(state));
  if ($(".rows")) $(".rows").scrollLeft = scroll;
  if ($(".neck-panel .neck-scroll")) $(".neck-panel .neck-scroll").scrollLeft = neckScroll;
  cardsPanel.hidden = state.page !== "cards";
  if (!cardsPanel.hidden && library) {
    library.show(pendingCard);
    pendingCard = undefined;
  }
}

function navigate() {
  stop();
  library?.stopAudio();
  if (tools.open) tools.close();
  if ($("#song").open) $("#song").close();
  if ($("#editor").open) $("#editor").close();
  if ($("#performances").open) $("#performances").close();
  resetPreview();
  const [hash, cardId] = location.hash.slice(1).split("/");
  pendingCard = hash === "cards" ? cardId : undefined;
  state.page = ["cards", "play", "guitar"].includes(hash) ? hash : "sketch";
  if (state.page === "play" && !item()) {
    const first = state.book.sketches.findIndex(s => s.slots.length);
    if (first >= 0) target(lane().slots.length ? state.book.active : first);
  }
  draw();
  window.scrollTo(0, 0);
}

function show(html) {
  tools.innerHTML = html;
  tools.scrollTop = 0;
  if (!tools.open) tools.showModal();
}

function commit(chord) {
  const value = slot(chord, item()?.quarterBars ?? state.length);
  if (chord.grip) value.grip = chord.grip;
  edit(row => putSlot(row, state.index, value));
}

function setChoice(chord) {
  state.picker.resumeBuilder = null;
  state.picker.chord = chord;
  audition(chord.pitches);
  $("#selection").innerHTML = selected(state);
  $("#instrument").innerHTML = state.neck
    ? neck(state, chord.root, assigned(state.engine, chord)) : keyboard(chord.pitches);
}

function selectDegree(degree) {
  state.degree = degree;
  const chord = state.palette[degree];
  state.exploreRoot = chord.root;
  if (state.picker) startPicker(state, chord);
  draw();
  audition(chord.pitches);
  if (!state.neck) $("#instrument").innerHTML = keyboard(chord.pitches);
}

function selectSlot(index, position) {
  const degree = state.degree;
  target(index, position);
  persist();
  if (state.page === "sketch") {
    state.palette = state.engine.palette(lane(), state.recipe).map(withBass);
    if (!item()?.pitches.length) state.degree = degree;
    startPicker(state);
    audition(state.picker.chord.pitches);
  } else {
    stop();
    hearGrip(assigned(state.engine, item()), audition);
  }
  draw();
}

function previewSlot(index, position) {
  const switchLane = index !== state.book.active;
  if (switchLane || position !== state.index || state.exploreRoot !== null) {
    target(index, position);
    if (switchLane) persist();
    draw();
    $(`[data-act="preview-slot"][data-lane="${index}"][data-slot="${position}"]`).focus({preventScroll:true});
  }
  if (!item().pitches.length) return stop();
  // Render in context so a later chord keeps its voicing and place in the phrase.
  playSlot(renderClip(lane()), index, position);
}

function removeSlot(index, position) {
  edit(() => {
    const slots = state.book.sketches[index].slots;
    slots.splice(position, 1);
    target(index, Math.min(position, Math.max(0, slots.length - 1)));
  });
}

function openBuilder() {
  const picker = state.picker;
  const scale = SCALES[modes[lane().mode]];
  const context = { keyNotes:scaleNotes(lane().tonic % 12, scale), scaleName:scale.name };
  stop();
  if (picker.resumeBuilder) {
    const resume = picker.resumeBuilder;
    picker.resumeBuilder = null;
    return resume(context);
  }
  openChordEditor(builderChord(picker.chord), tuning, chord => commit(fromBuilderChord(chord)), {
    ...context,
    partName: `${lane().name} · Slot ${state.index+1}`, isNew: !item(),
    toggleTheme: switchMode,
    onPicker(resume) {
      picker.resumeBuilder = resume;
      $(".picker-title")?.scrollIntoView({ block:"nearest" });
    },
  });
}

function move(delta) {
  const from = state.index, to = from + delta;
  edit(row => {
    const [chord] = row.slots.splice(from, 1);
    row.slots.splice(to, 0, chord);
    state.index = to;
  });
}

function copyTo(i) {
  if (i < 0) throw new Error("No empty sketches. Choose a destination in the lane menu.");
  const source = structuredClone(lane());
  edit(() => {
    source.name = laneName(i);
    state.book.sketches[i] = source;
    target(i);
  });
}

function renderClip(row, midi = false) {
  const clip = state.engine.renderLane(row, state.book.bpm, state.book.meter, midi);
  if (clip.error) throw new Error(clip.error);
  return clip;
}

function playLane(row, index) {
  library?.stopAudio();
  play(renderClip(row), state.book.bpm, row.slots.length ? index : -1);
}

function browsePerformances(index) {
  stop();
  library?.stopAudio();
  openPerformances(state, index, renderClip, settings => {
    edit(() => {
      if (index !== state.book.active) target(index);
      Object.assign(lane(), settings);
    }, { keepDraft:true });
  });
}

function downloadMidi(data, name) {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob(data, { type: "audio/midi" }));
  a.download = `${name}.mid`;
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

function saveClips() {
  const rows = state.book.sketches.filter(audible);
  const files = rows.map(row => renderClip(row, true).midi);
  // All native SMFs share tempo, meter and PPQ. Keep the exact track chunks
  // (including their trailing rests) and use one format-1 header.
  const header = files[0].slice(0,14);
  header[9] = 1;
  header[11] = files.length;
  downloadMidi([header, ...files.map(file => file.subarray(14))], state.book.title);
}

function instrumentKey(button) {
  const pitch = +button.dataset.key;
  const scale = SCALES[modes[lane().mode]];
  if (state.lock && button.closest("#instrument") && !scale.intervals.includes((pitch - lane().tonic + 120) % 12)) return;
  audition([pitch]);
}

function loadBook(book) {
  edit(() => {
    state.book = book;
    state.bind = -1;
    target(book.active);
  });
  location.hash = "sketch";
}

function newSong() {
  songDialog("new", state.book, book => {
    state.recipe = 0;
    state.length = 4;
    loadBook(book);
  });
}

function loadFile(midi) {
  const input = $("#load-file");
  input.accept = midi ? ".mid,.midi,audio/midi" : ".json,application/json";
  input.value = "";
  input.onchange = async () => {
    const file = input.files[0];
    if (!file) return;
    try {
      if (!midi && file.size > 24*1024*1024) throw new Error("Project exceeds 24 MB.");
      if (!midi) return loadBook(parse(await file.text()));
      const bytes = Array.from(await readMidi(file, state.engine));
      edit(row => Object.assign(row, { midi: bytes, midiDrums: false, midiPath: undefined,
        midiName: file.name.slice(0,120), performance: "import", perform: true }));
    } catch (error) {
      notify(error.message);
    }
  };
  input.click();
}

function fret(button) {
  const string = Number(button.dataset.string), number = Number(button.dataset.fret);
  state.pins ??= emptyGrip();
  state.pins[string] = state.pins[string] === number ? -1 : number;
  state.match = 0;
  state.exploreRoot = null;
  if (!state.pins.some(f => f >= 0) || !workshop(state).matches.length) state.match = null;
  audition([tuning[string]+number]);
  draw();
  $(`[data-act="pin-fret"][data-string="${string}"][data-fret="${number}"]`)?.focus({ preventScroll: true });
}

function chooseGrip(i) {
  const { matches } = workshop(state);
  state.match = (i + matches.length) % matches.length;
  const grip = matches[state.match];
  state.upper = grip.some(f => f > 12) && !grip.some(f => f > 0 && f < 12);
  draw();
  hearGrip(grip, audition);
}

function step(delta) {
  const positions = state.book.sketches.flatMap((s, lane) => s.slots.map((_, i) => [lane, i]));
  if (!positions.length) return;
  const current = positions.findIndex(([l, i]) => l === state.book.active && i === state.index);
  selectSlot(...positions[(current + positions.length + delta) % positions.length]);
  $('.chart[aria-pressed="true"]')?.scrollIntoView({block:"nearest"});
}

function guitarAction(action, button) {
  switch (action) {
    case "notes": case "intervals": state.labels = action; break;
    case "previous": case "next": return step(action === "next" ? 1 : -1);
    case "frets": state.upper = !state.upper; break;
    case "pin-fret": return fret(button);
    case "choose-grip": tools.close(); return chooseGrip(+button.dataset.match);
    case "prev-grip": return chooseGrip((state.match ?? 0)-1);
    case "next-grip": return chooseGrip((state.match ?? 0)+1);
    case "grips": case "grip-page": return show(gallery(state, +button.dataset.offset || 0));
    case "clear-grip": state.pins = emptyGrip(); state.match = null; break;
    case "revert-grip": resetPreview(); break;
    case "hear-grip": return hearGrip(workshop(state).grip, audition);
    case "save-grip": case "drawn": {
      const chord = saveGrip(state, action === "drawn");
      return edit(row => putSlot(row, state.index, chord));
    }
    case "print": return window.print();
  }
  draw();
}

function toolAction(action, button) {
  const name = tools.querySelector('[data-field="name"]')?.value.trim();
  tools.close();
  stop();
  switch (action) {
    case "new": return newSong();
    case "song": return editSong();
    case "midi": return downloadMidi([renderClip(lane(), true).midi], lane().name);
    case "clips": return saveClips();
    case "open": case "import-midi": return loadFile(action === "import-midi");
    case "save": return downloadJSON(state.book);
    case "export-guitar": return downloadJSON(guitarProject(state.book));
    case "opening": case "ending":
      return edit(() => {
        const i = state.book.active;
        state.book.sketches[i] = { ...newBook().sketches[i], ...forest(action === "ending") };
        target(i);
      });
    case "clear": return edit(() => {
      const i = state.book.active;
      state.book.sketches[i] = newBook().sketches[i];
      target(i);
    });
    case "rename": return edit(row => { row.name = name || laneName(state.book.active); });
    case "copy-to": return copyTo(+tools.querySelector('[data-field="target"]').value);
  }
}

// Replacing the whole workspace here would discard picker searches, drawn grips and live playback highlights.
function applyAppearance(changes, undoable = true) {
  if (undoable) remember(structuredClone(state.book));
  Object.assign(state.book, changes);
  persist();
  paintTheme(document.documentElement, appearance(state.book.appearance));
  $("#chrome").innerHTML = header(state);
}

function switchMode() {
  const view = appearance(state.book.appearance);
  view.light = !view.light;
  applyAppearance({ appearance:view }, false);
}

function editSong() {
  songDialog("edit", state.book, (song, scale) => {
    if (scale.tonic === lane().tonic && scale.mode === lane().mode) return applyAppearance(song);
    edit(row => {
      Object.assign(state.book, song);
      Object.assign(row, scale);
      state.degree = 0;
      state.exploreRoot = null;
      if (state.picker) {
        state.picker.scale = state.engine.modeView(row, row.tonic).inScale;
        state.picker.chord = { ...state.picker.chord, inKey:undefined };
        state.picker.offset = 0;
      }
    }, { keepDraft:true });
  });
}

function goTo(page) {
  window.history.pushState(null, "", `#${page}`);
  navigate();
}

function route(act, button) {
  tools.close();
  if (["sketch", "guitar", "cards", "play-guitar"].includes(act)) return goTo(act === "play-guitar" ? "play" : act);
  if (["new", "open", "import-midi", "export-guitar"].includes(act)) return toolAction(act, button);
  if (["picker", "Discover", "Voicings", "Substitutions", "open-builder", "lane-settings"].includes(act))
    goTo("sketch");
  if (["picker", "Discover", "Voicings", "Substitutions"].includes(act)) {
    selectSlot(state.book.active, state.index);
    if (act !== "picker") pickerAction("group", { dataset:{ group:act } });
    return;
  }
  action(button);
}

function pickerAction(action, button) {
  const p = state.picker;
  switch (action) {
    case "back": stop(); resetPreview(); return draw();
    case "builder": return openBuilder();
    case "commit": return commit(p.chord);
    case "preview": return audition(p.chord.pitches);
    case "transpose": return setChoice(transpose(p.chord, +button.dataset.shift));
    case "invert": return setChoice(invert(p.chord, +button.dataset.direction));
    case "choice":
      if (button.dataset.choice === undefined) return;
      setChoice(p.list[+button.dataset.choice]);
      $("#picker-results").querySelectorAll("[data-choice]").forEach(el => el.setAttribute("aria-pressed", el === button));
      return;
    case "group":
      p.group = button.dataset.group;
      p.source = p.chord;
      p.offset = 0;
      p.query = $("#search-chord").value = "";
      break;
    case "choice-page": p.offset = (p.offset + pageSize) % (pageSize * +button.dataset.pages); break;
  }
  $("#picker-results").innerHTML = pickerResults(state);
}

function action(button) {
  const { act, lane: id, slot: position } = button.dataset;
  const index = id === undefined ? state.book.active : Number(id);
  if (act === "stop") { stop(); library?.stopAudio(); return; }
  if (tools.open && tools.contains(button)) {
    if (button.hasAttribute("data-route")) return route(act, button);
    if (!["choose-grip", "grip-page"].includes(act)) return toolAction(act, button);
  }
  switch (act) {
    case "undo": return undo();
    case "play": return playLane(state.book.sketches[index], index);
    case "more": return show(more());
    case "new": return newSong();
    case "views": return show(allViews(state.sketchPads));
    case "pads":
      state.sketchPads = !state.sketchPads;
      return state.page === "sketch" && !state.picker ? draw() : goTo("sketch");
    case "export": return show(exportMenu(state.book));
    case "song": return editSong();
    case "open-builder": startPicker(state); draw(); return openBuilder();
    case "save": return downloadJSON(state.book);
    case "midi": return downloadMidi([renderClip(lane(), true).midi], lane().name);
    case "clips": return saveClips();
    case "lane": target(index); persist(); return draw();
    case "performance": return browsePerformances(index);
    case "lane-settings":
      target(index, index === state.book.active ? state.index : 0);
      draw();
      return show(laneTools(state.book));
    case "preview-slot": return previewSlot(index, +position);
    case "edit-slot": return selectSlot(index, +button.dataset.position);
    case "remove-slot": return removeSlot(index, +button.dataset.position);
    case "slot": case "sheet-slot": return selectSlot(index, +position);
    case "degree": return selectDegree(+button.dataset.degree);
    case "shift": return edit(() => {
      const row = state.book.sketches[index];
      row.slots = row.slots.map(c => c.pitches.length ? { ...c, ...transpose(c, +button.dataset.shift) } : c);
    });
    case "bind":
      state.bind = state.bind === index ? -1 : index;
      return draw();
    case "key": return instrumentKey(button);
    case "lock": state.lock = !state.lock; return draw();
    case "keys": case "neck": state.neck = act === "neck"; return draw();
    case "perform": case "groupVoices": return edit(row => { row[act] = !row[act]; }, { keepDraft:true });
    case "rest": return commit(rest());
    case "remove": return removeSlot(index, state.index);
    case "move-left": case "move-right": return move(act === "move-left" ? -1 : 1);
    case "copy": return copyTo(state.book.sketches.findIndex((s, i) => i < 7 && i !== index && !hasContent(s) && !s.card));
    case "unpin": return edit(row => { delete row.card; });
    case "card": location.hash = `cards/${lane().card}`; return;
    case "back": case "builder": case "commit": case "preview": case "transpose": case "invert":
    case "choice": case "group": case "choice-page": return pickerAction(act, button);
    default: return guitarAction(act, button);
  }
}

function change(input) {
  const field = input.dataset.field, n = Number(input.value);
  switch (field) {
    case "bpm": case "meter":
      if (!input.value || !input.validity.valid) return draw();
      return edit(() => { state.book[field] = n; }, { keepDraft:true });
    case "octave": return edit(row => { row.tonic = (n+1)*12 + row.tonic%12; });
    case "lane": target(n); persist(); return draw();
    case "length":
      state.length = n;
      if (item()) edit(() => { item().quarterBars = n; });
      return;
    case "recipe": state.recipe = n; return draw();
    case "speed": case "swing": return edit(row => { row[field] = n; }, { keepDraft:true });
  }
}

function handleKey(event) {
  if (event.target.matches("input,select") || event.altKey || $("dialog[open]") || state.page === "cards") return;
  if (event.metaKey || event.ctrlKey) {
    if (event.key === "z") { event.preventDefault(); undo(); }
    return;
  }
  if (event.key === "Escape") { stop(); resetPreview(); draw(); }
  if (event.code === "Space" && !event.target.closest("button,a")) {
    event.preventDefault();
    if (!event.repeat) document.body.classList.contains("running") ? stop() : $(".transport [data-act=play]").click();
  }
  if (state.page === "play" && ["ArrowLeft","ArrowRight"].includes(event.key)) {
    event.preventDefault();
    step(event.key === "ArrowLeft" ? -1 : 1);
  }
  if (state.bind >= 0 && /^[1-8]$/.test(event.key))
    audition(state.book.sketches[state.bind].slots[+event.key - 1]?.pitches ?? []);
}

function listen() {
  document.addEventListener("click", event => {
    if (event.target.closest('.global a[aria-current]')) {
      event.preventDefault();
      return navigate();
    }
    const button = event.target.closest("button[data-act]");
    if (!button) return;
    try { action(button); } catch (error) { notify(error.message || "Unable to apply this choice."); }
  });
  document.addEventListener("dblclick", event => {
    if (state.picker && event.target.closest("[data-choice]")) commit(state.picker.chord);
  });
  document.addEventListener("change", event => {
    if (event.target.dataset.field) change(event.target);
  });
  document.addEventListener("input", event => {
    if (event.target.id === "search-chord") {
      state.picker.query = event.target.value.trim();
      state.picker.offset = 0;
      $("#picker-results").innerHTML = pickerResults(state);
    }
  });
  tools.addEventListener("cancel", stop);
  document.addEventListener("keydown", handleKey);
  window.addEventListener("hashchange", navigate);
}

async function initLibrary() {
  const response = await fetch("./songwriting-cards.json");
  if (!response.ok) throw new Error("Could not load Songwriting Cards.");
  const data = await response.json();
  state.cards = data.cards;
  const root = cardsPanel.attachShadow({ mode: "open" });
  root.append($("#cards-template").content.cloneNode(true));
  library = mountCards(root, data, {
    destination: () => lane().name, stop,
    pin(id) {
      edit(row => { row.card = id; });
      location.hash = "sketch";
    },
  });
}

async function init() {
  state.engine = await createEngine();
  state.catalog = state.engine.catalog();
  try {
    const stored = localStorage.getItem(storageKey);
    if (stored) state.book = parse(stored);
  } catch (error) {
    notify(`Could not restore this sketchbook. ${error.message}`);
  }
  listen();
  navigate();
  try {
    await initLibrary();
    if (state.page === "cards" || lane().card) draw();
  } catch (error) {
    cardsPanel.textContent = "Could not load Songwriting Cards. Reload to retry.";
    console.error(error);
  }
}

init().catch(error => {
  studio.textContent = "Crest Composer could not start. Reload to retry.";
  console.error(error);
});
