"use strict";

// Both the audio scheduler and the moving roll use the MIDI tempo map.
function studyClock(score) {
  const segments = [{ beat: 0, seconds: 0, rate: 60 / score.tempo }];
  const fromBeat = (segment, beat) => segment.seconds + (beat - segment.beat) * segment.rate;
  for (const { beat, bpm } of score.tempos?.slice(1) ?? []) {
    segments.push({ beat, seconds: fromBeat(segments.at(-1), beat), rate: 60 / bpm });
  }
  return {
    secondsAt(beat) {
      return fromBeat(segments.findLast(segment => segment.beat <= beat), beat);
    },
    beatAt(seconds) {
      if (seconds < 0) return -1;
      const segment = segments.findLast(s => s.seconds <= seconds);
      return segment.beat + (seconds - segment.seconds) / segment.rate;
    },
  };
}

// Compact Web Audio approximations of the study's General MIDI instruments.
// Values are waveform, attack seconds, level at release, and peak gain.
const studyTones = {
  0: ["triangle", .008, .38, .16],   // piano
  10: ["sine", .002, .08, .16],      // bell
  12: ["triangle", .003, .035, .18], // marimba
  19: ["sine", .018, .95, .13],      // organ
  24: ["triangle", .004, .18, .18],  // guitar
  31: ["sine", .005, .23, .15],      // harmonics
  32: ["triangle", .006, .64, .19],  // bass
  40: ["sawtooth", .03, .87, .078],  // violin
  42: ["triangle", .04, .85, .15],   // cello
  45: ["triangle", .002, .012, .2],  // pizzicato
  48: ["sine", .04, .9, .12],       // strings
  56: ["sawtooth", .012, .78, .08],  // trumpet
  71: ["triangle", .025, .8, .15],   // clarinet
  73: ["sine", .022, .82, .15],      // flute
  89: ["sine", .36, .88, .14],      // pad
};

function drumSound(audio, key, start, duration) {
  const pitches = { 36: 56, 37: 720, 47: 155, 75: 1250 };
  if (pitches[key]) {
    const tone = audio.createOscillator();
    tone.frequency.setValueAtTime(pitches[key] * 1.8, start);
    tone.frequency.exponentialRampToValueAtTime(pitches[key], start + Math.min(.045, duration));
    return tone;
  }
  const source = audio.createBufferSource();
  source.buffer = audio.createBuffer(1, Math.ceil(audio.sampleRate * duration), audio.sampleRate);
  const samples = source.buffer.getChannelData(0);
  let previous = 0;
  for (let i = 0; i < samples.length; i++) {
    const noise = Math.random() * 2 - 1;
    samples[i] = key === 42 ? (noise - previous) * .48 : noise;
    previous = noise;
  }
  return source;
}

function automate(param, points, note, timeAt, scale) {
  const initial = points.findLast(([beat]) => beat <= note.beat);
  if (initial) param.setValueAtTime(initial[1] * scale, timeAt(note.beat));
  for (const [beat, value] of points) {
    if (beat > note.beat + note.duration) break;
    if (beat > note.beat) param.linearRampToValueAtTime(value * scale, timeAt(beat));
  }
}

