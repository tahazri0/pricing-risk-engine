import { useId, useState } from "react";
import { useWidth } from "./lib";

export interface Series { x: ArrayLike<number>; y: ArrayLike<number>; color: string; dash?: string; width?: number; fill?: boolean }

function ticks(lo: number, hi: number, count: number) {
  const raw = (hi - lo) / count, p = 10 ** Math.floor(Math.log10(raw));
  const step = [1, 2, 2.5, 5, 10].map((m) => m * p).find((s) => s >= raw)!;
  const out: number[] = [];
  for (let v = Math.ceil(lo / step) * step; v <= hi + 1e-9 * step; v += step) out.push(Math.abs(v) < 1e-12 ? 0 : v);
  return out;
}

export function Chart(p: {
  series: Series[]; height: number; label: string; xFormat: (v: number) => string; yFormat: (v: number) => string;
  yDomain?: [number, number]; xDomain?: [number, number]; markX?: number; zero?: boolean;
  readout?: (x: number) => string; upTo?: number;
}) {
  const [ref, width] = useWidth<HTMLDivElement>();
  const [hover, setHover] = useState<number | null>(null);
  const clip = useId();
  const main = p.series[0];
  const ys = p.series.flatMap((s) => Array.from(s.y)).filter(Number.isFinite);
  let [y0, y1] = p.yDomain ?? [Math.min(...ys), Math.max(...ys)];
  if (!p.yDomain) {
    if (p.zero) { y0 = Math.min(y0, 0); y1 = Math.max(y1, 0); }
    const pad = 0.06 * (y1 - y0 || 1); y0 -= pad; y1 += pad;
  }
  const [x0, x1] = p.xDomain ?? [main.x[0], main.x[main.x.length - 1]];
  const left = 46, bottom = 22, w = Math.max(width - left - 4, 1), h = p.height - bottom - 6;
  const X = (v: number) => left + ((v - x0) / (x1 - x0)) * w;
  const Y = (v: number) => 6 + (1 - (v - y0) / (y1 - y0)) * h;
  const path = (s: Series) => {
    let d = "", pen = false;
    for (let i = 0; i < s.x.length; i++) {
      if (!Number.isFinite(s.y[i])) { pen = false; continue; }
      d += `${pen ? "L" : "M"}${X(s.x[i]).toFixed(1)} ${Y(s.y[i]).toFixed(1)}`; pen = true;
    }
    return d;
  };
  const move = (e: React.PointerEvent) => {
    if (!p.readout) return;
    const box = e.currentTarget.getBoundingClientRect();
    const v = x0 + ((e.clientX - box.left - left) / w) * (x1 - x0);
    setHover(Math.min(Math.max(v, x0), x1));
  };
  return (
    <div className="chart" ref={ref} style={{ height: p.height }}>
      {width > 0 && (
        <svg width={width} height={p.height} role="img" aria-label={p.label} onPointerMove={move} onPointerDown={move} onPointerLeave={() => setHover(null)}>
          <defs><clipPath id={clip}><rect x={left} y={0} width={p.upTo === undefined ? w + 4 : Math.max(X(p.upTo) - left, 0)} height={h + 8} /></clipPath></defs>
          {ticks(y0, y1, p.height > 160 ? 4 : 2).map((v) => (
            <g key={v}><line className={v === 0 && p.zero ? "axis" : "rule"} x1={left} x2={left + w} y1={Y(v)} y2={Y(v)} /><text x={left - 8} y={Y(v) + 4} textAnchor="end">{p.yFormat(v)}</text></g>
          ))}
          {ticks(x0, x1, Math.max(2, Math.floor(w / 90))).map((v) => <text key={v} x={Math.min(Math.max(X(v), left + 10), left + w - 14)} y={p.height - 4} textAnchor="middle">{p.xFormat(v)}</text>)}
          <g clipPath={`url(#${clip})`}>
            {p.series.map((s, i) => (
              <g key={i}>
                {s.fill && <path d={`${path(s)}L${X(s.x[s.x.length - 1])} ${Y(Math.max(0, y0))}L${X(s.x[0])} ${Y(Math.max(0, y0))}Z`} fill={s.color} opacity={0.12} />}
                <path d={path(s)} fill="none" stroke={s.color} strokeWidth={s.width ?? 2} strokeDasharray={s.dash} strokeLinejoin="round" />
              </g>
            ))}
          </g>
          {p.markX !== undefined && <line className="mark" x1={X(p.markX)} x2={X(p.markX)} y1={6} y2={6 + h} />}
          {hover !== null && <line className="cursor" x1={X(hover)} x2={X(hover)} y1={6} y2={6 + h} />}
        </svg>
      )}
      {hover !== null && <div className="tip" style={{ left: Math.min(Math.max(X(hover), 90), width - 80) }}>{p.readout!(hover)}</div>}
    </div>
  );
}

/** Value of a sampled curve at x. */
export function sample(xs: ArrayLike<number>, ys: ArrayLike<number>, x: number) {
  const n = xs.length, u = ((x - xs[0]) / (xs[n - 1] - xs[0])) * (n - 1);
  const i = Math.min(Math.max(Math.floor(u), 0), n - 2);
  return ys[i] + (u - i) * (ys[i + 1] - ys[i]);
}
