import { esc, options } from "../ui.js";
import { SCALES } from "../music.js";
import { meters, modes, newBook } from "./book.js";
import { appearance, cycleScene, icon, paintTheme, panorama, randomTitle, scenes, themes, themePreview, themeStart } from "./appearance.js";

function choices(name, label, values, selected) {
  const items = values.map(([value, title]) => `<label><input type="radio" name="${name}" value="${value}"
    ${value === selected ? "checked" : ""}><span>${title}</span></label>`);
  return `<fieldset class="song-${name}"><legend>${label}</legend>${items.join("")}</fieldset>`;
}

function harmonySettings(lane, creating) {
  const keys = "C C# D Eb E F F# G Ab A Bb B".split(" ").map((name, i) => [i, name]);
  const scales = [0, 5, 7, 1, 2, 3, 4, 6].map(i => [i, SCALES[modes[i]].name]);
  return `${choices("key", creating ? "Key" : `Key · ${esc(lane.name)}`, keys, lane.tonic % 12)}
    ${choices("scale", "Scale", scales, lane.mode)}
    ${creating ? "" : `<div class="register-settings">
      ${choices("octave", "Octave", [[2,"2"],[3,"3"],[4,"4"]], Math.floor(lane.tonic / 12) - 1)}
      <small>Existing chords keep their pitches.</small></div>`}`;
}

function clockSettings(book) {
  return `<div class="clock-settings">
      <fieldset><legend>Tempo</legend><button type="button" data-step="-1" aria-label="Slower">−</button>
      <input type="number" name="bpm" required min="20" max="400" value="${book.bpm}" aria-label="Tempo in BPM">
      <button type="button" data-step="1" aria-label="Faster">+</button></fieldset>
      ${choices("meter", "Time signature", meters, book.meter)}
    </div>`;
}

function gallery(view, showThemes) {
  const indexes = showThemes ? themes.map((_, i) => themeStart(i))
    : [...Array.from({length: 8}, (_, i) => themeStart(view.theme) + i), ...Array.from({length: 31}, (_, i) => i)];
  return indexes.map(index => {
    const theme = showThemes ? Math.floor((index - 31) / 8) : view.theme;
    const label = showThemes ? themes[theme][0] : scenes[index];
    const active = showThemes ? theme === view.theme : index === view.scene;
    const preview = { ...view, theme, scene:index };
    return `<button type="button" data-scene="${index}" data-theme-index="${theme}" aria-pressed="${active}" aria-label="${label}">
      ${showThemes ? themePreview(preview) : panorama(preview) + label}</button>`;
  }).join("");
}

function appearanceControls(view) {
  return `<div class="banner-preview">
    <button type="button" data-cycle="-1" aria-label="Previous banner">‹</button>${panorama(view)}
    <button type="button" data-cycle="1" aria-label="Next banner">›</button></div>
    <div class="appearance-controls">
      <label>Theme<select aria-label="Theme" name="palette">${options(themes.map(([s], i) => [i,s]), view.theme)}</select></label>
      <label>Banner<select aria-label="Banner" name="scene">${options(scenes.map((s, i) => [i,s]), view.scene)}</select></label>
      <button type="button" data-shuffle aria-label="Random banner" title="Random banner">${icon("shuffle")}</button>
      <button type="button" data-toggle>${icon(view.light ? "dark_mode" : "light_mode")}${view.light ? "Dark" : "Light"}</button>
    </div>`;
}

