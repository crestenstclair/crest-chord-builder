import { cp, mkdir, readFile, rename, rm, writeFile } from "node:fs/promises";
import { createHash } from "node:crypto";
import { execFileSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import path from "node:path";

const root = fileURLToPath(new URL("../", import.meta.url));
const dist = path.join(root, "dist");
await rm(dist, { recursive: true, force: true });
await cp(path.join(root, "web"), dist, { recursive: true });
await cp(path.join(root, "LICENSE"), path.join(dist, "LICENSE.txt"));
let notice = await readFile(path.join(root, "NOTICE"), "utf8");
if (process.env.GITHUB_REPOSITORY && process.env.GITHUB_SHA) {
  notice += `\nSource for this build: https://github.com/${process.env.GITHUB_REPOSITORY}/tree/${process.env.GITHUB_SHA}\n`;
}
await writeFile(path.join(dist, "NOTICE.txt"), notice);
await mkdir(path.join(dist, "engine"), { recursive: true });
await mkdir(path.join(dist, "vendor"), { recursive: true });
await cp(path.join(root, "node_modules/marked/lib/marked.esm.js"), path.join(dist, "vendor/marked.js"));
await cp(path.join(root, "node_modules/marked/LICENSE.md"), path.join(dist, "vendor/marked.LICENSE.md"));
await cp(path.join(root, "node_modules/vexflow/build/cjs/vexflow-bravura.js"), path.join(dist, "vendor/vexflow.js"));
await cp(path.join(root, "node_modules/vexflow/LICENSE"), path.join(dist, "vendor/vexflow.LICENSE"));
execFileSync(
  "go",
  [
    "build",
    "-trimpath",
    "-ldflags=-s -w",
    "-o",
    path.join(dist, "engine/chords.wasm"),
    "./cmd/wasm",
  ],
  {
    cwd: root,
    env: { ...process.env, GOOS: "js", GOARCH: "wasm" },
    stdio: "inherit",
  },
);
const goRoot = execFileSync("go", ["env", "GOROOT"], {
  encoding: "utf8",
}).trim();
// Homebrew installs the Go notice next to libexec rather than inside it.
const goLicense = await readFile(path.join(goRoot, "LICENSE")).catch((error) => {
  if (error.code !== "ENOENT") throw error;
  return readFile(path.join(goRoot, "../LICENSE"));
});
await writeFile(path.join(dist, "vendor/Go.LICENSE.txt"), goLicense);
await cp(
  path.join(goRoot, "lib/wasm/wasm_exec.js"),
  path.join(dist, "engine/wasm_exec.js"),
);
// Keep the worker, Go runtime and WASM together across cached deployments.
const engineFiles = ["worker.js", "wasm_exec.js", "chords.wasm"];
const hash = createHash("sha256");
for (const file of engineFiles)
  hash.update(await readFile(path.join(dist, "engine", file)));
const version = hash.digest("hex").slice(0, 16);
const versioned = (file) => file.replace(/(\.[^.]+)$/, `.${version}$1`);
for (const file of engineFiles)
  await rename(path.join(dist, "engine", file), path.join(dist, "engine", versioned(file)));
for (const file of ["voicings.js", `engine/${versioned("worker.js")}`]) {
  const target = path.join(dist, file);
  let source = await readFile(target, "utf8");
  for (const asset of engineFiles) source = source.replace(asset, versioned(asset));
  await writeFile(target, source);
}
await writeFile(path.join(dist, ".nojekyll"), "");
console.log("Built dist/ — static files ready for GitHub Pages.");
