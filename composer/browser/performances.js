import { esc, options } from "../ui.js";
import { icon } from "./appearance.js";
import { slot } from "./book.js";
import { localBank, importBank, readMidi } from "./performance-bank.js";
import { play, stop } from "./player.js";

const dialog = document.querySelector("#performances");
const find = selector => dialog.querySelector(selector);

function settings(style) {
  return style.midi
    ? { perform:true, performance:"import", midiName:style.name, midi:Array.from(style.midi) }
    : { perform:true, performance:style.id };
}

// Both the row and the enlarged roll show the engine's actual pitch, onset
// and release times, including the silence before/after the sounding notes.
function roll({ events, ticks, slotStarts }) {
  if (!events.length) return `<small>Silent</small>`;
  let low = 127, high = 0;
  for (const [, , pitch] of events) {
    low = Math.min(low, pitch);
    high = Math.max(high, pitch);
  }
  const x = tick => Math.round(800 * tick / ticks);
  const y = pitch => low === high ? 40 : 4 + Math.round(72 * (high - pitch) / (high - low));
  const notes = events.map(([on, off, pitch]) =>
    `M${x(on)} ${y(pitch)}h${Math.max(2, x(off) - x(on) - 1)}`).join("");
  const marks = slotStarts.slice(1).map(tick => `M${x(tick)} 0v80`).join("");
  return `<svg viewBox="0 0 800 80" preserveAspectRatio="none" aria-hidden="true">
    <path d="${marks}" stroke="var(--line)" stroke-width="2"/>
    <path d="${notes}" stroke="currentColor" stroke-width="4"/></svg>`;
}

function layout(lane, reference) {
  return `<div class="row performance-heading">
      <h2 id="performance-title">Performances</h2>
      <small>${esc(lane.name)}${reference ? " · Preview on a reference chord" : ""}</small>
      <button class="end" data-command="close">Back</button>
    </div>
    <div class="row performance-search">
      <input type="search" placeholder="Find a performance" aria-label="Find a performance" autofocus>
      <button data-command="midi">${icon("file_upload")}Import MIDI…</button>
      <button data-command="folder" title="Select the indexed Crest Local Bank folder">${icon("folder_open")}Open local bank…</button>
      <input hidden type="file" accept=".mid,.midi,audio/midi">
      <input hidden type="file" webkitdirectory multiple>
    </div>
    <div class="performance-library">
      <div class="families" role="group" aria-label="Performance families"></div>
      <div class="performance-results">
        <div class="row"><small id="style-count"></small>
          <select class="end" aria-label="Subgroup" hidden></select></div>
        <div class="styles"></div>
      </div>
    </div>
    <div class="performance-selection">
      <div class="roll"><div id="current-roll"></div><i></i></div>
      <div class="row"><strong></strong><button class="end" data-command="preview">${icon("play_arrow")}Audition</button>
        <button data-command="stop">Stop</button>
        <button data-command="apply" class="primary">Apply to ${esc(lane.name)}</button></div>
      <p role="status"></p>
    </div>`;
}

function row(style, index, selected) {
  return `<button data-index="${index}" aria-pressed="${selected}">
    <span class="thumbnail"></span><span>${esc(style.name)}</span><small>${esc(style.group || style.family)}</small>
    ${icon("play_arrow")}</button>`;
}

function familyButton(family, current) {
  return `<button data-family="${esc(family)}" aria-pressed="${current === family}">${esc(family || "All families")}</button>`;
}

function previewSelection(render, bpm, lane, apply) {
  const status = find('[role="status"]');
  let selected, clip;
  function select(style) {
    stop();
    selected = style;
    clip = null;
    find(".performance-selection strong").textContent = style?.name ?? "";
    find("#current-roll").replaceChildren();
    status.textContent = "";
    if (style) {
      try {
        clip = render(style);
        find("#current-roll").innerHTML = roll(clip);
      } catch (error) {
        status.textContent = error.message;
      }
    }
    find('[data-command="apply"]').disabled = !clip;
    find('[data-command="preview"]').disabled = !clip?.events.length;
  }

  function audition() {
    if (clip?.events.length) play(clip, bpm, lane, find(".roll i"));
  }

  function commit() {
    if (!clip) return;
    dialog.close();
    apply(settings(selected));
  }
  return { select, audition, commit, get current() { return selected; } };
}

