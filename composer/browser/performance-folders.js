import { esc } from "../ui.js";
import { icon } from "./appearance.js";

const natural = new Intl.Collator(undefined, { numeric:true });

// An array is already a sequence of literal folder names (including names
// containing a slash). Only legacy family/group strings need splitting.
export function foldersFor(style, source) {
  if (style.path) return source === "Bands" ? style.path : ["Bands", ...style.path];
  return [style.family, ...(style.group || "").split("/").filter(Boolean)];
}

function folder(name, parent, id) {
  return { name, parent, id, depth:parent ? parent.depth + 1 : 0, children:new Map(), patterns:[], open:false };
}

function addPattern(nodes, path, pattern) {
  let current = nodes[0];
  current.patterns.push(pattern);
  for (const name of path) {
    if (!current.children.has(name)) {
      const child = folder(name, current, nodes.length);
      nodes.push(child);
      current.children.set(name, child);
    }
    current = current.children.get(name);
    current.patterns.push(pattern);
  }
}

function ancestors(node) {
  const path = [];
  for (let item = node; item; item = item.parent) path.push(item);
  return path.reverse();
}

function folderButton(node, active) {
  const branch = node.children.size > 0;
  const label = node.parent ? node.name : "All folders";
  const expanded = branch ? `aria-expanded="${node.open}"` : "";
  const chevron = branch && node.parent ? icon(node.open ? "expand_more" : "chevron_right") : "";
  return `<button role="treeitem" data-folder="${node.id}" style="--depth:${node.depth}"
      aria-level="${node.depth + 1}" aria-selected="${active}" aria-label="${esc(label)}"
      title="${esc(label)}" ${expanded} tabindex="${active ? 0 : -1}">
    <span class="disclosure">${chevron}</span>${icon(node.open || active ? "folder_open" : "folder")}
    <span class="folder-name">${esc(label)}</span><small aria-hidden="true">${node.patterns.length}</small></button>`;
}

function visibleFolders(root) {
  const rows = [], stack = [root];
  while (stack.length) {
    const item = stack.pop();
    rows.push(item);
    if (item.open) stack.push(...Array.from(item.children.values()).reverse());
  }
  return rows;
}

function breadcrumb(node) {
  return `<button data-folder="${node.id}" aria-label="Go to ${esc(node.name)}">${esc(node.name)}</button>`;
}

export function folderTree(tree, crumbs, source, patterns, path, show) {
  const root = folder(source, null, 0);
  const nodes = [root];
  for (const pattern of patterns) addPattern(nodes, foldersFor(pattern, source), pattern);
  for (const node of nodes) {
    if (node.children.size > 1)
      node.children = new Map([...node.children].sort(([a], [b]) =>
        Number(b === "Performances") - Number(a === "Performances") || natural.compare(a, b)));
  }
  root.open = true;
  let current = root;

  function select(node, collapse = false, focus = true) {
    const path = ancestors(node);
    for (const parent of path) parent.open = true;
    node.open = node === root || (node.children.size > 0 && !collapse);
    current = node;
    tree.innerHTML = visibleFolders(root).map(item => folderButton(item, item === node)).join("");
    crumbs.innerHTML = path.map(breadcrumb).join(icon("chevron_right"));
    crumbs.scrollLeft = crumbs.scrollWidth;
    const button = tree.querySelector('[aria-selected="true"]');
    if (focus) button.focus({preventScroll:true});
    // Leave the first child visible when opening a folder at the bottom edge.
    if (node.open) button.nextElementSibling?.scrollIntoView({block:"nearest"});
    button.scrollIntoView({block:"nearest"});
    show(node.patterns);
  }

  tree.onclick = event => {
    const button = event.target.closest("[data-folder]");
    if (!button) return;
    const node = nodes[button.dataset.folder];
    select(node, node.open && (current === node || event.target.closest(".disclosure")));
  };
  crumbs.onclick = event => {
    const button = event.target.closest("[data-folder]");
    if (button) select(nodes[button.dataset.folder]);
  };
  tree.onkeydown = event => {
    const button = event.target.closest("[data-folder]");
    if (!button) return;
    const node = nodes[button.dataset.folder];
    let target;
    switch (event.key) {
      case "ArrowUp": target = button.previousElementSibling; break;
      case "ArrowDown": target = button.nextElementSibling; break;
      case "Home": target = tree.firstElementChild; break;
      case "End": target = tree.lastElementChild; break;
      case "ArrowLeft":
        if (node.open && node.parent) select(node, true);
        else if (node.parent) select(node.parent);
        break;
      case "ArrowRight":
        if (!node.open && node.children.size) select(node);
        else if (node.open) target = button.nextElementSibling;
        break;
      default: return;
    }
    event.preventDefault();
    target?.focus();
  };
  for (const name of path) {
    if (!current.children.has(name)) break;
    current = current.children.get(name);
  }
  select(current, false, false);
}
