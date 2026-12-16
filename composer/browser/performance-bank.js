import patterns from "./patterns.json" with { type: "json" };

// Keep the shared MIDI out of song state until a particular pattern is applied.
function unpack({ midi, ...style }) {
  const bytes = Uint8Array.fromBase64 ? Uint8Array.fromBase64(midi) : Uint8Array.from(atob(midi), c => c.charCodeAt(0));
  return { ...style, drums:style.path?.[4] === "Drums", midi:bytes };
}
export const library = patterns.map(unpack);
export const instruments = ["Guitar", "Bass", "Drums", "Other"];
const banks = new Map();

// Load the same archive as the plug-in, once, on first opening Perform.
async function loadTranscriptions() {
  const response = await fetch(new URL("./bands.gz", import.meta.url));
  if (!response.ok) throw new Error(`Bands: HTTP ${response.status}`);
  const json = response.body.pipeThrough(new DecompressionStream("gzip"));
  return (await new Response(json).json()).map(unpack);
}

let bundled;
export function transcriptions() {
  return bundled ??= loadTranscriptions().catch(() => {
    bundled = undefined; // Retry on next open; other libraries still work offline.
    return null;
  });
}

export function sameMidi(a, b) {
  return a.name === b.name && !!a.drums === !!b.drums &&
    a.midi.length === b.midi.length && a.midi.every((byte, i) => b.midi[i] === byte);
}

// Older browsers may already have the entire library in IndexedDB.
const byName = Map.groupBy(library, style => style.name);
export function extraPatterns(entries) {
  return entries.filter(style => !byName.get(style.name)?.some(item =>
    style.family === item.family && style.group === item.group && sameMidi(style, item)));
}

function bankTransaction(key, entries) {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open("crest-composer.performance-bank", 1);
    request.onupgradeneeded = () => request.result.createObjectStore("banks");
    request.onerror = () => reject(request.error);
    request.onsuccess = () => {
      const db = request.result;
      try {
        const tx = db.transaction("banks", entries ? "readwrite" : "readonly");
        const store = tx.objectStore("banks");
        const data = entries ? store.put(entries, key) : store.get(key);
        tx.oncomplete = () => resolve(entries ?? data.result ?? []);
        tx.onabort = () => reject(tx.error);
      } catch (error) {
        reject(error);
      } finally {
        db.close();
      }
    };
  });
}

export function localBank(key) {
  if (!banks.has(key)) banks.set(key, bankTransaction(key).catch(() => []));
  return banks.get(key);
}

async function saveBank(key, entries) {
  banks.set(key, Promise.resolve(entries));
  const saved = await bankTransaction(key, entries).then(() => true, () => false);
  return { entries, saved };
}

export async function readMidi(file, engine, drums = false) {
  if (file.size > 128 * 1024) throw new Error("Use a MIDI template under 128 KB.");
  const midi = new Uint8Array(await file.arrayBuffer());
  const problem = engine.checkMidi(midi, drums);
  if (problem) throw new Error(problem);
  return midi;
}

function motionFile(byPath, { name, family, group = "", midi }) {
  const file = byPath.get(midi);
  if (!file || !/^motions\/[^/]+\.mid$/i.test(midi) || ![name, family, group].every(s => typeof s === "string")
      || !name.trim() || name.length > 120 || !family.trim())
    throw new Error("Invalid or missing motion in Local Bank. Check the indexed folder.");
  return file;
}

export async function importBank(files, engine) {
  const byPath = new Map(Array.from(files, file => [file.webkitRelativePath.split("/").slice(1).join("/"), file]));
  const index = byPath.get("index.json");
  if (!index || index.size > 4 * 1024 * 1024)
    throw new Error("Select the Crest Local Bank folder containing index.json and motions/.");
  const { version, motions } = JSON.parse(await index.text());
  if (version !== 1 || !Array.isArray(motions) || !motions.length || motions.length > 10000)
    throw new Error("Invalid Crest bank index.");

  const entries = [];
  let bytes = 0;
  for (const motion of motions) {
    const file = motionFile(byPath, motion);
    const { name, family, group = "" } = motion;
    bytes += file.size;
    if (bytes > 32 * 1024 * 1024) throw new Error("Use a local bank under 32 MB.");
    entries.push({ name, family, group, midi: await readMidi(file, engine) });
  }
  entries.sort((a, b) => a.group.localeCompare(b.group) || a.name.localeCompare(b.name, undefined, { numeric:true }));
  return saveBank("local", entries);
}

function bandTrack(file) {
  const path = file.webkitRelativePath.split("/").slice(1);
  const leaf = path.pop();
  if (path.length < 4 || !/\.midi?$/i.test(leaf) || leaf.startsWith(".") || path.some(p => p.startsWith("."))) return;
  const name = leaf.replace(/\.midi?$/i, "").trim().slice(0, 120);
  if (!name) return;
  // Both Section/Guitar.mid and Section/Guitar/Take 2/Riff.mid are valid.
  const instrument = (path[4] || name).toLowerCase();
  const group = instruments.find(label => label.toLowerCase() === instrument);
  if (group) path[4] = group;
  else path.splice(4, 0, "Other");
  return { name, path, group:path[4], family:"Bands", drums:path[4] === "Drums" };
}

export async function importBands(files, engine) {
  const entries = [];
  let bytes = 0, skipped = 0;
  for (const file of files) {
    const track = bandTrack(file);
    if (!track) continue;
    bytes += file.size;
    if (entries.length >= 10000 || bytes > 32 * 1024 * 1024)
      throw new Error("Use a Bands folder with up to 10,000 MIDI files and 32 MB.");
    try {
      entries.push({ ...track, midi:await readMidi(file, engine, track.drums) });
    } catch {
      skipped++;
    }
  }
  if (!entries.length) throw new Error("Choose a Bands folder with MIDI under Band / Song / Part / Section / Instrument.");
  return { ...await saveBank("bands", entries), skipped };
}
