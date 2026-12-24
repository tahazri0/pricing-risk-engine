import { useEffect, useMemo, useRef, useState } from "react";
import { Chart, sample } from "./Chart";
import { background } from "./engine/client";
import { Choice, reducedMotion, Slider, useEngine, useText, useWidth, volCss } from "./lib";

const S = 100, K = 100, R = 0.05, YEAR = 1, FINE = 3276, PATHS = 3000;

function Histogram({ values, mark, label }: { values: Float64Array; mark: number; label: string }) {
  const [ref, width] = useWidth<HTMLDivElement>(), { n } = useText();
  const sorted = Array.from(values).sort((a, b) => a - b);
  const reach = Math.max(1, Math.abs(sorted[Math.floor(0.01 * sorted.length)]), Math.abs(sorted[Math.floor(0.99 * sorted.length)]));
  const count = 41, bins = new Array<number>(count).fill(0);
  for (const v of values) bins[Math.min(Math.max(Math.floor(((v / reach + 1) / 2) * count), 0), count - 1)]++;
  const top = Math.max(...bins), h = 130, x = (v: number) => ((Math.min(Math.max(v / reach, -1), 1) + 1) / 2) * width;
  return (
    <div ref={ref} className="chart">
      <svg width={width} height={h + 22} role="img" aria-label={label}>
        {bins.map((b, i) => <rect key={i} x={(i * width) / count + 0.5} width={Math.max(width / count - 1, 1)} y={h - (b / top) * (h - 8)} height={(b / top) * (h - 8)} className={i < (count - 1) / 2 ? "loss" : i > (count - 1) / 2 ? "gain" : "flat"} />)}
        <line className="mark" x1={x(mark)} x2={x(mark)} y1={0} y2={h} />
        <text x={2} y={h + 17}>{n(-reach, 1)}</text><text x={width / 2} y={h + 17} textAnchor="middle">0</text><text x={width - 2} y={h + 17} textAnchor="end">{n(reach, 1, true)}</text>
      </svg>
    </div>
  );
}

