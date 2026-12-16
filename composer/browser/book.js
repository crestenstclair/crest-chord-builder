import { chordName, mod12, previewPitches, soundingNotes, unique } from "../music.js";
import { getPlayableFingering, parseProject, createProject, makePart, id, setFingering } from "../project.js";
import { playingTuning } from "../fingering-settings.js";
import { appearance } from "./appearance.js";

export const tuning = [40, 45, 50, 55, 59, 64];
export const modes = ["major", "dorian", "phrygian", "lydian", "mixolydian", "minor", "locrian", "harmonic"];
export const storageKey = "crest-composer.book.v1";
export const slotCount = 8;
export const mainTrack = 7;
export const meters = [[4, "4/4"], [3, "3/4"], [6, "6/8"], [5, "5/4"]];
export const rest = () => ({ name: "Rest", root: 0, pitches: [], quarterBars: 4 });
export const emptyGrip = () => tuning.map(() => -1);
export const laneName = i => i === mainTrack ? "Main Track" : `Sketch ${i + 1}`;
export const standaloneBand = lane => !lane.slots.length && lane.perform && lane.performance === "import" && !!lane.midiPath;
export const hasContent = lane => lane.slots.length > 0 || standaloneBand(lane);
export const audible = lane => standaloneBand(lane) || lane.slots.some(slot => slot.pitches.length);
export const slot = ({ name, root, pitches }, quarterBars = 4) => ({ name, root, pitches, quarterBars });

export function newBook() {
  return {
    format: "crest-composer", version: 1, title: "Crest sketchbook", bpm: 90, meter: 4, active: 0,
    sketches: Array.from({ length: mainTrack + 1 }, (_, i) => ({
      name: laneName(i), tonic: 57, mode: 5, slots: [], performance: "block",
      perform: true, groupVoices: false, speed: 1, swing: 50,
    })),
  };
}

export function putSlot(lane, index, item) {
  if (index < 0 || index >= slotCount) throw new Error("This sketch has eight slots. Choose another row.");
  while (lane.slots.length < index) lane.slots.push(rest());
  lane.slots[index] = item;
}

const range = (n, min, max) => Number.isInteger(n) && n >= min && n <= max;
const text = s => typeof s === "string" && s.trim() && s.length <= 120;

function readSlot(value) {
  const { pitches, root, name, quarterBars, grip } = value;
  if (!Array.isArray(pitches) || pitches.length > 16 || !range(root, 0, 127) ||
      !range(quarterBars, 1, 16) || !text(name) ||
      !pitches.every((p, i) => range(p, 0, 127) && (!i || pitches[i-1] < p)))
    throw new Error("Invalid chord, pitch or duration.");
  const item = slot(value, quarterBars);
  if (grip !== undefined) {
    if (!pitches.length || !Array.isArray(grip) || grip.length !== 6 ||
        !grip.every(f => range(f, -1, 24)) || !grip.some(f => f >= 0))
      throw new Error("Invalid guitar grip.");
    item.grip = grip;
  }
  return item;
}

function readLane(value, engine, styles) {
  const { name, tonic, mode, performance, perform, groupVoices, speed, swing, card, midi, midiName } = value;
  if (!text(name) || !range(tonic, 36, 71) || !range(mode, 0, 7) ||
      !Array.isArray(value.slots) || value.slots.length > slotCount ||
      typeof perform !== "boolean" || typeof groupVoices !== "boolean" ||
      ![0.5, 1, 2].includes(speed) || !range(swing, 50, 75) ||
      (performance !== "import" && !styles.some(style => style.id === performance)))
    throw new Error("Invalid sketch settings.");
  const lane = { name, tonic, mode, performance, perform, groupVoices, speed, swing, slots: value.slots.map(readSlot) };
  if (typeof card === "string" && /^K\d{3}$/.test(card)) lane.card = card;
  if (performance === "import" || midi) {
    if (!text(midiName) || !Array.isArray(midi) || midi.length > 131072 || !midi.every(n => range(n, 0, 255)))
      throw new Error("Invalid MIDI performance.");
    const problem = engine.checkMidi(midi, value.midiDrums === true);
    if (problem) throw new Error(problem);
    Object.assign(lane, { midi, midiName });
    if (value.midiDrums === true) lane.midiDrums = true;
    if (typeof value.midiPath === "string" && value.midiPath) lane.midiPath = value.midiPath.slice(0, 4096);
  }
  return lane;
}

export function readBook(input, engine, styles) {
  const data = JSON.parse(input);
  if (data.format === "crest-chord-builder") return fromGuitarProject(parseProject(input));
  const { title, bpm, meter, active, sketches } = data;
  if (data.format !== "crest-composer" || data.version !== 1 || !text(title) ||
      !range(bpm, 20, 400) || !meters.some(([id]) => id === meter) || !range(active, 0, mainTrack) ||
      !Array.isArray(sketches) || sketches.length !== mainTrack + 1)
    throw new Error("Expected a Crest Composer sketchbook or a Chord Builder project.");
  const book = { ...newBook(), title, bpm, meter, active, sketches: sketches.map(lane => readLane(lane, engine, styles)) };
  if (data.appearance) book.appearance = appearance(data.appearance);
  return book;
}

export function builderChord(item) {
  const root = mod12(item.root);
  const chord = {
    id: id(), root, intervals: unique(item.pitches.map(p => mod12(p - root))),
    bass: mod12(item.pitches[0]), label: "", fingerings: {},
  };
  if (item.grip) setFingering(chord, tuning, item.grip);
  return chord;
}

export function fromBuilderChord(chord, guitar = { strings: tuning }) {
  const grip = getPlayableFingering(chord, guitar);
  const pitches = grip ? unique(soundingNotes(playingTuning(guitar), grip)) : previewPitches(chord);
  const item = slot({ name: chord.label || chordName(chord), root: 48 + chord.root, pitches });
  if (grip && playingTuning(guitar).join() === tuning.join()) item.grip = grip;
  return item;
}

function fromGuitarProject(project) {
  if (project.parts.length > 8) throw new Error("Import up to eight guitar parts at once.");
  const book = newBook();
  book.title = project.title;
  project.parts.forEach((part, i) => {
    const mode = modes.indexOf(part.scale);
    if (mode < 0 || part.chords.length > 8)
      throw new Error(`${part.name}: choose a Composer scale and at most eight chords.`);
    const guitar = project.guitars.find(item => item.id === part.guitarId);
    Object.assign(book.sketches[i], { name: part.name, tonic: 48 + part.root, mode,
      slots: part.chords.map(chord => fromBuilderChord(chord, guitar)) });
  });
  return book;
}

export function guitarProject(book) {
  const project = createProject();
  project.title = book.title;
  project.parts = [];
  for (const lane of book.sketches) {
    const chords = lane.slots.filter(item => item.pitches.length).map(builderChord);
    if (!chords.length) continue;
    project.parts.push({ ...makePart(project.guitars[0].id), name: lane.name,
      root: lane.tonic % 12, scale: modes[lane.mode], chords });
  }
  if (!project.parts.length) throw new Error("Add a chord to export guitar parts.");
  return parseProject(project);
}
