import { cp, mkdir, readFile, writeFile } from "node:fs/promises";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";

const root = fileURLToPath(new URL("../", import.meta.url));
process.chdir(root);
const out = "dist/composer";
await mkdir(out, { recursive: true });
await cp("composer/browser", out, { recursive: true, filter: path => !path.endsWith(".cpp") });
await cp("composer/fonts", `${out}/fonts`, { recursive: true });

const read = path => readFile(path, "utf8");
const data = await read("songwriting-cards/songwriting-cards.json");
if (/file:\/\/|\/Users\/|notion\.(com|so)|wisprflow\.ai/i.test(data))
  throw new Error("Regenerate the public card library with --pages before publishing.");
const library = JSON.parse(data);
const lists = { "Melody cards": [], "General comp cards": [] };
const sourceTitles = new Map(library.sources.map(source => [source.id, source.title]));
for (const card of library.cards) {
  if (!library.piles["Original lists"].includes(card.id)) continue;
  if (!Object.hasOwn(lists, card.collection) || card.sourceTitle !== sourceTitles.get(card.sourceId) || card.tryIt || card.listenFor)
    throw new Error(`Check the original wording of ${card.id} before publishing.`);
  lists[card.collection].push(card.sourceTitle);
}
await writeFile(`${out}/original-lists.json`, JSON.stringify(lists, null, 2) + "\n");
for (const { midiFile } of library.studies) {
  if (!/^[\w-]+\.mid$/.test(midiFile)) throw new Error("Bad study filename");
  await cp(`songwriting-cards/study-midi/${midiFile}`, `${out}/study-midi/${midiFile}`);
}
const template = await read("songwriting-cards/index.html");
const body = template.split("<body>")[1].split('<script id="library"')[0];
const html = (await read("composer/browser/index.html")).replace("<!-- cards -->", () => body);
await writeFile(`${out}/index.html`, html);
await cp("songwriting-cards/cards.css", `${out}/cards.css`);
await writeFile(`${out}/cards.js`, (await read("songwriting-cards/cards.js")) + "\nexport { mountCards };\n");
await writeFile(`${out}/songwriting-cards.json`, data);
const views = await read("dist/views.js");
if (!views.includes('href="./composer/"')) {
  await writeFile("dist/views.js", views.replace("<!-- composer-link -->",
    '<a href="./composer/" class="nav-item" style="display:flex;align-items:center;text-decoration:none">Crest Composer ↗</a>'));
}

if (!process.argv.includes("--assets-only")) {
  execFileSync(process.env.EMXX || "em++", [
    "-std=c++20", "-O2", "-fexceptions", "-lembind", "-sMODULARIZE", "-sEXPORT_ES6",
    "-sENVIRONMENT=web", "-sALLOW_MEMORY_GROWTH", "-Icomposer", "composer/browser/Engine.cpp",
    "composer/Harmony.cpp", "composer/ColorRecipes.cpp", "composer/GuitarGrip.cpp",
    "composer/Performance.cpp", "-o", `${out}/crest-engine.js`,
  ], { stdio: "inherit" });
}
