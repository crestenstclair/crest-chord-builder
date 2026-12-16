import { esc, options } from "../ui.js";
import { icon } from "./appearance.js";
import { slot } from "./book.js";
import { library, transcriptions, extraPatterns, localBank, importBank, importBands, instruments, readMidi, sameMidi } from "./performance-bank.js";
import { play, stop } from "./player.js";

const dialog = document.querySelector("#performances");
const find = selector => dialog.querySelector(selector);

function settings(style) {
  return style.midi
    ? { perform:true, performance:"import", midiName:style.name, midi:Array.from(style.midi),
        midiDrums:!!style.drums, midiPath:style.path?.join("/") || style.midiPath }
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
      <button data-command="bands" title="Choose a folder with Band / Song / Part / Section / Instrument subfolders">${icon("folder_open")}Open Bands…</button>
      <input hidden type="file" accept=".mid,.midi,audio/midi">
      <input hidden type="file" webkitdirectory multiple>
    </div>
    <div class="performance-library">
      <div class="performance-filters">
        <div class="sources" role="group" aria-label="Collections"></div>
        <div class="families" role="group" aria-label="Performance families"></div>
      </div>
      <div class="performance-results">
        <div class="row"><small id="style-count"></small>
          <select class="end" id="subgroup" aria-label="Subgroup" hidden></select></div>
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
  const detail = style.path?.join(" / ") || [style.family, style.group].filter(Boolean).join(" / ");
  return `<button data-index="${index}" aria-pressed="${selected}" title="${esc(detail)}">
    <span class="thumbnail"></span><span>${esc(style.name)}</span><small>${esc(style.path ? `${style.group} · ${style.path[1]}` : style.group || style.family)}</small>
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

function resultList(render, selection) {
  const list = find(".styles");
  let matches = [];

  // Only render visible patterns, even for a bank of thousands of MIDI files.
  const thumbnails = new IntersectionObserver(entries => {
    for (const { target, isIntersecting } of entries) {
      if (!isIntersecting || !list.contains(target)) continue;
      thumbnails.unobserve(target);
      if (target === list.lastElementChild) appendRows();
      try {
        target.querySelector(".thumbnail").innerHTML = roll(render(matches[target.dataset.index]));
      } catch {
        target.disabled = true;
        target.title = "Can't render this pattern on this lane.";
      }
    }
  }, { root:list, rootMargin:"100px" });

  function appendRows(selected = -1) {
    const start = list.childElementCount;
    const page = matches.slice(start, Math.max(start + 150, selected + 1));
    list.insertAdjacentHTML("beforeend", page.map((style, i) =>
      row(style, start + i, style === selection.current)).join(""));
    for (let i = start; i < list.childElementCount; i++) thumbnails.observe(list.children[i]);
  }

  function show(items) {
    matches = items;
    if (!matches.includes(selection.current)) selection.select(matches[0]);
    find("#style-count").textContent = `${matches.length} ${matches.length === 1 ? "pattern" : "patterns"}`;
    thumbnails.disconnect();
    list.replaceChildren();
    if (matches.length) appendRows(matches.indexOf(selection.current));
    else list.innerHTML = "<p>No matching performances.</p>";
    list.scrollTop = 0;
    list.querySelector('[aria-pressed="true"]')?.scrollIntoView({ block:"nearest" });
  }

  list.onclick = event => {
    const button = event.target.closest("button");
    if (!button || button.disabled) return;
    list.querySelector('[aria-pressed="true"]')?.setAttribute("aria-pressed", "false");
    button.setAttribute("aria-pressed", "true");
    selection.select(matches[button.dataset.index]);
    if (event.detail === 2) return selection.commit();
    selection.audition();
  };
  return { show, disconnect:() => thumbnails.disconnect() };
}

const bandExamples = library.filter(s => s.path);
const patterns = library.filter(s => !s.path);
const bandLevels = ["Bands", "Songs", "Parts", "Sections", "Instrument"];
const natural = new Intl.Collator(undefined, { numeric:true });

function bandOptions(styles, depth, current) {
  const values = new Set(styles.map(s => s.path[depth]).filter(Boolean));
  if (!values.size) return "";
  const choices = depth === 4 ? instruments.filter(i => values.has(i)) : [...values].sort(natural.compare);
  const label = bandLevels[depth] || `Folder ${depth - 4}`;
  const all = depth === 4 ? "All instruments" : `All ${depth < 4 ? label.toLowerCase() : "folders"}`;
  return `<label><small>${label}</small><select data-depth="${depth}" aria-label="${label}">
    ${options([["", all], ...choices.map(c => [c, c])], current)}</select></label>`;
}

function bandFilters(families, styles, path) {
  let controls = "";
  for (let i = 0; i <= path.length; i++) {
    controls += bandOptions(styles, i, path[i]);
    if (path[i]) styles = styles.filter(s => s.path[i] === path[i]);
  }
  families.innerHTML = controls + "<p>Choose a band and song. Pick the same part and section for matching instrument tracks.</p>";
  return styles;
}

function matchesQuery(style, term) {
  return !term || [style.name, style.family, style.group, ...style.path ?? [], ...style.moods ?? [], ...style.genres ?? []]
    .join(" ").toLowerCase().includes(term);
}

function performanceList(render, selection, builtins, local, bands, bundledBands) {
  const results = resultList(render, selection);
  const families = find(".families"), sources = find(".sources");
  const search = find("input[type=search]"), subgroup = find("#subgroup");
  let source = "All", styles = [], path = [];

  function filter() {
    const term = search.value.trim().toLowerCase();
    results.show(styles.filter(s => (!subgroup.value || s.group === subgroup.value) && matchesQuery(s, term)));
  }
  function collection(name, choices = []) {
    source = name;
    path = choices;
    const collections = {
      All:[...builtins, ...patterns, ...local, ...bands, ...bundledBands],
      Library:patterns, "Built-in":builtins, Bands:[...bands, ...bundledBands],
    };
    if (local.length) collections.Local = local;
    sources.innerHTML = Object.entries(collections).map(([key, values]) =>
      `<button data-source="${key}" aria-pressed="${key === source}">${key}<small aria-hidden="true">${values.length}</small></button>`).join("");
    styles = collections[source];
    subgroup.hidden = true;
    subgroup.replaceChildren();
    if (source === "Bands") {
      styles = bandFilters(families, styles, path);
    } else {
      const names = new Set(styles.filter(s => !s.path).map(s => s.family));
      const family = path[0] || "";
      families.innerHTML = ["", ...names].map(name => familyButton(name, family)).join("");
      if (family) styles = styles.filter(s => s.family === family);
      const groups = new Set(styles.filter(s => !s.path).map(s => s.group).filter(Boolean));
      subgroup.hidden = !groups.size;
      subgroup.innerHTML = options([["", "All subgroups"], ...[...groups].map(g => [g, g])], "");
    }
    filter();
  }
  function browse(name, choices) {
    if (name !== source) search.value = "";
    collection(name, choices);
  }
  sources.onclick = e => {
    const button = e.target.closest("button");
    if (button) browse(button.dataset.source);
  };
  families.onclick = e => {
    const button = e.target.closest("button");
    if (button) browse(source, [button.dataset.family]);
  };
  families.onchange = ({ target }) => {
    const depth = Number(target.dataset.depth);
    browse("Bands", path.slice(0, depth).concat(target.value || []));
    families.querySelector(`[data-depth="${depth}"]`).focus({ preventScroll:true });
    families.querySelector("label:last-of-type").scrollIntoView({ block:"nearest", inline:"nearest" });
  };
  search.oninput = subgroup.onchange = filter;
  return {
    collection, disconnect:results.disconnect,
    setBank(key, entries) {
      search.value = "";
      if (key === "bands") {
        bands = entries;
        browse("Bands");
      } else {
        local = extraPatterns(entries);
        browse(local.length ? "Local" : "Library");
      }
    },
  };
}

function bindImports(engine, builtins, browser, selection) {
  const status = find('[role="status"]');
  const search = find("input[type=search]");
  const folder = find("[webkitdirectory]"), midi = find("[accept]");
  for (const key of ["folder", "bands"]) find(`[data-command="${key}"]`).onclick = () => {
    folder.dataset.key = key;
    folder.click();
  };
  find('[data-command="midi"]').onclick = () => midi.click();
  async function read(input) {
    if (!input.files.length) return;
    try {
      stop();
      if (input === folder) {
        status.textContent = "Reading local performances…";
        const key = folder.dataset.key;
        const result = await (key === "bands" ? importBands : importBank)(input.files, engine);
        if (!input.isConnected || !dialog.open) return;
        search.value = "";
        browser.setBank(key, result.entries);
        status.textContent = [result.skipped ? `Skipped ${result.skipped} unreadable MIDI files.` : "",
          result.saved ? "" : "This bank is available for this session only."].join(" ").trim();
      } else {
        const file = input.files[0];
        const bytes = await readMidi(file, engine);
        if (!input.isConnected || !dialog.open) return;
        const style = { family:"Imported", name:file.name.slice(0, 120), midi:bytes };
        builtins.push(style);
        search.value = "";
        selection.select(style);
        browser.collection("Built-in", ["Imported"]);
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
  dialog.innerHTML = `<h2 id="performance-title">Performances</h2><p>Opening library…</p>`;
  const loading = dialog.firstChild;
  dialog.showModal();
  const [indexed, tracks, songs] = await Promise.all([localBank("local"), localBank("bands"), transcriptions()]);
  if (!dialog.open || !loading.isConnected) return;
  const local = extraPatterns(indexed);
  const bundledBands = [...songs ?? [], ...bandExamples];
  const builtins = [...catalog.styles];
  const imported = lane.midi && { family:"Imported", name:lane.midiName, midi:lane.midi,
    drums:lane.midiDrums, midiPath:lane.midiPath };
  const match = imported && [...tracks, ...bundledBands, ...patterns, ...local].find(s =>
    (!lane.midiPath || s.path?.join("/") === lane.midiPath) && sameMidi(s, imported));
  if (imported && !match) builtins.push(imported);
  const saved = lane.performance === "import" ? match || imported : builtins.find(s => s.id === lane.performance);
  dialog.innerHTML = layout(lane, reference);
  const selection = previewSelection(render, book.bpm, reference ? -1 : index, apply);
  const browser = performanceList(render, selection, builtins, local, tracks, bundledBands);
  bindImports(engine, builtins, browser, selection);
  find('[data-command="apply"]').onclick = selection.commit;
  find('[data-command="preview"]').onclick = selection.audition;
  find('[data-command="stop"]').onclick = stop;
  find('[data-command="close"]').onclick = () => dialog.close();
  dialog.onclose = () => {
    if (dialog.open) return;
    stop();
    browser.disconnect();
    dialog.replaceChildren();
    dialog.onclose = null;
  };
  find("input[type=search]").focus();
  selection.select(saved);
  if (saved.path) browser.collection("Bands", saved.path);
  else if (local.includes(saved)) browser.collection("Local", [saved.family]);
  else browser.collection("All");
  if (!songs) find('[role="status"]').textContent = "Couldn’t load song transcriptions. Reopen Perform to retry.";
}