function mountCards(root, library, composer) {
const $ = (selector) => root.querySelector(selector);
const cards = new Map(library.cards.map((card) => [card.id, card]));
const studies = new Map(library.studies.map((study) => [study.cardId, study]));
const embeddedMidi = JSON.parse($("#midi")?.textContent ?? "{}");
const notes = new Map();
for (const note of library.notes) {
  if (!notes.has(note.cardId)) notes.set(note.cardId, []);
  notes.get(note.cardId).push(note);
}

const esc = (value) => String(value).replace(/[&<>"']/g, (c) =>
  ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
const icon = (name) => `<svg class="icon" aria-hidden="true"><use href="#${name}"/></svg>`;
const link = (label, url) => url
  ? `<a href="${esc(url)}" target="_blank" rel="noopener noreferrer">${esc(label)} ${icon("external")}</a>`
  : esc(label);
const normalize = (value) => value.toLowerCase().replace(/[’‘]/g, "'").replace(/♯/g, "#").replace(/♭/g, "b");

function download(data, name) {
  const file = new Blob([JSON.stringify(data, null, 2) + "\n"], { type: "application/json" });
  const anchor = document.createElement("a");
  anchor.href = URL.createObjectURL(file);
  anchor.download = `${name}.json`;
  anchor.click();
  setTimeout(() => URL.revokeObjectURL(anchor.href), 1000);
}

function pitchNames(track) {
  return track.notes.map((note) => note.name).join(" ");
}

function studyTerms(study) {
  if (!study) return "";
  const pitches = study.score?.tracks.map(pitchNames);
  return [study.exercise, study.listenFor, pitches?.join(" ")].join(" ");
}

function noteTerms(note) {
  return [note.lesson, note.excerpt, note.piece, note.context].join(" ").replaceAll("\n", " ");
}

function cardRow(card, includeStudy = false) {
  const excerpts = notes.get(card.id)?.map(noteTerms);
  const study = studies.get(card.id);
  return {
    item: card, title: card.title, subtitle: `${card.id} · ${card.collection}`, decks: [card.deck],
    groups: [card.collection],
    text: normalize([card.id, card.title, card.description, card.deck, card.tryIt, card.listenFor, card.alsoUsefulFor,
      card.sourceId, card.sourceTitle, card.collection, excerpts?.join(" "),
      includeStudy || card.collection === "Glossary" ? studyTerms(study) : ""].join(" ")),
  };
}

function noteRow(note) {
  const card = cards.get(note.cardId);
  return {
    item: note, title: card.title, subtitle: `${note.lesson} · ${card.deck}`, decks: [card.deck],
    groups: [note.lesson],
    text: normalize([noteTerms(note), card.id, card.deck, card.title, card.description].join(" ")),
  };
}

function sourceRow(source) {
  return {
    item: source, title: source.title, subtitle: `${source.collection} · ${source.id}`,
    decks: source.areas, groups: [source.collection],
    text: normalize([source.id, source.title, source.collection, source.focus, ...source.areas, ...source.cardIds].join(" ")),
  };
}

const playableCards = library.studies.filter(study => study.score).map(study => cards.get(study.cardId));
const views = {
  cards: {
    rows: library.cards.map(card => cardRow(card)),
    label: "card", filter: "All cards", render: cardDetail,
    groups: ["Original lists", "Melody cards", "General comp cards", "Marked in lessons",
      "MIDI study", "Glossary", "Song Lab", "Workbook exercises"],
  },
  melodies: {
    rows: playableCards.map(card => cardRow(card, true)),
    label: "study", filter: "All studies", render: cardDetail,
    groups: [...new Set(playableCards.map(card => card.collection))],
  },
  notes: {
    rows: library.notes.map(noteRow), label: "lesson note", filter: "All lessons", render: noteDetail,
    groups: [...new Set(library.notes.map((note) => note.lesson))].sort(),
  },
  sources: {
    rows: library.sources.map(sourceRow), label: "source", filter: "All collections", render: sourceDetail,
    groups: [...new Set(library.sources.map((source) => source.collection))],
  },
};
let view, results, index;
const query = $("#query"), deck = $("#deck"), filter = $("#filter");

function openView(name, cardId) {
  view = views[name];
  for (const button of root.querySelectorAll("[data-view]")) {
    button.setAttribute("aria-pressed", String(button.dataset.view === name));
  }
  const areas = new Set(view.rows.flatMap((row) => row.decks));
  const ordered = new Set([...Object.keys(library.decks), ...areas]);
  const decks = [...ordered].filter((area) => areas.has(area));
  deck.replaceChildren(new Option("All decks", ""), ...decks.map((area) => new Option(area, area)));
  filter.replaceChildren(new Option(view.filter, ""), ...view.groups.map((group) => new Option(group, group)));
  if (view === views.cards) {
    if (!cardId || library.piles["Original lists"].includes(cardId)) filter.value = "Original lists";
    else if (library.piles["Marked in lessons"].includes(cardId)) filter.value = "Marked in lessons";
    else filter.value = cards.get(cardId).collection;
  }
  filter.hidden = !view.groups.length;
  query.value = "";
  $("#draw").hidden = view !== views.cards;
  toggleList(false);
  refresh(cardId);
}

function refresh(cardId) {
  const search = normalize(query.value.trim());
  const pile = view === views.cards && library.piles[filter.value];
  const matchesCollection = row => !filter.value || (pile ? pile.includes(row.item.id) : row.groups.includes(filter.value));
  const available = new Set(view.rows.filter(matchesCollection).flatMap(row => row.decks));
  for (const option of deck.options) option.hidden = !!option.value && !available.has(option.value);
  if (!available.has(deck.value)) deck.value = "";
  results = view.rows.filter((row) =>
    (!deck.value || row.decks.includes(deck.value)) &&
    matchesCollection(row) &&
    row.text.includes(search));
  $("#reset").hidden = !search && !deck.value && filter.value === (view === views.cards ? "Original lists" : "");
  const label = results.length === 1 ? view.label : view.label === "study" ? "studies" : `${view.label}s`;
  $("#count").textContent = `${results.length} ${label}`;
  $("#results").innerHTML = results.map(resultButton).join("");
  $("#results").scrollTop = 0;
  for (const button of root.querySelectorAll(".toolbar button")) button.disabled = results.length < 2;
  select(cardId ? results.findIndex((row) => row.item.id === cardId) : 0);
}

function resultButton(row, i) {
  const hasStudy = view === views.cards && studies.has(row.item.id);
  return `<button data-index="${i}"><span><strong>${esc(row.title)}</strong>
    <small>${esc(row.subtitle)}</small></span>${hasStudy ? icon("wave") : ""}</button>`;
}

function select(i) {
  stopAudio();
  index = i;
  const row = results[i];
  $("#position").textContent = row ? `${i + 1} / ${results.length}` : "0 / 0";
  $("#reader").scrollTop = 0;
  $("#detail").innerHTML = row ? view.render(row.item) :
    `<article><h2>No matches</h2><p>Try another search or clear the filters.</p></article>`;
  $("#results [aria-current]")?.removeAttribute("aria-current");
  const active = $(`[data-index="${i}"]`);
  active?.setAttribute("aria-current", "true");
  active?.scrollIntoView({ block: "nearest" });
  if ($("#track")) showTrack();
}

function step(direction) {
  if (results.length > 1) select((index + direction + results.length) % results.length);
}

function revealSelection() {
  $("#results [aria-current]")?.scrollIntoView({ block: "nearest" });
}

function toggleList(expanded) {
  $("#browse").setAttribute("aria-expanded", String(expanded));
  $("#browse").textContent = expanded ? "Hide list" : "Browse list";
  if (expanded) revealSelection();
}

// The workbook's Piles sheet already has a shuffled, non-repeating order.
function draw() {
  const pile = library.piles[deck.value] ?? library.piles[filter.value] ?? library.piles["All cards"];
  const positions = new Map(results.map((row, i) => [row.item.id, i]));
  const order = pile.filter((id) => positions.has(id));
  const next = (order.indexOf(results[index].item.id) + 1) % order.length;
  select(positions.get(order[next]));
}

function description(card) {
  return card.description ? `<h3>Description</h3><p>${esc(card.description)}</p>` : "";
}

function cardDetail(card) {
  const study = studies.get(card.id);
  const attached = notes.get(card.id) ?? [];
  const fromLesson = card.collection === "Lesson notes";
  const glossary = card.collection === "Glossary" && !!study;
  const source = fromLesson ? link(attached[0].lesson, attached[0].url) :
    link(card.title === card.sourceTitle ? card.collection : card.sourceTitle, card.sourceUrl);
  return `<article>
    <div class="meta"><span class="tag">${icon("note")}${esc(card.collection)}</span>
      <span>${esc(card.id)}</span><button id="one">${icon("download")} Card JSON</button>
      ${composer ? `<button class="solid" id="pin">Pin to ${esc(composer.destination())}</button>` : ""}</div>
    <h2>${esc(card.title)}</h2>
    ${glossary ? `<p>${esc(card.description)}</p>` : description(card)}
    ${attached.map(note => fromLesson ? originalNote(note) : lesson(note)).join("")}
    ${study ? studyPanel(study) : ""}
    ${card.tryIt ? `<details ${card.collection === "Workbook exercises" ? "open" : ""}>
      <summary>${glossary ? "Try it yourself" : "Added workbook exercise"}</summary><p>${esc(card.tryIt)}</p>
      <h3>Listen for</h3><p>${esc(card.listenFor)}</p></details>` : ""}
    <footer><span>${source}</span><span>${esc(card.deck)}</span></footer>
  </article>`;
}

function lessonContext(note) {
  if (!note.context) return "";
  return `<section class="lesson-context">
    <h3>From the same lesson</h3>${note.piece ? `<cite>${esc(note.piece)}</cite>` : ""}
    <blockquote>${esc(note.context)}</blockquote>
  </section>`;
}

function lesson(note) {
  return `<section class="lesson"><h3>${icon("book")} Lesson note ${link(note.lesson, note.url)}</h3>
    <blockquote>${esc(note.excerpt)}</blockquote>${lessonContext(note)}</section>`;
}

function originalNote(note) {
  return `${lessonContext(note)}
    <details><summary>Original note · ${esc(note.lesson)}</summary>
      <blockquote>${esc(note.excerpt)}</blockquote></details>`;
}

function relatedCard(id, label) {
  return `<button class="related" data-card="${esc(id)}"><small>${esc(id)}</small>
    ${esc(label ?? cards.get(id).title)} ${icon("right")}</button>`;
}

function noteDetail(note) {
  const card = cards.get(note.cardId);
  const study = studies.get(card.id);
  return `<article><div class="meta"><span class="tag">${icon("book")}${esc(card.deck)}</span>
    ${link(note.lesson, note.url)}</div><h2>${esc(card.title)}</h2>
    <blockquote class="lesson">${esc(note.excerpt)}</blockquote>
    ${description(card)}
    ${lessonContext(note)}
    ${study ? studyPanel(study) : ""}
    ${relatedCard(card.id, "Open card")}</article>`;
}

function sourceDetail(source) {
  return `<article><div class="meta"><span class="tag">${esc(source.collection)}</span>${esc(source.id)}</div>
    <h2>${esc(source.title)}</h2><p>${esc(source.areas.join(" · "))}</p>
    ${source.focus ? `<h3>Original focus</h3><p>${esc(source.focus)}</p>` : ""}
    <h3>Related cards</h3>${source.cardIds.map(id => relatedCard(id)).join("") || "<p>Reference only</p>"}
    ${source.url ? `<footer>${link("Open source", source.url)}</footer>` : ""}</article>`;
}

function midiLink(filename) {
  const data = embeddedMidi[filename];
  if (!composer && !data) return "";
  const href = composer ? `./study-midi/${filename}` : `data:audio/midi;base64,${data}`;
  return `<a download="${esc(filename)}" href="${esc(href)}" title="Download all parts">${icon("download")} MIDI</a>`;
}

function scoreLabel(score) {
  const tempo = Math.round(score.tempo);
  const finalTempo = Math.round(score.tempos?.at(-1).bpm);
  const end = !score.tempos ? "" : finalTempo === tempo ? " (variable)" : ` → ${finalTempo}`;
  const meter = score.meters.length === 1 && score.meters[0];
  return `${tempo}${end} BPM${meter ? ` · ${meter.numerator}/${meter.denominator}` : ""}`;
}

function studyPanel(study) {
  const glossary = cards.get(study.cardId).collection === "Glossary";
  const score = study.score;
  const tracks = score?.tracks.map((track, i) => `<option value="${i}">${esc(track.name)} only</option>`);
  return `<section class="study">
    ${glossary ? `<h3>Example</h3><p class="example">${esc(study.exercise)}</p>` : ""}
    ${score ? `<div class="transport">
      ${glossary ? "" : `<h3>${icon("wave")} Melody notes</h3>`}
      <small>${scoreLabel(score)}</small>
      <select id="track" aria-label="Study track"><option value="all">All parts</option>${tracks.join("")}</select>
      <button id="play" class="solid">${icon("start")} Play</button>
      ${midiLink(study.midiFile)}
    </div>
    <div class="roll-scroll"><div id="roll" role="group" aria-label="Notes in beat order"></div></div>
    <div class="study-info"><div id="parts"></div><div id="pitch" aria-live="polite"></div></div>` : ""}
    ${glossary ? `<h3>Listen for</h3><p class="cue">${esc(study.listenFor)}</p>` :
      study.exercise ? `<details><summary>Example exercise · ${esc(study.id)}</summary>
      <p>${esc(study.exercise)}</p>${study.listenFor ? `<p>${esc(study.listenFor)}</p>` : ""}
    </details>` : ""}
  </section>`;
}

function currentScore() {
  const item = results[index].item;
  return studies.get(item.cardId ?? item.id).score;
}

function selectedParts() {
  const choice = $("#track").value;
  return currentScore().tracks.map((track, part) => ({ ...track, part }))
    .filter(track => choice === "all" || String(track.part) === choice);
}

function noteLabel(note) {
  const beats = Math.round(note.duration * 100) / 100;
  return `${note.instrument} · ${note.name} · MIDI ${note.midi} · Beat ${Math.round((note.beat + 1) * 100) / 100} · ${beats} beat${beats === 1 ? "" : "s"} · Velocity ${note.velocity}`;
}

// Playback and the roll use the same ordered notes, even when two parts play in unison.
let events = [];
function partNotes(track) {
  return track.notes.map(note => ({ ...note, part: track.part, instrument: track.name, track }));
}

function showTrack() {
  stopAudio();
  const roll = $("#roll");
  const parts = selectedParts();
  events = parts.flatMap(partNotes).sort((a, b) => a.beat - b.beat || b.midi - a.midi);
  const lane = note => `${note.midi}:${note.part}`;
  const lanes = [...new Set([...events].sort((a, b) => b.midi - a.midi || a.part - b.part).map(lane))];
  const rowHeight = lanes.length > 10 ? 20 : 26;
  const beats = currentScore().beats;
  // Size each attack for its own label. A short hat needn't reserve space for "snare".
  const pixelsPerBeat = Math.max(...events.map(note => (10 + 8 * note.name.length) / note.duration));
  roll.style.minWidth = `${Math.ceil(pixelsPerBeat * beats)}px`;
  roll.style.setProperty("--beat", `${100 / beats}%`);
  roll.style.setProperty("--row", `${rowHeight}px`);
  roll.style.height = `${Math.max(4, lanes.length) * rowHeight}px`;
  const inset = Math.max(0, 4 - lanes.length) * rowHeight / 2;
  roll.innerHTML = events.map((note, i) => {
    const top = inset + lanes.indexOf(lane(note)) * rowHeight;
    const label = esc(noteLabel(note));
    return `<button data-note="${i}" data-part="${note.part}" title="${label}" aria-label="${label}"
      style="top:${top}px;left:${100 * note.beat / beats}%;width:calc(${100 * note.duration / beats}% - 3px)">${esc(note.name)}</button>`;
  }).join("");
  roll.parentElement.scrollLeft = 0;
  $("#parts").innerHTML = parts.map(track => `<span data-part="${track.part}">${esc(track.name)}</span>`).join("");
  $("#pitch").textContent = `${events.length} ${events.length === 1 ? "note" : "notes"} · Select a note to hear it.`;
}

let audio, frame;
const voices = new Set();

function stopAudio() {
  cancelAnimationFrame(frame);
  frame = undefined;
  for (const voice of voices) voice.stop();
  voices.clear();
  if (!$("#play")) return;
  $("#play").innerHTML = `${icon("start")} Play`;
  for (const bar of root.querySelectorAll("#roll .sounding")) bar.classList.remove("sounding");
}

function toneFor(note) {
  if (note.track.drums) return [null, .002, .007, note.midi === 36 ? .31 : .17];
  if (studyTones[note.track.program]) return studyTones[note.track.program];
  const harmony = /harmony|strings|vamp/i.test(note.instrument);
  const flute = /flute/i.test(note.instrument);
  return harmony || flute ? ["sine", .03, .65, harmony ? .095 : .16] : studyTones[0];
}

function schedule(note, timeAt) {
  const start = timeAt(note.beat);
  const length = timeAt(note.beat + note.duration) - start;
  const duration = note.track.drums ? Math.min(length, note.midi === 42 ? .085 : .23) : length;
  const end = start + duration;
  const [wave, attack, sustain, level] = toneFor(note);
  const voice = note.track.drums ? drumSound(audio, note.midi, start, duration) : audio.createOscillator();
  if (wave) {
    voice.type = wave;
    voice.frequency.value = 440 * 2 ** ((note.midi - 69) / 12);
    if (note.track.bend) automate(voice.detune, note.track.bend, note, timeAt, 200 / 8192);
  }
  const peak = level * note.velocity / 127;
  const gain = audio.createGain();
  gain.gain.setValueAtTime(0, start);
  gain.gain.linearRampToValueAtTime(peak, start + Math.min(attack, duration / 3));
  gain.gain.exponentialRampToValueAtTime(peak * sustain, end - Math.min(0.05, duration / 4));
  gain.gain.linearRampToValueAtTime(0, end);
  voice.connect(gain);
  if (note.track.expression) {
    const expression = audio.createGain();
    automate(expression.gain, note.track.expression, note, timeAt, 1 / 127);
    gain.connect(expression).connect(audio.destination);
  } else gain.connect(audio.destination);
  voices.add(voice);
  voice.onended = () => voices.delete(voice);
  voice.start(start);
  voice.stop(end);
}

function play(noteIndex) {
  if (noteIndex === undefined && frame !== undefined) return stopAudio();
  stopAudio();
  composer?.stop();
  const status = $("#pitch");
  if (!window.AudioContext) {
    status.textContent = "Audio playback is unavailable in this browser.";
    return;
  }
  audio ??= new AudioContext();
  audio.resume().catch(() => {
    if (!status.isConnected) return;
    stopAudio();
    status.textContent = "Audio unavailable.";
  });
  const start = audio.currentTime + 0.025;
  if (noteIndex !== undefined) {
    const note = events[noteIndex];
    status.textContent = noteLabel(note);
    const duration = note.track.drums ? .18 : .7;
    schedule(note, beat => start + (beat - note.beat) * duration / note.duration);
    return;
  }
  $("#play").innerHTML = `${icon("stop")} Stop`;
  const clock = studyClock(currentScore());
  const timeAt = beat => start + clock.secondsAt(beat);
  for (const note of events) schedule(note, timeAt);
  const bars = [...root.querySelectorAll("[data-note]")];
  const roll = $("#roll"), viewport = roll.parentElement;
  viewport.scrollLeft = 0;
  function highlight() {
    if (!voices.size) return stopAudio();
    const beat = clock.beatAt(audio.currentTime - start);
    events.forEach((note, i) => {
      const sounding = beat >= note.beat && beat < note.beat + note.duration;
      bars[i].classList.toggle("sounding", sounding);
    });
    const x = roll.clientWidth * beat / currentScore().beats;
    if (x > viewport.scrollLeft + viewport.clientWidth - 30)
      viewport.scrollLeft = x - viewport.clientWidth / 4;
    frame = requestAnimationFrame(highlight);
  }
  highlight();
}

$("#export").onclick = () => download(library, "Songwriting Cards");
$("#prev").onclick = () => step(-1);
$("#next").onclick = () => step(1);
$("#draw").onclick = draw;
$("#reset").onclick = () => {
  deck.value = query.value = "";
  filter.value = view === views.cards ? "Original lists" : "";
  refresh();
};
$("#browse").onclick = () => toggleList($("#browse").getAttribute("aria-expanded") !== "true");
query.oninput = deck.onchange = filter.onchange = () => refresh();
for (const button of root.querySelectorAll("[data-view]")) {
  button.onclick = () => openView(button.dataset.view);
}
$("#results").onclick = (event) => {
  const item = event.target.closest("[data-index]");
  if (!item) return;
  toggleList(false);
  select(Number(item.dataset.index));
};
$("#detail").onchange = (event) => {
  if (event.target.id === "track") showTrack();
};
$("#detail").onclick = (event) => {
  const button = event.target.closest("button");
  if (!button) return;
  if (button.dataset.card) return openView("cards", button.dataset.card);
  if (button.dataset.note) return play(Number(button.dataset.note));
  if (button.id === "play") return play();
  if (button.id === "pin") return composer.pin(results[index].item.id);
  if (button.id === "one") {
    const card = results[index].item;
    download({ ...card, notes: notes.get(card.id) ?? [], study: studies.get(card.id) ?? null }, card.id);
  }
};
root.addEventListener("keydown", (event) => {
  if (event.altKey || event.metaKey || event.ctrlKey || event.target.matches("input, select")) return;
  if (!["ArrowLeft", "ArrowRight"].includes(event.key)) return;
  event.preventDefault();
  step(event.key === "ArrowLeft" ? -1 : 1);
});
window.addEventListener("pagehide", stopAudio);
// Composer can open a deep link before its shadow styles give the list a scroll area.
for (const sheet of root.querySelectorAll('link[rel="stylesheet"]')) {
  sheet.addEventListener("load", revealSelection, { once: true });
}
openView("cards");
return {
  stopAudio,
  show(id) {
    if (cards.has(id)) openView("cards", id);
    if ($("#pin")) $("#pin").textContent = `Pin to ${composer.destination()}`;
  },
};
}

const embedded = document.querySelector("#library");
if (embedded) mountCards(document, JSON.parse(embedded.textContent));
