import workspace from "./workspace.json" with { type: "json" };
import banners from "./banners.json" with { type: "json" };

export const { themes, scenes } = workspace;
export const themeStart = index => 31 + index * 8;
export const icon = name => `<i class="material" aria-hidden="true">${name}</i>`;

export function appearance(value) {
  const index = (id, list) => Number.isInteger(id) && list[id] ? id : 0;
  return { theme: index(value?.theme, themes), scene: index(value?.scene, scenes), light: value?.light === true };
}

const palette = ({ theme, light }) => themes[theme][light ? 2 : 1].split(" ");

export function paintTheme(target, view) {
  const colors = palette(view);
  target.dataset.theme = view.light ? "light" : "dark";
  workspace.tokens.forEach((name, i) => target.style.setProperty(`--${name}`, "#" + colors[i]));
}

export function panorama(view) {
  const colors = palette(view);
  const bands = banners[view.scene].map(([token, path, opacity]) =>
    `<path fill="#${colors[token]}" opacity="${opacity}" d="${path}"/>`);
  return `<svg class="panorama" viewBox="0 0 600 114" preserveAspectRatio="none" role="img"
    aria-label="${scenes[view.scene]}" style="background:#${colors[workspace.tokens.indexOf("hero")]}">${bands.join("")}</svg>`;
}

export function themePreview(view) {
  const colors = palette(view);
  const color = token => `#${colors[workspace.tokens.indexOf(token)]}`;
  const chips = ["lav", "outside", "aqua", "rose", "ivory", "muted"].map(token =>
    `<i style="background:${color(token)}"></i>`).join("");
  return `<span class="theme-preview" style="background:${color("surface")};color:${color("ink")}">
    <strong>${themes[view.theme][0]}</strong>${panorama(view)}<span class="swatches">${chips}</span></span>`;
}

export function randomTitle(current) {
  const pool = scenes.filter(name => name !== "Original" && name !== current);
  return pool[Math.floor(Math.random() * pool.length)];
}

export function cycleScene(scene, delta) {
  const start = scene < 31 ? 0 : themeStart(Math.floor((scene - 31) / 8));
  const count = scene < 31 ? 31 : 8;
  return start + (scene - start + delta + count) % count;
}