export default function Hedge() {
  const engine = useEngine(), { t, n, pct } = useText();
  const [real, setReal] = useState(0.2), [sold, setSold] = useState(0.2), [drift, setDrift] = useState(0.05), [cost, setCost] = useState(0);
  const [times, setTimes] = useState(52), [seed, setSeed] = useState(7), [day, setDay] = useState(1), [playing, setPlaying] = useState(!reducedMotion());
  const [many, setMany] = useState<Float64Array | null>(null);

  const daily = useMemo(() => engine.hedgePath(true, S, K, YEAR, R, sold, real, drift, 0, 252, FINE, seed), [engine, sold, real, drift, seed]);
  const trace = useMemo(() => engine.hedgePath(true, S, K, YEAR, R, sold, real, drift, cost, times, FINE, seed), [engine, sold, real, drift, cost, times, seed]);
  const pick = (a: Float64Array, f: (i: number) => number) => Array.from({ length: a.length / 4 }, (_, i) => f(4 * i));
  const spotX = pick(daily, (i) => (12 * i) / 4 / 252), spot = pick(daily, (i) => daily[i]);
  const x = pick(trace, (i) => (12 * i) / 4 / times), shares = pick(trace, (i) => trace[i + 1]);
  const pnl = pick(trace, (i) => trace[i + 2] + trace[i + 1] * trace[i] - trace[i + 3]);
  const last = pnl[pnl.length - 1], premium = daily[3];

  useEffect(() => {
    if (!playing) return;
    let frame = 0, previous = performance.now();
    const step = (now: number) => {
      const dt = Math.max(now - previous, 0) / 6500; previous = now;
      setDay((d) => { if (d + dt >= 1) { setPlaying(false); return 1; } return d + dt; });
      frame = requestAnimationFrame(step);
    };
    frame = requestAnimationFrame(step);
    return () => cancelAnimationFrame(frame);
  }, [playing]);
  const began = useRef(false);
  useEffect(() => { if (!began.current) { began.current = true; if (!reducedMotion()) setDay(0); } }, []);

  const ticket = useRef(0);
  useEffect(() => {
    const mine = ++ticket.current;
    const wait = setTimeout(async () => {
      const { value } = await background[0].run("hedgeDistribution", true, S, K, YEAR, R, sold, real, drift, cost, times, PATHS, 1);
      if (mine === ticket.current) setMany(value as Float64Array);
    }, 120);
    return () => clearTimeout(wait);
  }, [sold, real, drift, cost, times]);
  const mean = many ? many.reduce((a, b) => a + b, 0) / many.length : 0;
  const dev = many ? Math.sqrt(many.reduce((a, b) => a + (b - mean) ** 2, 0) / many.length) : 0;

  const at = Math.min(Math.floor(day * times + 1e-9), times), done = day >= 1;
  const current = done ? last : pnl[at];
  const months = (v: number) => (v === 0 ? t("start", "départ") : `${n(v, 0)} ${t("mo", "mois")}`);
  return (
    <section className="split" style={{ "--tone": volCss(real) } as React.CSSProperties}>
      <aside className="panel">
        <Slider label={t("Vol you sell at", "Vol à laquelle tu vends")} value={sold} min={0.08} max={0.45} step={0.01} show={`${pct(100 * sold, 0)}`} color={volCss(sold)} onChange={setSold} />
        <Slider label={t("Vol the market delivers", "Vol réelle du marché")} value={real} min={0.05} max={0.45} step={0.01} show={`${pct(100 * real, 0)}`} color={volCss(real)} onChange={setReal} />
        <Slider label={t("Trend of the asset", "Tendance de l'actif")} value={drift} min={-0.3} max={0.3} step={0.01} show={`${pct(100 * drift, 0, true)} ${t("a year", "par an")}`} onChange={setDrift} />
        <Slider label={t("Cost per trade", "Frais par transaction")} value={cost} min={0} max={0.005} step={0.0001} show={`${pct(100 * cost, 2)}`} onChange={setCost} />
        <p className="field">{t("Hedge", "Se couvrir")}</p>
        <Choice label={t("Hedging frequency", "Fréquence de couverture")} value={times} onChange={setTimes} options={[[4, t("Quarterly", "Trimestre")], [12, t("Monthly", "Mois")], [52, t("Weekly", "Semaine")], [252, t("Daily", "Jour")]]} />
        <div className="actions">
          <button className="primary" onClick={() => { setSeed(Math.floor(Math.random() * 1e9)); setDay(0); setPlaying(true); }}>{t("Draw another year", "Tirer une autre année")}</button>
          <button onClick={() => { if (done) setDay(0); setPlaying(!playing || done); }}>{playing && !done ? t("Pause", "Pause") : t("Replay", "Rejouer")}</button>
        </div>
      </aside>
      <div className="main">
        <header>
          <h1>{done ? t("The seller ends the year at", "Le vendeur finit l'année à") : t("The seller stands at", "Le vendeur en est à")} <output className={`big ${current >= 0 ? "up" : "down"}`}>{n(current, 2, true)}</output></h1>
          <p>{t(`You sold a one-year call for ${n(premium)} and hold just enough of the asset to offset it. Each trade corrects the hedge.`, `Tu as vendu un call d'un an pour ${n(premium)} et tu détiens juste assez d'actif pour le compenser. Chaque transaction corrige la couverture.`)}</p>
        </header>
        <h2>{t("Asset price", "Prix de l'actif")}</h2>
        <Chart height={170} label={t("Asset price over the year", "Prix de l'actif pendant l'année")} xFormat={months} yFormat={(v) => n(v, 0)} upTo={12 * day} series={[{ x: spotX, y: spot, color: volCss(real), width: 2 }]} readout={(v) => `${Math.round((365 * v) / 12)} ${t("days", "jours")}: ${n(sample(spotX, spot, v), 1)}`} />
        <h2>{t("Units of the asset held", "Quantité d'actif détenue")}</h2>
        <Chart height={110} label={t("Hedge over the year", "Couverture pendant l'année")} xFormat={months} yFormat={(v) => n(v, 1)} yDomain={[0, 1.05]} upTo={12 * day} series={[{ x, y: shares, color: "#eaf1f3", width: 1.5, fill: true }]} readout={(v) => n(sample(x, shares, v), 2)} />
        <h2>{t("Running gain or loss", "Gain ou perte en cours")}</h2>
        <Chart height={140} zero label={t("Profit and loss over the year", "Résultat pendant l'année")} xFormat={months} yFormat={(v) => n(v, 1)} upTo={12 * day} series={[{ x, y: pnl, color: current >= 0 ? "#8fe3b4" : "#ff7d8a", width: 2.5 }]} readout={(v) => n(sample(x, pnl, v), 2, true)} />
        <h2>{t("The same sale, 3,000 times over", "La même vente, répétée 3 000 fois")}</h2>
        {many && <Histogram values={many} mark={last} label={t("Distribution of the final result", "Répartition du résultat final")} />}
        <p className="reading">
          {t(`${n(mean, 2, true)} on average, give or take ${n(dev)}. The line marks this year.`, `${n(mean, 2, true)} en moyenne, à ${n(dev)} près. Le trait marque cette année.`)}{" "}
          {Math.abs(sold - real) < 0.005 ? (cost > 0 ? t("With a fair price, only the trading costs remain.", "À un prix juste, il ne reste que les frais.") : t("A fair price leaves nothing to win on average. Now sell vol above what the market delivers.", "À un prix juste, il n'y a rien à gagner en moyenne. Vends maintenant une vol plus haute que celle du marché."))
            : sold > real ? t("You sold more movement than came: that gap is the profit.", "Tu as vendu plus de mouvement qu'il n'en est venu : cet écart est ton gain.")
            : t("The market moved more than you were paid for.", "Le marché a plus bougé que ce qu'on t'a payé.")}
        </p>
      </div>
    </section>
  );
}
