import { useEffect, useMemo, useRef, useState } from "react";
import { Chart, sample } from "./Chart";
import { background } from "./engine/client";
import { atTime, Choice, linspace, Slider, spy, useEngine, useText, volCss } from "./lib";
import type { Contract } from "./Pricer";
import { makeGrid, SurfaceScene, type Label, type Probe } from "./scene";

const T = spy.slices.map((s) => s.t);
const SVI = spy.slices.map((s) => s.svi);
const grid = makeGrid(spy.slices, 46, 48);
const SVI_LIMITS: [number, number, number][] = [[-0.2, 0.1, 0.0005], [0.005, 0.6, 0.001], [-0.95, 0.95, 0.01], [-0.3, 0.5, 0.005], [0.01, 0.8, 0.005]];
const HESTON_LIMITS: [number, number, number][] = [[0.002, 0.2, 0.001], [0.2, 12, 0.05], [0.005, 0.2, 0.001], [0.05, 3, 0.01], [-0.95, 0.95, 0.01]];

// The market points Heston is compared with: twelve strikes on each quoted expiry of the SVI surface.
const points = spy.slices.flatMap((s) => linspace(s.kMin, s.kMax, 12).map((k) => ({ k, t: s.t })));

export default function Surface({ onPrice }: { onPrice: (c: Partial<Contract>) => void }) {
  const engine = useEngine(), { t, n, pct, date } = useText();
  const [model, setModel] = useState<"svi" | "heston">("svi");
  const [svi, setSvi] = useState(SVI);
  const [heston, setHeston] = useState(spy.heston);
  const [pick, setPick] = useState(4);
  const [probe, setProbe] = useState<Probe | null>(null);
  const [fitting, setFitting] = useState(false);
  const host = useRef<HTMLDivElement>(null), overlay = useRef<HTMLDivElement>(null), scene = useRef<SurfaceScene>(null);

  const vols = useMemo(
    () => engine.volGrid(model === "svi" ? 0 : 1, model === "svi" ? svi.flat() : heston, T, grid.times, grid.kMin, grid.kMax, grid.n),
    [engine, model, svi, heston],
  );
  const labels = useMemo(() => {
    const out: Label[] = [0, 4, 7, 9].map((i) => ({ text: `${Math.round(365 * T[i])} ${t("days", "jours")}`, t: T[i] }));
    for (const strike of [500, 600, 700, 800]) out.push({ text: n(strike, 0), k: Math.log(strike / spy.slices[9].forward) });
    return out;
  }, [t, n]);

  const first = useRef(vols);
  first.current = vols;
  useEffect(() => {
    const s = new SurfaceScene(host.current!, overlay.current!, grid, T, first.current, labels);
    s.onProbe = setProbe;
    scene.current = s;
    return () => s.dispose();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [labels[0].text]);
  useEffect(() => scene.current?.set(vols), [vols]);
  useEffect(() => scene.current?.highlight(model === "svi" ? T[pick] : null), [model, pick, labels]);

  const slice = spy.slices[pick];
  const k = useMemo(() => linspace(slice.kMin, slice.kMax, 90), [slice]);
  const market = useMemo(() => engine.sviVols(SVI[pick], [T[pick]], k), [engine, pick, k]);
  const now = useMemo(() => (model === "svi" ? engine.sviVols(svi[pick], [T[pick]], k) : engine.hestonVols(heston, [T[pick]], k)), [engine, model, svi, heston, pick, k]);
  const g = useMemo(() => engine.butterfly(svi[pick], k), [engine, svi, pick, k]);
  const calendar = useMemo(() => {
    // Total variance must grow with maturity on the strikes shared with each neighbour.
    let worst = Infinity;
    for (const j of [pick - 1, pick]) {
      if (j < 0 || j + 1 >= T.length) continue;
      const a = spy.slices[j], b = spy.slices[j + 1];
      const x = linspace(Math.max(a.kMin, b.kMin), Math.min(a.kMax, b.kMax), 60);
      const va = engine.sviVols(svi[j], [a.t], x), vb = engine.sviVols(svi[j + 1], [b.t], x);
      x.forEach((_, i) => (worst = Math.min(worst, vb[i] ** 2 * b.t - va[i] ** 2 * a.t)));
    }
    return worst;
  }, [engine, svi, pick]);
  const rmse = useMemo(() => {
    if (model === "svi") return 0;
    let sum = 0;
    spy.slices.forEach((s, i) => {
      const x = linspace(s.kMin, s.kMax, 12), a = engine.hestonVols(heston, [s.t], x), b = engine.sviVols(SVI[i], [s.t], x);
      x.forEach((_, j) => (sum += (a[j] - b[j]) ** 2));
    });
    return 100 * Math.sqrt(sum / points.length);
  }, [engine, model, heston]);

  const fit = async () => {
    setFitting(true);
    const target = spy.slices.flatMap((s, i) => Array.from(engine.sviVols(SVI[i], [s.t], linspace(s.kMin, s.kMax, 12))));
    try {
      const { value } = await background[0].run("fitHeston", points.map((p) => p.k), points.map((p) => p.t), target);
      setHeston(Array.from(value as Float64Array).slice(0, 5));
    } finally {
      setFitting(false);
    }
  };
  const change = (i: number, v: number) => setSvi(svi.map((s, j) => (j === pick ? s.map((x, m) => (m === i ? v : x)) : s)));

  const minG = Math.min(...g), edited = svi !== SVI;
  const bad = now.some((v) => !(v > 0.001)) ? t("The variance is negative for some strikes, so no price exists there.", "La variance est négative à certains strikes : aucun prix n'existe.")
    : minG < 0 ? t("Butterfly arbitrage: this curve gives some outcomes a negative probability.", "Arbitrage papillon : cette courbe donne une probabilité négative à certains prix finaux.")
    : calendar < 0 ? t("Calendar arbitrage: a longer option would be worth less than a shorter one.", "Arbitrage calendaire : une option plus longue vaudrait moins qu'une plus courte.")
    : null;
  const strikes = k.map((x) => slice.forward * Math.exp(x)), kOf = (strike: number) => Math.log(strike / slice.forward);
  const sviNames = [t("Level", "Niveau"), t("Wing slope", "Pente des bords"), t("Tilt", "Inclinaison"), t("Centre", "Centre"), t("Roundness", "Arrondi")];
  const hestonNames = [t("Vol today", "Vol aujourd'hui"), t("Pull to the mean", "Retour à la moyenne"), t("Long-run vol", "Vol à long terme"), t("Vol of vol", "Vol de la vol"), t("Link with the index", "Lien avec l'indice")];
  const show = (i: number, v: number) => (model === "heston" && (i === 0 || i === 2) ? `${pct(100 * Math.sqrt(v), 1)}` : n(v, i === 0 ? 4 : 2));
  const tone = volCss(sample(k, now, Math.min(Math.max(0, k[0]), k[k.length - 1])));

  return (
    <section className="surface-view">
      <div className="scene">
        <div className="stage-title">
          <h1>{t("The fear in the S&P\u00a0500, strike by strike", "La peur dans le S&P\u00a0500, strike par strike")}</h1>
          <p>{t(`Height and colour show how much movement SPY options were pricing on ${date(spy.date)}. Drag to turn it, change a parameter to bend it.`, `La hauteur et la couleur montrent l'ampleur des mouvements que les options SPY anticipaient le ${date(spy.date)}. Fais glisser pour tourner, change un paramètre pour déformer.`)}</p>
        </div>
        <div className="stage" ref={host}>
        <div className="axis-labels" ref={overlay} aria-hidden="true" />
        {probe && (
          <div className="probe" style={{ left: probe.x, top: probe.y }}>
            <strong style={{ color: volCss(probe.vol) }}>{pct(100 * probe.vol, 1)}</strong>
            <span>{t("strike", "strike")} {n(atTime(probe.t, (s) => s.forward) * Math.exp(probe.k), 0)}, {Math.round(365 * probe.t)} {t("days", "jours")}</span>
          </div>
        )}
        </div>
      </div>
      <aside className="panel" style={{ "--tone": tone } as React.CSSProperties}>
        <Choice label={t("Model", "Modèle")} value={model} onChange={setModel} options={[["svi", "SVI"], ["heston", "Heston"]]} />
        <p className="note">
          {model === "svi" ? t("One curve per expiry, five parameters each.", "Une courbe par échéance, cinq paramètres chacune.")
            : t("One model for the whole surface, five parameters in all.", "Un seul modèle pour toute la surface, cinq paramètres en tout.")}
        </p>
        <label className="select"><span>{t("Expiry", "Échéance")}</span>
          <select value={pick} onChange={(e) => setPick(+e.target.value)}>
            {spy.slices.map((s, i) => <option key={s.expiry} value={i}>{date(s.expiry)}, {Math.round(365 * s.t)} {t("days", "jours")}</option>)}
          </select>
        </label>
        <Chart height={170} label={t("Implied volatility by strike", "Volatilité implicite par strike")} xFormat={(v) => n(v, 0)} yFormat={(v) => `${pct(100 * v, 0)}`}
          series={[{ x: strikes, y: now, color: tone, width: 2.5 }, { x: strikes, y: market, color: "#8fa5af", dash: "3 4", width: 1.5 }]}
          readout={(x) => `${n(x, 0)}: ${pct(100 * sample(k, now, kOf(x)), 1)} (${t("market", "marché")} ${pct(100 * sample(k, market, kOf(x)), 1)})`} />
        <p className="legend"><i style={{ background: tone }} />{model === "svi" ? "SVI" : "Heston"}<i className="dashed" />{t("Fit to the market", "Calage sur le marché")}</p>
        {(model === "svi" ? svi[pick] : heston).map((v, i) => {
          const [lo, hi, step] = (model === "svi" ? SVI_LIMITS : HESTON_LIMITS)[i];
          return <Slider key={model + i} label={(model === "svi" ? sviNames : hestonNames)[i]} value={v} min={lo} max={hi} step={step} show={show(i, v)}
            onChange={(x) => (model === "svi" ? change(i, x) : setHeston(heston.map((h, j) => (j === i ? x : h))))} />;
        })}
        {model === "svi" ? (
          <p className={bad ? "verdict bad" : "verdict"} role="status">{bad ?? t("No arbitrage on the quoted strikes.", "Aucun arbitrage sur les strikes cotés.")}</p>
        ) : (
          <p className="verdict" role="status">{t(`${n(rmse)} vol points from the market on average.`, `${n(rmse)} point de vol d'écart moyen avec le marché.`)}</p>
        )}
        <div className="actions">
          {model === "heston" && <button className="primary" disabled={fitting} onClick={fit}>{fitting ? t("Fitting…", "Calage…") : t("Fit to the market", "Caler sur le marché")}</button>}
          {model === "svi" && edited && <button onClick={() => setSvi(SVI)}>{t("Back to the market", "Revenir au marché")}</button>}
          <button onClick={() => onPrice({ spot: spy.spot, strike: Math.round(slice.forward), maturity: slice.t, rate: slice.rate, dividend: slice.dividend, vol: sample(k, now, 0), american: true })}>{t("Price an option here", "Pricer une option ici")}</button>
        </div>
      </aside>
    </section>
  );
}
