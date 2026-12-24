import { createContext, useContext, useEffect, useRef, useState, type ReactNode } from "react";
import data from "./data/spy.json";
import type { Engine } from "./engine/load";

export const spy = data;
export type Lang = "en" | "fr";
export const LangContext = createContext<Lang>("en");
export const EngineContext = createContext<Engine | null>(null);
export const useEngine = () => useContext(EngineContext)!;

export function useText() {
  const lang = useContext(LangContext);
  const locale = lang === "fr" ? "fr-FR" : "en-US";
  const n = (x: number, digits = 2, sign = false) =>
    (Math.abs(x) < 0.5 * 10 ** -digits ? 0 : x).toLocaleString(locale, {
      minimumFractionDigits: digits, maximumFractionDigits: digits,
      signDisplay: sign ? "exceptZero" : "auto",
    });
  return {
    lang, n,
    pct: (x: number, digits = 0, sign = false) => n(x, digits, sign) + (lang === "fr" ? "\u00a0%" : "%"),
    money: (x: number, sign = true) => Math.round(x + 0).toLocaleString(locale, {
      style: "currency", currency: "USD", currencyDisplay: "narrowSymbol", maximumFractionDigits: 0,
      signDisplay: sign ? "exceptZero" : "auto",
    }),
    t: (en: string, fr: string) => (lang === "fr" ? fr : en),
    date: (iso: string) => new Date(`${iso.slice(0, 10)}T12:00:00Z`).toLocaleDateString(locale, { day: "numeric", month: "short", year: "numeric" }),
  };
}

// Colour stands for volatility everywhere on the page: calm is blue, agitated is red.
const RAMP: [number, number[]][] = [
  [0.09, [58, 134, 176]], [0.14, [69, 179, 156]], [0.2, [216, 207, 105]], [0.28, [243, 154, 79]], [0.4, [240, 80, 110]],
];
export function volColor(vol: number): [number, number, number] {
  const v = Number.isFinite(vol) ? vol : 0.4;
  if (v <= RAMP[0][0]) return RAMP[0][1] as [number, number, number];
  for (let i = 1; i < RAMP.length; i++) {
    const [v1, c1] = RAMP[i], [v0, c0] = RAMP[i - 1];
    if (v <= v1) {
      const u = (v - v0) / (v1 - v0);
      return c0.map((c, j) => c + u * (c1[j] - c)) as [number, number, number];
    }
  }
  return RAMP[RAMP.length - 1][1] as [number, number, number];
}
export const volCss = (vol: number) => `rgb(${volColor(vol).map(Math.round).join(" ")})`;

export const linspace = (a: number, b: number, n: number) => Array.from({ length: n }, (_, i) => a + ((b - a) * i) / (n - 1));
export const reducedMotion = () => matchMedia("(prefers-reduced-motion: reduce)").matches;

/** Linear interpolation of a slice property at time t. */
export function atTime(t: number, get: (s: (typeof spy.slices)[number]) => number) {
  const s = spy.slices;
  if (t <= s[0].t) return get(s[0]);
  for (let i = 1; i < s.length; i++)
    if (t <= s[i].t) return get(s[i - 1]) + ((t - s[i - 1].t) / (s[i].t - s[i - 1].t)) * (get(s[i]) - get(s[i - 1]));
  return get(s[s.length - 1]);
}

export function useWidth<T extends HTMLElement>() {
  const ref = useRef<T>(null);
  const [width, setWidth] = useState(0);
  useEffect(() => {
    const observer = new ResizeObserver(([e]) => setWidth(e.contentRect.width));
    observer.observe(ref.current!);
    return () => observer.disconnect();
  }, []);
  return [ref, width] as const;
}

export function Slider(p: {
  label: ReactNode; value: number; min: number; max: number; step: number; show: string; color?: string;
  onChange: (v: number) => void;
}) {
  const fill = `${(100 * (p.value - p.min)) / (p.max - p.min)}%`;
  return (
    <label className="slider" style={{ "--fill": fill, "--tone": p.color } as React.CSSProperties}>
      <span>{p.label}</span>
      <output>{p.show}</output>
      <input type="range" min={p.min} max={p.max} step={p.step} value={p.value} onChange={(e) => p.onChange(+e.target.value)} />
    </label>
  );
}

export function Choice<T extends string | number>(p: { label: string; value: T; options: [T, string][]; onChange: (v: T) => void }) {
  return (
    <div className="choice" role="radiogroup" aria-label={p.label}>
      {p.options.map(([v, text]) => (
        <button key={v} role="radio" aria-checked={v === p.value} onClick={() => p.onChange(v)}>{text}</button>
      ))}
    </div>
  );
}