// All controls operate on a draft until the form is submitted, including theme previews.
export function songDialog(mode, current, accept) {
  const dialog = document.querySelector("#song");
  const creating = mode === "new";
  const draft = creating ? newBook() : current;
  const lane = draft.sketches[draft.active];
  const view = appearance(current.appearance);
  if (creating) {
    draft.title = "Untitled";
    view.scene = themeStart(view.theme);
  }
  let section = "harmony";
  dialog.innerHTML = `<form>
    <div class="row"><h2 id="song-heading">${creating ? "New song" : "Song"}</h2><button type="button" class="end" data-cancel aria-label="Close">${icon("close")}</button></div>
    <div id="song-art"></div>
    <div><label class="song-label" for="song-name">Song name</label><div class="row song-name">
      <input id="song-name" name="title" maxlength="120" value="${esc(draft.title)}" autofocus>
      <button type="button" data-random>${icon("shuffle")}Random title</button></div></div>
    ${creating ? "" : `<div class="song-sections" role="group" aria-label="Song settings">
      <button type="button" data-section="harmony">Key & scale</button>
      <button type="button" data-section="banners">Banners</button>
      <button type="button" data-section="themes">Themes</button>
    </div>`}
    <div class="song-harmony">${harmonySettings(lane, creating)}${creating ? clockSettings(draft) : ""}</div>
    ${creating ? "" : '<div class="scene-gallery" hidden></div>'}
    <div class="row song-footer">${creating ? "<small>▦  7 empty lanes</small>" : ""}
      <button type="button" class="end" data-cancel>Cancel</button>
      <button class="primary" type="submit">${creating ? "Create song" : "Apply"}</button></div>
  </form>`;
  const form = dialog.querySelector("form");
  const input = form.elements;
  function preview() {
    paintTheme(dialog, view);
    form.querySelector("#song-art").innerHTML = appearanceControls(view);
    if (creating) return;
    for (const button of form.querySelectorAll("[data-section]"))
      button.setAttribute("aria-pressed", button.dataset.section === section);
    const grid = form.querySelector(".scene-gallery");
    form.querySelector(".song-harmony").hidden = section !== "harmony";
    grid.hidden = section === "harmony";
    grid.classList.toggle("themes", section === "themes");
    if (!grid.hidden) grid.innerHTML = gallery(view, section === "themes");
  }
  form.onchange = ({target}) => {
    if (target.name === "palette") {
      view.theme = +target.value;
      view.scene = themeStart(view.theme);
    } else if (target.name === "scene") view.scene = +target.value;
    else return;
    preview();
    input[target.name].focus();
  };
  form.onclick = event => {
    const button = event.target.closest('button[type="button"]');
    if (!button) return;
    const data = button.dataset;
    if ("cancel" in data) return dialog.close();
    if ("random" in data) { input.title.value = randomTitle(input.title.value); return; }
    if (data.step) return input.bpm.stepUp(+data.step);
    if (data.section) section = data.section;
    if ("toggle" in data) view.light = !view.light;
    if (data.cycle) view.scene = cycleScene(view.scene, +data.cycle);
    if ("shuffle" in data) view.scene = cycleScene(view.scene, 1 + Math.floor(Math.random() * (view.scene < 31 ? 30 : 7)));
    if (data.scene) Object.assign(view, { scene:+data.scene, theme:+data.themeIndex });
    preview();
    if (data.section) return;
    const selector = data.scene ? `[data-scene="${data.scene}"]` : data.cycle ? `[data-cycle="${data.cycle}"]`
      : "shuffle" in data ? "[data-shuffle]" : "[data-toggle]";
    form.querySelector(selector)?.focus({ preventScroll:true });
  };
  form.onsubmit = event => {
    event.preventDefault();
    const song = { title:input.title.value.trim() || "Untitled", appearance:view };
    const octave = creating ? 3 : +input.octave.value;
    const scale = { tonic:(octave + 1) * 12 + Number(input.key.value), mode:+input.scale.value };
    dialog.close();
    if (!creating) {
      const original = appearance(current.appearance);
      const sameAppearance = view.theme === original.theme && view.scene === original.scene && view.light === original.light;
      if (sameAppearance && song.title === current.title && scale.tonic === lane.tonic && scale.mode === lane.mode) return;
      return accept(song, scale);
    }
    Object.assign(draft, song, { bpm:+input.bpm.value, meter:+input.meter.value });
    for (const row of draft.sketches) Object.assign(row, scale);
    accept(draft);
  };
  preview();
  dialog.showModal();
  input.title.select();
  dialog.scrollTop = 0;
}
