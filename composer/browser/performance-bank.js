// Only the selected template goes into a song. The optional VST bank stays
// in this browser, separate from both the project and the published bundle.
let bank;

function bankTransaction(entries) {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open("crest-composer.performance-bank", 1);
    request.onupgradeneeded = () => request.result.createObjectStore("banks");
    request.onerror = () => reject(request.error);
    request.onsuccess = () => {
      const db = request.result;
      try {
        const tx = db.transaction("banks", entries ? "readwrite" : "readonly");
        const store = tx.objectStore("banks");
        const data = entries ? store.put(entries, "local") : store.get("local");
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

export function localBank() {
  return bank ??= bankTransaction().catch(() => []);
}

export async function readMidi(file, engine) {
  if (file.size > 128 * 1024) throw new Error("Use a MIDI template under 128 KB.");
  const midi = new Uint8Array(await file.arrayBuffer());
  const problem = engine.checkMidi(midi);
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
  bank = Promise.resolve(entries);
  const saved = await bankTransaction(entries).then(() => true, () => false);
  return { entries, saved };
}
