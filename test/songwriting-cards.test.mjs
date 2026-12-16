import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import test from "node:test";

const directory = new URL("../songwriting-cards/", import.meta.url);
const library = JSON.parse(await readFile(new URL("songwriting-cards.json", directory), "utf8"));
const glossary = library.cards.filter(card => card.collection === "Glossary");
const studies = new Map(library.studies.map(study => [study.cardId, study]));

test("every glossary entry has its own listening example, playable score and MIDI file", async () => {
  assert.equal(glossary.length, 142);
  const recordings = new Set();
  for (const card of glossary) {
    const study = studies.get(card.id);
    assert.ok(card.description && study?.exercise && study.listenFor, card.title);
    assert.notEqual(study.exercise, card.tryIt, card.title);
    assert.equal(study.id, card.sourceId);
    assert.ok(study.score?.tracks.length && study.score.tempo > 0, card.title);
    study.score.tracks.forEach(track => {
      assert.ok(track.notes.length, card.title);
      assert.ok(track.notes.every(n => n.beat >= 0 && n.duration > 0 && n.velocity > 0 &&
        n.beat + n.duration <= study.score.beats + 1e-6), card.title);
    });
    const midi = await readFile(new URL(`study-midi/${study.midiFile}`, directory));
    assert.equal(midi.toString("ascii", 0, 4), "MThd");
    recordings.add(midi.toString("base64"));
  }
  assert.equal(recordings.size, glossary.length);
});

test("glossary demonstrations retain musically significant timing and expression", () => {
  const score = id => studies.get(id).score;
  assert.equal(score("K233").beats, 32 * 4); // Full AABA form
  assert.equal(score("K234").beats, 12 * 4);
  assert.deepEqual(score("K143").tracks.map(t => t.notes.slice(0, 4).map(n => n.beat)),
    [[0, 1, 2, 3], [0, 2/3, 4/3, 2]]);
  const swell = score("K200").tracks[0];
  assert.equal(swell.notes.length, 2);
  assert.deepEqual(swell.expression.filter(([, level]) => level === 127).map(([beat]) => beat), [2, 7.25]);
  const vibrato = score("K209").tracks[0].bend;
  assert.ok(vibrato.every(([beat, value]) => beat >= 2 || value === 0));
  assert.ok(vibrato.some(([, value]) => value < 0) && vibrato.some(([, value]) => value > 0));
});
