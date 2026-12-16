// Use the same native tick plan for the piano, transport and MIDI file.
let context, animation, timer;
const sounding = new Set();

export function stop() {
  clearInterval(timer);
  cancelAnimationFrame(animation);
  for (const voice of sounding) voice.stop();
  sounding.clear();
  document.querySelectorAll(".playing").forEach(el => el.classList.remove("playing"));
  document.body.classList.remove("running");
}

function start() {
  stop();
  context ??= new AudioContext();
  context.resume();
  return context.currentTime + 0.025;
}

function sound(pitch, time, end, velocity) {
  if (end <= context.currentTime) return;
  const voice = context.createOscillator();
  const gain = context.createGain();
  voice.frequency.value = 440 * 2 ** ((pitch - 69) / 12);
  voice.type = "triangle";
  const attack = Math.min(0.01, (end - time) / 4);
  gain.gain.setValueAtTime(0, time);
  gain.gain.linearRampToValueAtTime(velocity / 1150, time + attack);
  gain.gain.exponentialRampToValueAtTime(0.016, end - attack);
  gain.gain.linearRampToValueAtTime(0, end);
  voice.connect(gain).connect(context.destination);
  voice.start(time);
  voice.stop(end);
  sounding.add(voice);
  voice.onended = () => sounding.delete(voice);
}

// Audition kit keys with short synthesized hits rather than pitched chords.
let noise;
function drum(key, time, end, velocity, cutoff = Infinity) {
  if (end <= context.currentTime) return;
  const kick = key === 35 || key === 36;
  const tom = [41, 43, 45, 47, 48, 50].includes(key);
  const metallic = key >= 42 && !tom;
  const decay = key === 42 ? .055 : metallic ? .28 : .15;
  const gain = context.createGain();
  gain.gain.setValueAtTime(velocity / (kick || tom ? 440 : 620), time);
  gain.gain.exponentialRampToValueAtTime(.0001, time + decay);
  gain.connect(context.destination);
  let hit;
  if (kick || tom) {
    hit = context.createOscillator();
    const hz = kick ? 48 : 100 * 2 ** ((key - 41) / 12);
    hit.frequency.setValueAtTime(hz * 3, time);
    hit.frequency.exponentialRampToValueAtTime(hz, time + .045);
    hit.connect(gain);
  } else {
    if (!noise) {
      noise = context.createBuffer(1, Math.ceil(context.sampleRate * .3), context.sampleRate);
      const samples = noise.getChannelData(0);
      for (let i = 0; i < samples.length; i++) samples[i] = Math.random() * 2 - 1;
    }
    hit = context.createBufferSource();
    hit.buffer = noise;
    const filter = context.createBiquadFilter();
    filter.type = metallic ? "highpass" : "bandpass";
    filter.frequency.value = metallic ? 6600 : 1450;
    hit.connect(filter).connect(gain);
  }
  hit.start(time);
  hit.stop(Math.min(time + decay, cutoff));
  sounding.add(hit);
  hit.onended = () => sounding.delete(hit);
}

export function audition(pitches, strum = false) {
  const time = start();
  pitches.forEach((pitch, i) => sound(pitch, time + (strum ? 0.04 * i : 0), time + 1.2, 88));
}

export function playSlot(clip, lane, slot) {
  const start = clip.slotStarts[slot];
  const end = clip.slotStarts[slot + 1] ?? clip.ticks;
  const events = [];
  for (const [on, off, pitch, velocity] of clip.events) {
    if (on >= end) break;
    if (off <= start) continue;
    // A recorded part can sustain across the boundary without a new attack.
    events.push([Math.max(on, start), Math.min(off, end), pitch, velocity]);
  }
  if (!events.length) return stop();
  play({ ...clip, events, ticks:end }, clip.bpm, lane, { sample:true });
}

export function play(clip, bpm, lane, { roll, sample = false } = {}) {
  const strike = clip.drums ? drum : sound;
  const seconds = 60 / (bpm * clip.ppq);
  // Keep the roll on the full timeline, even when sampling a late first attack.
  const from = sample && clip.events.length ? clip.events[0][0] : 0;
  const until = sample ? Math.min(clip.ticks, from + 3 / seconds) : clip.ticks;
  const time = start() - from * seconds;
  const cutoff = time + until * seconds;
  const playhead = roll?.querySelector("i");
  const labels = roll?.querySelectorAll(".roll-chords span");
  const keys = [...document.querySelectorAll("[data-key]")];
  const cells = [...document.querySelectorAll(`[data-lane="${lane}"][data-slot]`)];
  let next = 0, first = 0, previous = -1;
  document.body.classList.add("running");
  function schedule() {
    const horizon = (context.currentTime + 0.25 - time) / seconds;
    while (next < clip.events.length && clip.events[next][0] < until && clip.events[next][0] <= horizon) {
      const [on, off, pitch, velocity] = clip.events[next++];
      strike(pitch, time + on * seconds, Math.min(time + off * seconds, cutoff), velocity, cutoff);
    }
  }
  function update() {
    const tick = Math.max(from, (context.currentTime - time) / seconds);
    if (tick >= until) return stop();
    if (playhead) playhead.style.left = `${100 * tick / clip.ticks}%`;
    const current = clip.slotStarts.findLastIndex(t => t <= tick);
    if (current !== previous) {
      cells.forEach(el => el.classList.toggle("playing", Number(el.dataset.slot) === current));
      labels?.[previous]?.classList.remove("playing");
      labels?.[current]?.classList.add("playing");
      labels?.[current]?.scrollIntoView({block:"nearest", inline:"nearest"});
      previous = current;
    }
    while (first < next && clip.events[first][1] <= tick) first++;
    const notes = clip.events.slice(first, next).filter(([on, off]) => on <= tick && off > tick);
    keys.forEach(key => key.classList.toggle("playing", notes.some(n => n[2] === Number(key.dataset.key))));
    animation = requestAnimationFrame(update);
  }
  schedule();
  timer = setInterval(schedule, 50);
  update();
}

window.addEventListener("pagehide", stop);