function performanceList(render, selection, builtins) {
  const list = find(".styles"), families = find(".families");
  const search = find("input[type=search]"), subgroup = find("select");
  let local = [], styles = builtins, family = "", matches = [];

  // Only render visible patterns, even for a bank of thousands of MIDI files.
  const thumbnails = new IntersectionObserver(entries => {
    for (const { target, isIntersecting } of entries) {
      if (!isIntersecting || !list.contains(target)) continue;
      thumbnails.unobserve(target);
      try {
        target.querySelector(".thumbnail").innerHTML = roll(render(matches[target.dataset.index]));
      } catch {
        target.disabled = true;
        target.title = "Can't render this pattern on this lane.";
      }
    }
  }, { root:list, rootMargin:"100px" });

  function filter() {
    const term = search.value.trim().toLowerCase();
    matches = styles.filter(style =>
      (!family || family === style.family) && (!subgroup.value || subgroup.value === style.group) &&
      `${style.name} ${style.family} ${style.group ?? ""}`.toLowerCase().includes(term));
    if (!matches.includes(selection.current)) selection.select(matches[0]);
    find("#style-count").textContent = `${matches.length} ${matches.length === 1 ? "pattern" : "patterns"}`;
    thumbnails.disconnect();
    list.innerHTML = matches.map((style, i) => row(style, i, style === selection.current)).join("") ||
      "<p>No matching performances.</p>";
    for (const button of list.querySelectorAll("button")) thumbnails.observe(button);
    list.scrollTop = 0;
    list.querySelector('[aria-pressed="true"]')?.scrollIntoView({ block:"nearest" });
  }

  function showFamilies() {
    const names = [...new Set(styles.map(s => s.family))];
    families.innerHTML = (local.length ? `<div class="row">
      <button data-source="builtin" aria-pressed="${styles === builtins}">Built-in</button>
      <button data-source="local" aria-pressed="${styles === local}">Local</button></div>` : "") +
      ["", ...names].map(name => familyButton(name, family)).join("");
    families.querySelector('[data-family][aria-pressed="true"]')?.scrollIntoView({ block:"nearest", inline:"nearest" });
  }

  function collection(source, choice = "") {
    if (source !== styles) search.value = "";
    styles = source;
    family = choice;
    showFamilies();
    const groups = [...new Set(styles.filter(s => !family || s.family === family).map(s => s.group).filter(Boolean))];
    subgroup.hidden = !groups.length;
    subgroup.innerHTML = options([["", "All subgroups"], ...groups.map(g => [g, g])], "");
    filter();
  }

  function openLocal() {
    collection(local, local.some(s => s.family === "Performances") ? "Performances" : "");
  }

  search.oninput = filter;
  subgroup.onchange = filter;
  families.onclick = event => {
    const data = event.target.closest("button")?.dataset;
    if (data?.family !== undefined) collection(styles, data.family);
    if (data?.source === "local") openLocal();
    if (data?.source === "builtin") collection(builtins);
  };
  list.onclick = event => {
    const button = event.target.closest("button");
    if (!button || button.disabled) return;
    list.querySelector('[aria-pressed="true"]')?.setAttribute("aria-pressed", "false");
    button.setAttribute("aria-pressed", "true");
    selection.select(matches[button.dataset.index]);
    if (event.detail === 2) return selection.commit();
    selection.audition();
  };
  return {
    collection, disconnect: () => thumbnails.disconnect(),
    setBank(entries, saved) {
      if (saved && local.length) return;
      local = entries;
      if (!saved) return openLocal();
      // Restoring IndexedDB must not interrupt someone already browsing.
      if (selection.current !== saved || search.value || family) return showFamilies();
      if (saved.id === "block") return openLocal();
      const match = saved.midi && local.find(style => sameMidi(style, saved));
      if (match) {
        selection.select(match);
        return collection(local, match.family);
      }
      showFamilies();
    },
  };
}

function sameMidi(a, b) {
  return a.name === b.name && a.midi.length === b.midi.length && a.midi.every((byte, i) => b.midi[i] === byte);
}

function bindImports(engine, builtins, browser, selection) {
  const status = find('[role="status"]');
  const search = find("input[type=search]");
  const folder = find("[webkitdirectory]"), midi = find("[accept]");
  find('[data-command="folder"]').onclick = () => folder.click();
  find('[data-command="midi"]').onclick = () => midi.click();
  async function read(input) {
    if (!input.files.length) return;
    try {
      stop();
      if (input === folder) {
        status.textContent = "Reading local performances…";
        const result = await importBank(input.files, engine);
        if (!input.isConnected || !dialog.open) return;
        search.value = "";
        browser.setBank(result.entries);
        status.textContent = result.saved ? "" : "This bank is available for this session only.";
      } else {
        const file = input.files[0];
        const bytes = await readMidi(file, engine);
        if (!input.isConnected || !dialog.open) return;
        const style = { family:"Imported", name:file.name.slice(0, 120), midi:bytes };
        builtins.push(style);
        search.value = "";
        selection.select(style);
        browser.collection(builtins, "Imported");
        selection.audition();
      }
    } catch (error) {
      status.textContent = error.message;
    } finally {
      input.value = "";
    }
  }
  folder.onchange = () => read(folder);
  midi.onchange = () => read(midi);
}

export async function openPerformances({ book, engine, catalog }, index, renderClip, apply) {
  const lane = book.sketches[index];
  const reference = !lane.slots.some(c => c.pitches.length);
  const slots = reference ? [slot(engine.palette(lane, 0)[0], 8)] : lane.slots;
  const render = style => renderClip({ ...lane, slots, ...settings(style) });
  const builtins = [...catalog.styles];
  if (lane.midi) builtins.push({ family:"Imported", name:lane.midiName, midi:lane.midi });
  const saved = lane.performance === "import" ? builtins.at(-1) : builtins.find(s => s.id === lane.performance);
  dialog.innerHTML = layout(lane, reference);
  const selection = previewSelection(render, book.bpm, reference ? -1 : index, apply);
  const browser = performanceList(render, selection, builtins);
  bindImports(engine, builtins, browser, selection);
  find('[data-command="apply"]').onclick = selection.commit;
  find('[data-command="preview"]').onclick = selection.audition;
  find('[data-command="stop"]').onclick = stop;
  find('[data-command="close"]').onclick = () => dialog.close();
  const list = find(".styles");
  dialog.onclose = () => {
    if (dialog.open) return;
    stop();
    browser.disconnect();
    dialog.replaceChildren();
    dialog.onclose = null;
  };
  dialog.showModal();
  selection.select(saved);
  browser.collection(builtins);
  const restored = await localBank();
  if (dialog.open && list.isConnected && restored.length) browser.setBank(restored, saved);
}
