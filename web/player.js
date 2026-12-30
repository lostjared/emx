"use strict";

const menuTitle = document.title;
const menu = document.querySelector("#menu");
const stage = document.querySelector("#stage");
const statusLine = document.querySelector("#status");
const play = document.querySelector("#play");
const openFile = document.querySelector("#open");
const picker = document.querySelector("#file");
const initialStatus = statusLine.innerHTML;
const MiB = 1024 * 1024;

// Qt's qCompress returns a big-endian size followed by a zlib stream.
// Never use paths supplied by a file and never inflate beyond the declared size.
async function unpack(file) {
  if (file.size < 16 || file.size > 97 * MiB) throw Error("Invalid package size.");
  const header = new DataView(await file.slice(0, 8).arrayBuffer());
  if (header.getUint32(0) !== 0x454d5850) throw Error("Choose an .emxp package exported from EMX.");
  const size = header.getUint32(4);
  if (!size || size > 96 * MiB) throw Error("Invalid expanded size. The limit is 96 MiB.");
  if (!window.DecompressionStream) throw Error("This browser needs support for DecompressionStream.");
  const data = new Uint8Array(size);
  const reader = file.slice(8).stream().pipeThrough(new DecompressionStream("deflate")).getReader();
  let offset = 0;
  try {
    while (true) {
      const {value, done} = await reader.read();
      if (done) break;
      if (offset + value.length > size) throw Error();
      data.set(value, offset);
      offset += value.length;
    }
    if (offset !== size) throw Error();
  } catch {
    await reader.cancel().catch(() => {});
    throw Error("Damaged or incomplete package. Try exporting the level again.");
  }
  if (data[0] !== 1) throw Error("Unsupported EMX package version.");
  const view = new DataView(data.buffer);
  offset = 1;
  function entry(optional = false) {
    if (offset + 4 > size) throw Error("Missing package entry.");
    const length = view.getUint32(offset);
    offset += 4;
    if ((!length && !optional) || offset + length > size) throw Error("Invalid package entry.");
    offset += length;
    return data.subarray(offset - length, offset);
  }
  const map = entry(), terrain = entry(), hero = entry(), enemy = entry();
  const shot = entry(), font = entry(), background = entry(), stars = entry(true);
  if (offset !== size) throw Error("Unexpected data at the end of the package.");
  const files = {
    "levels/map.lvl": map, "img/level.gfx": terrain, "img/hero.gfx": hero,
    "img/enemy1.gfx": enemy, "img/shot.bmp": shot, "img/DejaVuSans-Bold.ttf": font
  };
  if (stars.length) {
    files["img/bg1.gfx"] = stars;
    files["img/backgrounds/bg1.bmp"] = background;
  } else {
    files["img/backgrounds/custom.bmp"] = background;
  }
  return files;
}

function showMenu(error) {
  document.title = menuTitle;
  stage.hidden = true;
  stage.querySelector("canvas")?.remove();
  menu.hidden = false;
  play.disabled = openFile.disabled = false;
  statusLine.classList.toggle("error", Boolean(error));
  if (error) statusLine.textContent = error;
  else statusLine.innerHTML = initialStatus;
  play.focus({preventScroll: true});
}

async function downloadLevel(name) {
  const path = publishedLevels.get(name);
  if (!path) throw Error("Unknown level. Choose a level from the library or open your own package.");
  if (location.protocol === "file:") {
    throw Error("To play offline, choose Open package and select " + path + ".");
  }
  statusLine.textContent = "Downloading level...";
  try {
    const response = await fetch(path, {
      mode: "same-origin", redirect: "error", signal: AbortSignal.timeout(30000)
    });
    if (!response.ok) throw Error();
    return await response.blob();
  } catch {
    throw Error("Could not download the level. Reload to retry or open a local package.");
  }
}

async function start(file) {
  if (play.disabled || menu.hidden) return;
  play.disabled = openFile.disabled = true;
  statusLine.classList.remove("error");
  try {
    if (typeof file === "string") file = await downloadLevel(file);
    if (!file) {
      file = new Blob([Uint8Array.from(atob(starfall), c => c.charCodeAt(0))]);
    }
    statusLine.textContent = "Unpacking level...";
    const files = await unpack(file);
    const canvas = document.createElement("canvas");
    canvas.id = "canvas";
    canvas.width = 1280;
    canvas.height = 720;
    canvas.tabIndex = 0;
    canvas.setAttribute("aria-label", "EMX game. Press Escape to return to the menu.");
    stage.prepend(canvas);
    menu.hidden = true;
    stage.hidden = false;
    canvas.focus();
    // Give each playthrough its own Wasm heap, SDL canvas and virtual filesystem.
    await createEMX({
      canvas,
      arguments: files["img/bg1.gfx"] ? ["stars"] : [],
      preRun: [({FS}) => {
        FS.mkdirTree("/assets/img/backgrounds");
        FS.mkdir("/assets/levels");
        for (const [path, bytes] of Object.entries(files)) FS.writeFile("/assets/" + path, bytes);
      }],
      print: () => {},
      onExit: code => showMenu(code ? "The viewer could not load this level or its artwork." : ""),
      onAbort: () => showMenu("The viewer stopped. Check your level package.")
    });
  } catch (error) {
    showMenu(error.message || "Unable to open this level.");
  }
}

play.addEventListener("click", () => start());
openFile.addEventListener("click", () => picker.click());
picker.addEventListener("change", () => {
  if (picker.files[0]) start(picker.files[0]);
  picker.value = "";
});
window.addEventListener("dragover", e => {
  e.preventDefault();
  if (!menu.hidden) menu.classList.add("drop");
});
window.addEventListener("dragleave", e => {
  if (!e.relatedTarget) menu.classList.remove("drop");
});
window.addEventListener("drop", e => {
  e.preventDefault();
  menu.classList.remove("drop");
  if (e.dataTransfer.files[0]) start(e.dataTransfer.files[0]);
});

// Only handle the URL on initial load. Escape always returns to the normal menu.
const requested = new URLSearchParams(location.search).getAll("level");
if (requested.length === 1) start(requested[0]);
else if (requested.length > 1) showMenu("Choose one level at a time.");

// Feed touch buttons into the same SDL keyboard handlers as physical keys.
function sendKey(code, pressed) {
  const keyCode = {ArrowLeft: 37, ArrowRight: 39, KeyA: 65, KeyS: 83, Escape: 27}[code];
  window.dispatchEvent(new KeyboardEvent(pressed ? "keydown" : "keyup", {code, keyCode, bubbles: true}));
}
document.querySelector("#back").addEventListener("click", () => {
  sendKey("Escape", true);
  sendKey("Escape", false);
});
for (const button of document.querySelectorAll("[data-key]")) {
  button.addEventListener("pointerdown", e => {
    e.preventDefault();
    button.setPointerCapture(e.pointerId);
    sendKey(button.dataset.key, true);
  });
  button.addEventListener("lostpointercapture", () => sendKey(button.dataset.key, false));
}
