// Map page: pans and zooms over 256 px tiles. Reference mode draws the slow
// reference rasters from /ref; engine mode asks /tiles for vector tiles,
// which the server answers with 501 until the engine exists (TC-801), and
// would draw them with the browser renderer (TC-1001).

interface WorldInfo {
  profile: string;
  cellSize: number;
  worldSize: number;
  window: { cx0: number; cy0: number; cells: number };
  maxZoom: number;
}

const TILE = 256;
const canvas = document.getElementById("map") as HTMLCanvasElement;
const ctx = canvas.getContext("2d")!;
const statusEl = document.getElementById("status")!;
const noticeEl = document.getElementById("notice")!;

let world: WorldInfo;
let zoom = 13;
let centreX = 0; // world units
let centreY = 0;
let source: "reference" | "engine" = "reference";
const images = new Map<string, HTMLImageElement>();
const MAX_CACHED = 512;

function unitsPerPixel(z: number): number {
  return world.worldSize / (TILE * 2 ** z);
}

function resize(): void {
  const r = canvas.getBoundingClientRect();
  canvas.width = Math.round(r.width * devicePixelRatio);
  canvas.height = Math.round(r.height * devicePixelRatio);
  draw();
}

function tileImage(z: number, x: number, y: number): HTMLImageElement {
  const key = `${z}/${x}/${y}`;
  let img = images.get(key);
  if (!img) {
    img = new Image();
    img.onload = () => draw();
    img.src = `/ref/${key}.png`;
    images.set(key, img);
    if (images.size > MAX_CACHED) {
      const oldest = images.keys().next().value as string;
      images.delete(oldest);
    }
  }
  return img;
}

async function probeEngine(z: number, x: number, y: number): Promise<void> {
  const res = await fetch(`/tiles/${z}/${x}/${y}`);
  if (res.status === 501) {
    const body = await res.json();
    noticeEl.textContent = `The engine cannot serve tiles yet: ${body.error}`;
    noticeEl.hidden = false;
    return;
  }
  noticeEl.textContent = "Vector tile received; drawing it is TC-1001.";
  noticeEl.hidden = false;
}

function draw(): void {
  if (!world) return;
  const scale = devicePixelRatio;
  ctx.setTransform(1, 0, 0, 1, 0, 0);
  ctx.fillStyle = "#f2efe9";
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  if (source === "engine") return;

  const upp = unitsPerPixel(zoom);
  const w = canvas.width / scale, h = canvas.height / scale;
  const left = centreX - (w / 2) * upp, top = centreY - (h / 2) * upp;
  const side = TILE * upp;
  const n = 2 ** zoom;
  const tx0 = Math.max(0, Math.floor(left / side)), ty0 = Math.max(0, Math.floor(top / side));
  const tx1 = Math.min(n - 1, Math.floor((left + w * upp) / side));
  const ty1 = Math.min(n - 1, Math.floor((top + h * upp) / side));
  ctx.setTransform(scale, 0, 0, scale, 0, 0);
  for (let ty = ty0; ty <= ty1; ty++) {
    for (let tx = tx0; tx <= tx1; tx++) {
      const img = tileImage(zoom, tx, ty);
      const px = (tx * side - left) / upp, py = (ty * side - top) / upp;
      if (img.complete && img.naturalWidth > 0) ctx.drawImage(img, Math.round(px), Math.round(py), TILE, TILE);
    }
  }
  const km = (v: number) => (v / 100000).toFixed(2);
  statusEl.textContent = `z${zoom}  x ${km(centreX)} km  y ${km(centreY)} km`;
}

function setupInput(): void {
  let dragging = false, lastX = 0, lastY = 0;
  canvas.addEventListener("pointerdown", (e) => { dragging = true; lastX = e.clientX; lastY = e.clientY; canvas.setPointerCapture(e.pointerId); });
  canvas.addEventListener("pointerup", () => { dragging = false; });
  canvas.addEventListener("pointermove", (e) => {
    if (!dragging) return;
    const upp = unitsPerPixel(zoom);
    centreX -= (e.clientX - lastX) * upp;
    centreY -= (e.clientY - lastY) * upp;
    lastX = e.clientX; lastY = e.clientY;
    draw();
  });
  canvas.addEventListener("wheel", (e) => {
    e.preventDefault();
    // Whole zoom levels only; smooth fractional zoom is TC-1003.
    const next = Math.max(0, Math.min(world.maxZoom, zoom + (e.deltaY < 0 ? 1 : -1)));
    if (next !== zoom) { zoom = next; draw(); }
  }, { passive: false });
  for (const el of document.querySelectorAll<HTMLInputElement>("input[name=source]")) {
    el.addEventListener("change", () => {
      source = el.value as "reference" | "engine";
      noticeEl.hidden = true;
      if (source === "engine") {
        const side = world.worldSize / 2 ** zoom;
        void probeEngine(zoom, Math.floor(centreX / side), Math.floor(centreY / side));
      }
      draw();
    });
  }
}

async function main(): Promise<void> {
  const res = await fetch("/api/world");
  world = (await res.json()) as WorldInfo;
  document.getElementById("profile")!.textContent = `profile ${world.profile}`;
  centreX = (world.window.cx0 + world.window.cells / 2) * world.cellSize;
  centreY = (world.window.cy0 + world.window.cells / 2) * world.cellSize;
  setupInput();
  window.addEventListener("resize", resize);
  resize();
}

void main();
