import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";
import { linspace, reducedMotion, volColor } from "./lib";

export interface Grid { times: number[]; kMin: number[]; kMax: number[]; n: number }
export interface Probe { k: number; t: number; vol: number; x: number; y: number }
/** Written beside the surface: a maturity on its right edge, or a strike on its far edge. */
export interface Label { text: string; t?: number; k?: number }

const X = (k: number) => (k + 0.13) * 7.2;
const Y = (vol: number) => (Math.min(Math.max(vol, 0), 0.7) - 0.18) * 9;

/** The volatility surface: strike across, expiry in depth, vol as height and colour. */
export class SurfaceScene {
  onProbe: (p: Probe | null) => void = () => {};
  private renderer: THREE.WebGLRenderer;
  private scene = new THREE.Scene();
  private camera = new THREE.PerspectiveCamera(34, 1, 0.1, 100);
  private controls: OrbitControls;
  private mesh: THREE.Mesh<THREE.BufferGeometry, THREE.Material>;
  private ribs: THREE.LineSegments<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  private ridge: THREE.Line<THREE.BufferGeometry, THREE.LineBasicMaterial>;
  private dot: THREE.Mesh;
  private target: Float64Array;
  private shown: Float64Array;
  private frame = 0;
  private observer: ResizeObserver;
  private zScale: (t: number) => number;
  private touched = false;

