// The WebAssembly build must give the same numbers as the native library.
// golden.json is written by python/scripts/make_web_golden.py from the native Python module.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import create from "../src/engine/pre.mjs";

const read = (path) => readFileSync(new URL(path, import.meta.url));
const golden = JSON.parse(read("golden.json"));
const e = await create({ wasmBinary: read("../src/engine/pre.wasm") });
const near = (a, b, tolerance, label) => assert.ok(Math.abs(a - b) <= tolerance, `${label}: ${a} is not ${b}`);

test("prices match the native engine", () => {
  for (const c of golden.prices) {
    const a = [c.call, c.american, c.spot, c.strike, c.maturity, c.rate, c.dividend, c.vol];
    if (!c.american) near(e.price(0, 0, ...a)[0], c.closed, 1e-10, "closed form");
    near(e.price(1, 500, ...a)[0], c.tree, 1e-9, "tree");
    near(e.price(2, 200, ...a)[0], c.pde, 1e-9, "pde");
    if (!c.american) near(e.price(3, 20000, ...a)[0], c.mc, 1e-9, "monte carlo");
  }
});
test("vols match the native engine", () => {
  const { k, t, svi, sviVols, heston, hestonVols } = golden.vols;
  e.sviVols(svi, [t], k).forEach((v, i) => near(v, sviVols[i], 1e-12, "svi"));
  e.hestonVols(heston, [t], k).forEach((v, i) => near(v, hestonVols[i], 1e-9, "heston"));
});
test("hedging and the example book match the native engine", () => {
  const h = golden.hedge;
  const out = e.hedgePath(true, 100, 100, 1, 0.05, 0.2, 0.2, 0.05, 0.001, 12, 3276, 7);
  const path = Array.from({ length: 13 }, (_, i) => out[4 * i]);
  path.forEach((s, i) => near(s, h.path[i], 1e-9, "path"));
  near(out[50] + out[49] * out[48] - out[51], h.pnl, 1e-9, "final P&L");
  const b = golden.book, book = new e.Book(...b.args, 200);
  book.pnl(b.shocks).forEach((v, i) => near(v, b.pnl[i], 1e-5, "scenario"));
  book.delete();
});
test("adjoint and bumped sensitivities agree", () => {
  const a = e.raceAad(4, 5000), b = e.raceBump(4, 5000);
  a.forEach((v, i) => near(v, b[i], 0.05, `input ${i}`));
});
test("errors reach JavaScript instead of returning a wrong number", () => {
  assert.throws(() => e.price(0, 0, true, false, -1, 100, 1, 0.05, 0, 0.2));
});
