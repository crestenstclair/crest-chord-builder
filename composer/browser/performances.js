import { esc } from "../ui.js";
import { icon } from "./appearance.js";
import { slot } from "./book.js";
import { library, transcriptions, extraPatterns, localBank, importBank, importBands, readMidi, sameMidi } from "./performance-bank.js";
import { folderTree, foldersFor } from "./performance-folders.js";
import { play, stop } from "./player.js";

const dialog = document.querySelector("#performances");
const find = selector => dialog.querySelector(selector);
const bandPath = style => style.path ? style.path.join("/") || "." : style.midiPath;

function settings(style) {
  return style.midi
    ? { perform:true, performance:"import", midiName:style.name, midi:Array.from(style.midi),
        midiDrums:!!style.drums, midiPath:bandPath(style) }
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

function layout(lane) {
  return `<div class="row performance-heading">
      <h2 id="performance-title">Performances</h2>
      <small class="preview-label">${esc(lane.name)}</small>
      <button class="end" data-command="close">Back</button>
    </div>
    <div class="row performance-search">
      <input type="search" placeholder="Find a performance" aria-label="Find a performance" autofocus>
      <button data-command="midi">${icon("file_upload")}Import MIDI…</button>
      <button data-command="folder" title="Select the indexed Crest Local Bank folder">${icon("folder_open")}Open local bank…</button>
      <button data-command="bands" title="Choose a MIDI folder and browse all its subfolders">${icon("folder_open")}Open Bands…</button>
      <input hidden type="file" accept=".mid,.midi,audio/midi">
      <input hidden type="file" webkitdirectory multiple>
    </div>
    <div class="performance-library">
      <div class="performance-filters">
        <div class="sources" role="group" aria-label="Collections"></div>
        <div class="performance-folders" role="tree" aria-label="Performance folders"></div>
      </div>
      <div class="performance-results">
        <div class="results-heading">
          <div class="folder-path" role="group" aria-label="Folder path"></div>
          <small id="style-count"></small>
        </div>
        <div class="styles"></div>
      </div>
    </div>
    <div class="performance-selection">
      <button class="roll" aria-label="Play full performance" aria-describedby="roll-chords" title="Play the full performance from the beginning">
        <span class="roll-chords" id="roll-chords"></span><span id="current-roll"></span><i></i>
      </button>
      <div class="row"><button class="performance-name" aria-label="Play selected performance" aria-describedby="selected-pattern"
          title="Play the full performance"><strong id="selected-pattern"></strong></button>
        <button class="end" data-command="preview">${icon("play_arrow")}Play full</button>
        <button data-command="stop">Stop</button>
        <button data-command="apply" class="primary">Apply to ${esc(lane.name)}</button></div>
      <p role="status"></p>
    </div>`;
}

function row(style, index, selected) {
  const detail = foldersFor(style, "All").join(" / ");
  const subtitle = style.path ? [...new Set([style.group, style.path[1] || style.path[0]])].filter(Boolean).join(" · ") : style.group;
  return `<button data-index="${index}" aria-pressed="${selected}" title="3-second preview · ${esc(detail)}">
    <span class="thumbnail"></span><span>${esc(style.name)}</span><small>${esc(subtitle || style.family)}</small>
    ${icon("play_arrow")}</button>`;
}

function chordStrip(clip, names) {
  return names.map((name, i) => {
    const duration = (clip.slotStarts[i+1] ?? clip.ticks) - clip.slotStarts[i];
    return `<span style="flex-grow:${duration}" title="${esc(name)}">${esc(name)}</span>`;
  }).join("");
}

function previewSelection(render, lane, index, slots, apply) {
  const status = find('[role="status"]');
  const timeline = find(".roll"), chords = find(".roll-chords");
  const reference = slots !== lane.slots;
  const names = slots.map(s => s.pitches.length ? s.name : "Rest");
  let selected, clip;
  function select(style) {
    stop();
    selected = style;
    clip = null;
    find(".preview-label").textContent = lane.name;
    find(".performance-selection strong").textContent = style?.name ?? "";
    find("#current-roll").replaceChildren();
    chords.replaceChildren();
    chords.scrollLeft = 0;
    status.textContent = "";
    if (style) {
      try {
        clip = render(style, true);
        const original = bandPath(style);
        const labels = original ? clip.chords : names;
        if (labels?.length) chords.innerHTML = chordStrip(clip, labels);
        find("#current-roll").innerHTML = roll(clip);
        find(".preview-label").textContent = original
          ? `Original MIDI · ${+clip.bpm.toFixed(2)} BPM${labels?.length ? " · Estimated chords" : ""} · Apply uses sketch tempo`
          : lane.name + (reference ? " · Reference chord" : "") + " · Click a row for a 3s preview";
      } catch (error) {
        status.textContent = error.message;
      }
    }
    find('[data-command="apply"]').disabled = !clip;
    timeline.disabled = find(".performance-name").disabled = find('[data-command="preview"]').disabled = !clip?.events.length;
  }

  function audition({ sample = false } = {}) {
    if (clip?.events.length) play(clip, clip.bpm, reference || bandPath(selected) ? -1 : index, { roll:timeline, sample });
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
    selection.audition({sample:true});
  };
  return { show, disconnect:() => thumbnails.disconnect() };
}

const bandExamples = library.filter(s => s.path);
const patterns = library.filter(s => !s.path);

// Only the bundled instrument stems are known to be synchronized.
function matchingGuitar(style, bundled) {
  if (!style.id || !style.path?.length || style.group === "Guitar") return;
  const folder = style.path.slice(0, -1);
  return bundled.find(t => t.group === "Guitar" && t.path.length === style.path.length &&
    folder.every((part, i) => t.path[i] === part))?.midi;
}

function matchesQuery(style, term) {
  return !term || [style.name, style.family, style.group, ...style.path ?? [], ...style.moods ?? [], ...style.genres ?? []]
    .join(" ").toLowerCase().includes(term);
}

function performanceList(render, selection, builtins, local, bands, bundledBands) {
  const results = resultList(render, selection);
  const tree = find(".performance-folders"), crumbs = find(".folder-path");
  const search = find("input[type=search]"), sources = find(".sources");
  let source = "All", styles = [];

  function filter() {
    const term = search.value.trim().toLowerCase();
    results.show(term ? styles.filter(s => matchesQuery(s, term)) : styles);
  }
  function collection(name, choices = []) {
    if (name !== source) search.value = "";
    source = name;
    const collections = {
      All:[...builtins, ...patterns, ...local, ...bands, ...bundledBands],
      Library:patterns, "Built-in":builtins, Bands:[...bands, ...bundledBands],
    };
    if (local.length) collections.Local = local;
    sources.innerHTML = Object.entries(collections).map(([key, values]) =>
      `<button data-source="${key}" aria-pressed="${key === source}">${key}<small aria-hidden="true">${values.length}</small></button>`).join("");
    folderTree(tree, crumbs, source, collections[source], choices, items => {
      styles = items;
      filter();
    });
  }
  sources.onclick = e => {
    const button = e.target.closest("button");
    if (button) collection(button.dataset.source);
  };
  search.oninput = filter;
  return {
    collection, disconnect:results.disconnect,
    setBank(key, entries) {
      search.value = "";
      if (key === "bands") {
        bands = entries;
        collection("Bands");
      } else {
        local = extraPatterns(entries);
        collection(local.length ? "Local" : "Library");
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
  const render = (style, selected = false) => {
    if (!bandPath(style)) return renderClip({ ...lane, slots, ...settings(style) });
    const guitar = selected ? matchingGuitar(style, bundledBands) : undefined;
    const clip = engine.previewBand(style.midi, !!style.drums, selected, guitar);
    if (clip.error) throw new Error(clip.error);
    return clip;
  };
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
    (!lane.midiPath || bandPath(s) === lane.midiPath) && sameMidi(s, imported));
  if (imported && !match) builtins.push(imported);
  const saved = lane.performance === "import" ? match || imported : builtins.find(s => s.id === lane.performance);
  dialog.innerHTML = layout(lane);
  const selection = previewSelection(render, lane, index, slots, apply);
  const browser = performanceList(render, selection, builtins, local, tracks, bundledBands);
  bindImports(engine, builtins, browser, selection);
  find('[data-command="apply"]').onclick = selection.commit;
  for (const control of dialog.querySelectorAll('.roll, .performance-name, [data-command="preview"]'))
    control.onclick = () => selection.audition();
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
  if (saved?.path) browser.collection("Bands", saved.path);
  else if (local.includes(saved)) browser.collection("Local", foldersFor(saved, "Local"));
  else if (patterns.includes(saved)) browser.collection("Library", foldersFor(saved, "Library"));
  else browser.collection("All");
  if (!songs) find('[role="status"]').textContent = "Couldn’t load song transcriptions. Reopen Perform to retry.";
}