  constructor(private host: HTMLElement, private overlay: HTMLElement, private grid: Grid, private quoted: number[], first: Float64Array, private labels: Label[]) {
    const a = Math.sqrt(grid.times[0]), b = Math.sqrt(grid.times[grid.times.length - 1]);
    this.zScale = (t) => 2.1 - (4.2 * (Math.sqrt(t) - a)) / (b - a);
    this.target = first;
    this.shown = first.slice();
    this.renderer = new THREE.WebGLRenderer({ antialias: true, alpha: true });
    this.renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
    host.prepend(this.renderer.domElement);

    const rows = grid.times.length, n = grid.n, index: number[] = [];
    for (let i = 0; i < rows - 1; i++)
      for (let j = 0; j < n - 1; j++) {
        const q = i * n + j;
        index.push(q, q + 1, q + n, q + 1, q + n + 1, q + n);
      }
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute("position", new THREE.BufferAttribute(new Float32Array(rows * n * 3), 3));
    geometry.setAttribute("color", new THREE.BufferAttribute(new Float32Array(rows * n * 3), 3));
    geometry.setIndex(index);
    this.mesh = new THREE.Mesh(geometry, new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.55, metalness: 0.05 }));
    this.ribs = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0x0d1a21, transparent: true, opacity: 0.45 }));
    this.ribs.geometry.setAttribute("position", new THREE.BufferAttribute(new Float32Array(quoted.length * (n - 1) * 6), 3));
    this.ridge = new THREE.Line(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xffffff }));
    this.ridge.geometry.setAttribute("position", new THREE.BufferAttribute(new Float32Array(n * 3), 3));
    this.ridge.visible = false;
    this.dot = new THREE.Mesh(new THREE.SphereGeometry(0.05, 16, 12), new THREE.MeshBasicMaterial({ color: 0xffffff }));
    this.dot.visible = false;
    const sun = new THREE.DirectionalLight(0xffffff, 2.2);
    sun.position.set(-3, 7, 5);
    this.scene.add(this.mesh, this.ribs, this.ridge, this.dot, sun, new THREE.AmbientLight(0xffffff, 1.5));

    this.camera.position.set(6.6, 4.1, 8.2);
    this.controls = new OrbitControls(this.camera, this.renderer.domElement);
    this.controls.enableDamping = true;
    this.controls.enablePan = false;
    this.controls.enableZoom = false;
    this.controls.minPolarAngle = 0.3;
    this.controls.maxPolarAngle = 1.5;
    this.controls.autoRotate = !reducedMotion();
    this.controls.autoRotateSpeed = 0.35;
    this.controls.addEventListener("start", () => { this.touched = true; this.controls.autoRotate = false; });
    // A vertical swipe must still scroll the page on a phone.
    this.renderer.domElement.style.touchAction = "pan-y";

    for (const l of labels) {
      const el = document.createElement("span");
      el.className = "axis-label";
      el.textContent = l.text;
      overlay.append(el);
    }
    const canvas = this.renderer.domElement;
    canvas.addEventListener("pointermove", this.probe);
    canvas.addEventListener("pointerdown", this.probe);
    canvas.addEventListener("pointerleave", this.leave);
    this.observer = new ResizeObserver(() => this.resize());
    this.observer.observe(host);
    this.fill();
    this.loop();
  }

  set(vols: Float64Array) { this.target = vols; if (reducedMotion()) { this.shown = vols.slice(); this.fill(); } }
  highlight(t: number | null) {
    this.ridge.visible = t !== null;
    this.ridge.userData.t = t;
    this.fill();
  }
  dispose() {
    cancelAnimationFrame(this.frame);
    this.observer.disconnect();
    this.controls.dispose();
    this.mesh.geometry.dispose();
    this.renderer.dispose();
    this.renderer.domElement.remove();
    this.overlay.replaceChildren();
  }

  private row(t: number) {
    const times = this.grid.times;
    let i = 0;
    while (i < times.length - 2 && times[i + 1] < t) i++;
    return { i, u: Math.min(Math.max((t - times[i]) / (times[i + 1] - times[i]), 0), 1) };
  }
  private at(t: number, j: number): [number, number, number] {
    const { i, u } = this.row(t), n = this.grid.n, p = this.mesh.geometry.attributes.position.array;
    const a = (i * n + j) * 3, b = a + n * 3;
    return [p[a] + u * (p[b] - p[a]), p[a + 1] + u * (p[b + 1] - p[a + 1]) + 0.012, this.zScale(t)];
  }
  private fill() {
    const { times, kMin, kMax, n } = this.grid, g = this.mesh.geometry;
    const pos = g.attributes.position.array as Float32Array, col = g.attributes.color.array as Float32Array;
    const c = new THREE.Color();
    for (let i = 0, q = 0; i < times.length; i++) {
      const z = this.zScale(times[i]);
      for (let j = 0; j < n; j++, q += 3) {
        const vol = this.shown[i * n + j];
        pos[q] = X(kMin[i] + ((kMax[i] - kMin[i]) * j) / (n - 1));
        pos[q + 1] = Y(vol);
        pos[q + 2] = z;
        const [r, gg, b] = volColor(vol);
        c.setRGB(r / 255, gg / 255, b / 255, THREE.SRGBColorSpace);
        col[q] = c.r; col[q + 1] = c.g; col[q + 2] = c.b;
      }
    }
    g.attributes.position.needsUpdate = g.attributes.color.needsUpdate = true;
    g.computeVertexNormals();
    g.computeBoundingSphere();
    const ribs = this.ribs.geometry.attributes.position.array as Float32Array;
    let r = 0;
    for (const t of this.quoted)
      for (let j = 0; j < n - 1; j++) { ribs.set(this.at(t, j), r); ribs.set(this.at(t, j + 1), r + 3); r += 6; }
    this.ribs.geometry.attributes.position.needsUpdate = true;
    this.ribs.geometry.computeBoundingSphere();
    if (this.ridge.visible) {
      const line = this.ridge.geometry.attributes.position.array as Float32Array;
      for (let j = 0; j < n; j++) { const v = this.at(this.ridge.userData.t, j); v[1] += 0.02; line.set(v, j * 3); }
      this.ridge.geometry.attributes.position.needsUpdate = true;
      this.ridge.geometry.computeBoundingSphere();
    }
  }
  private resize() {
    const { clientWidth: w, clientHeight: h } = this.host;
    if (!w || !h) return;
    this.renderer.setSize(w, h);
    this.camera.aspect = w / h;
    // In the one-column layout the title has its own place; otherwise it sits below the surface.
    const column = matchMedia("(max-width: 900px)").matches;
    // Keep the whole surface in view when the space is narrow or low.
    this.camera.fov = Math.min(34 * Math.max(1, 1.42 / (w / h), 820 / Math.max(h, column ? 820 : 1)), 66);
    this.camera.setViewOffset(w, h, w < 700 ? 0.09 * w : 0, column ? 0 : 0.1 * h, w, h);
    this.camera.updateProjectionMatrix();
  }
  private loop = () => {
    this.frame = requestAnimationFrame(this.loop);
    let moving = false;
    for (let i = 0; i < this.shown.length; i++) {
      const goal = Number.isFinite(this.target[i]) ? this.target[i] : this.shown[i];
      const d = goal - this.shown[i];
      if (Math.abs(d) > 1e-5) { this.shown[i] += 0.22 * d; moving = true; }
    }
    if (moving) this.fill();
    this.controls.update();
    // Before the first drag, sway gently rather than turn all the way round.
    if (!this.touched && this.controls.autoRotate) {
      const a = this.controls.getAzimuthalAngle();
      if (a > 0.95) this.controls.autoRotateSpeed = 0.35;
      if (a < 0.45) this.controls.autoRotateSpeed = -0.35;
    }
    this.renderer.render(this.scene, this.camera);
    this.placeLabels();
  };
  private placeLabels() {
    const { clientWidth: w, clientHeight: h } = this.host, v = new THREE.Vector3();
    this.labels.forEach((l, i) => {
      const { times, kMin, kMax, n } = this.grid, last = times.length - 1;
      const column = l.k === undefined ? n - 1 : Math.round(((l.k - kMin[last]) / (kMax[last] - kMin[last])) * (n - 1));
      v.set(...this.at(l.t ?? times[last], column)).project(this.camera);
      const el = this.overlay.children[i] as HTMLElement;
      el.style.transform = `translate(${((v.x + 1) * w) / 2}px, ${((1 - v.y) * h) / 2}px) translate(${l.k === undefined ? "12px, -30%" : "4px, -150%"})`;
    });
  }
  private ray = new THREE.Raycaster();
  private probe = (e: PointerEvent) => {
    const box = this.renderer.domElement.getBoundingClientRect();
    const p = new THREE.Vector2(((e.clientX - box.left) / box.width) * 2 - 1, 1 - ((e.clientY - box.top) / box.height) * 2);
    this.ray.setFromCamera(p, this.camera);
    const hit = this.ray.intersectObject(this.mesh)[0];
    this.dot.visible = !!hit;
    if (!hit) return this.onProbe(null);
    this.dot.position.copy(hit.point);
    const last = this.grid.times.length - 1, a = Math.sqrt(this.grid.times[0]), b = Math.sqrt(this.grid.times[last]);
    const root = a + ((2.1 - hit.point.z) / 4.2) * (b - a);
    this.onProbe({ k: hit.point.x / 7.2 - 0.13, t: root * root, vol: hit.point.y / 9 + 0.18, x: e.clientX - box.left, y: e.clientY - box.top });
  };
  private leave = (e: PointerEvent) => { if (e.pointerType === "mouse") { this.dot.visible = false; this.onProbe(null); } };
}

export function makeGrid(slices: { t: number; kMin: number; kMax: number }[], rows: number, n: number): Grid {
  const times = linspace(Math.sqrt(slices[0].t), Math.sqrt(slices[slices.length - 1].t), rows).map((s) => s * s);
  const edge = (t: number, key: "kMin" | "kMax") => {
    let i = 1;
    while (i < slices.length - 1 && slices[i].t < t) i++;
    const a = slices[i - 1], b = slices[i], u = (Math.sqrt(t) - Math.sqrt(a.t)) / (Math.sqrt(b.t) - Math.sqrt(a.t));
    return a[key] + u * (b[key] - a[key]);
  };
  return { times, kMin: times.map((t) => edge(t, "kMin")), kMax: times.map((t) => edge(t, "kMax")), n };
}
