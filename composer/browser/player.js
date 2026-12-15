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
  const clock = document.querySelector("#clock");
  if (clock) clock.textContent = "001:01:00";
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

export function audition(pitches, strum = false) {
  const time = start();
  pitches.forEach((pitch, i) => sound(pitch, time + (strum ? 0.04 * i : 0), time + 1.2, 88));
}

export function play(clip, bpm, lane, meter) {
  const time = start();
  const seconds = 60 / (bpm * clip.ppq);
  const ticksPerBeat = meter === 6 ? clip.ppq / 2 : clip.ppq;
  const keys = [...document.querySelectorAll("[data-key]")];
  const cells = [...document.querySelectorAll(`[data-lane="${lane}"][data-slot]`)];
  let next = 0, first = 0;
  document.body.classList.add("running");
  function schedule() {
    const horizon = (context.currentTime + 0.25 - time) / seconds;
    while (next < clip.events.length && clip.events[next][0] <= horizon) {
      const [on, off, pitch, velocity] = clip.events[next++];
      sound(pitch, time + on * seconds, time + off * seconds, velocity);
    }
  }
  function update() {
    const tick = (context.currentTime - time) / seconds;
    if (tick >= clip.ticks) return stop();
    const clock = document.querySelector("#clock");
    if (clock && tick >= 0) {
      const beat = tick / ticksPerBeat;
      const bar = String(1 + Math.floor(beat / meter)).padStart(3,"0");
      const count = String(1 + Math.floor(beat % meter)).padStart(2,"0");
      clock.textContent = `${bar}:${count}:${String(Math.floor(beat % 1 * 100)).padStart(2,"0")}`;
    }
    const current = clip.slotStarts.findLastIndex(t => t <= tick);
    cells.forEach(el => el.classList.toggle("playing", Number(el.dataset.slot) === current));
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
