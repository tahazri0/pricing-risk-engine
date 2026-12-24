import { useDeferredValue, useMemo, useState } from "react";
import { Chart, sample } from "./Chart";
import { Choice, linspace, Slider, useEngine, useText, volCss } from "./lib";
import type { Engine } from "./engine/load";

export interface Contract { call: boolean; american: boolean; spot: number; strike: number; maturity: number; rate: number; dividend: number; vol: number }
export const START: Contract = { call: true, american: false, spot: 100, strike: 100, maturity: 1, rate: 0.05, dividend: 0, vol: 0.2 };

const args = (c: Contract) => [c.call, c.american, c.spot, c.strike, c.maturity, c.rate, c.dividend, c.vol] as const;

/** Price and time of one call. Browsers round their clocks, so the call is repeated for 3 ms. */
function timed(e: Engine, method: number, size: number, c: Contract) {
  let runs = 0, out = e.price(method, size, ...args(c)), elapsed = 0;
  const start = performance.now();
  do { out = e.price(method, size, ...args(c)); runs++; elapsed = performance.now() - start; } while (elapsed < 3);
  return { price: out[0], error: out[1], us: (1000 * elapsed) / runs };
}

export default function Pricer({ contract: c, onChange }: { contract: Contract; onChange: (c: Contract) => void }) {
  const engine = useEngine(), { t, n, pct } = useText();
  const [curve, setCurve] = useState(0);
  const slow = useDeferredValue(c);
  const set = (patch: Partial<Contract>) => onChange({ ...c, ...patch });

  const now = useMemo(() => engine.greeks(c.call, c.american, [c.spot], c.strike, c.maturity, c.rate, c.dividend, c.vol, 300), [engine, c]);
  const rows = useMemo(() => {
    const list: { name: string; detail: string; r: { price: number; error: number; us: number } }[] = [];
    if (!slow.american) list.push({ name: t("Closed form", "Formule"), detail: "Black-Scholes", r: timed(engine, 0, 0, slow) });
    list.push({ name: t("Tree", "Arbre"), detail: t("1,000 steps", "1 000 pas"), r: timed(engine, 1, 1000, slow) });
    list.push({ name: t("Grid", "Grille"), detail: "400 × 400", r: timed(engine, 2, 400, slow) });
    if (!slow.american) list.push({ name: "Monte Carlo", detail: t("20,000 draws", "20 000 tirages"), r: timed(engine, 3, 20000, slow) });
    return list;
  }, [engine, slow, t]);

  const xs = useMemo(() => linspace(c.strike * 0.5, c.strike * 1.5, 61), [c.strike]);
  const table = useMemo(() => engine.greeks(slow.call, slow.american, xs, slow.strike, slow.maturity, slow.rate, slow.dividend, slow.vol, 80), [engine, slow, xs]);
  const scale = [1, 1, 1, 0.01, 1 / 365, 0.01];
  const ys = xs.map((_, i) => table[6 * i + curve] * scale[curve]);
  const payoff = xs.map((s) => Math.max(c.call ? s - c.strike : c.strike - s, 0));
  const names = [t("Price", "Prix"), "Delta", "Gamma", "Vega", "Theta", "Rho"];
  const meaning = [
    "",
    t("if the asset gains 1", "si l'actif gagne 1"),
    t("change in delta if the asset gains 1", "variation du delta si l'actif gagne 1"),
    t("if vol gains 1 point", "si la vol gagne 1 point"),
    t("when one day passes", "quand un jour passe"),
    t("if rates gain 1 point", "si les taux gagnent 1 point"),
  ];
  const color = volCss(c.vol), top = Math.max(c.spot, c.strike);
  const best = rows[0].r.price;

  return (
    <section className="split" style={{ "--tone": color } as React.CSSProperties}>
      <aside className="panel">
        <Choice label={t("Type", "Type")} value={c.call ? 1 : 0} onChange={(v) => set({ call: v === 1 })} options={[[1, t("Call, right to buy", "Call, droit d'acheter")], [0, t("Put, right to sell", "Put, droit de vendre")]]} />
        <Choice label={t("Exercise", "Exercice")} value={c.american ? 1 : 0} onChange={(v) => set({ american: v === 1 })} options={[[0, t("European", "Européenne")], [1, t("American", "Américaine")]]} />
        <Slider label={t("Asset price", "Prix de l'actif")} value={c.spot} min={c.strike * 0.5} max={c.strike * 1.5} step={top / 1000} show={n(c.spot)} onChange={(spot) => set({ spot })} />
        <Slider label="Strike" value={c.strike} min={Math.min(50, c.strike)} max={Math.max(150, 1.2 * c.strike)} step={1} show={n(c.strike, 0)} onChange={(strike) => set({ strike, spot: Math.min(Math.max(c.spot, strike * 0.5), strike * 1.5) })} />
        <Slider label={t("Volatility", "Volatilité")} value={c.vol} min={0.05} max={0.8} step={0.005} show={`${pct(100 * c.vol, 1)}`} color={color} onChange={(vol) => set({ vol })} />
        <Slider label={t("Time left", "Temps restant")} value={c.maturity} min={7 / 365} max={3} step={1 / 365} show={c.maturity < 1 ? `${Math.round(365 * c.maturity)} ${t("days", "jours")}` : `${n(c.maturity)} ${t("years", "ans")}`} onChange={(maturity) => set({ maturity })} />
        <Slider label={t("Interest rate", "Taux d'intérêt")} value={c.rate} min={0} max={0.1} step={0.0005} show={`${pct(100 * c.rate, 2)}`} onChange={(rate) => set({ rate })} />
        <Slider label={t("Dividend yield", "Dividende")} value={c.dividend} min={-0.02} max={0.08} step={0.0005} show={`${pct(100 * c.dividend, 2)}`} onChange={(dividend) => set({ dividend })} />
      </aside>
      <div className="main">
        <header>
          <h1>{t("This option is worth", "Cette option vaut")} <output className="big">{n(now[0])}</output></h1>
          <p>{c.american ? t("No formula exists for an American option. A tree and a grid find its price, each in its own way.", "Il n'existe pas de formule pour une option américaine. Un arbre et une grille trouvent son prix, chacun à sa façon.")
            : t("Four methods that share no pricing code land on the same price.", "Quatre méthodes, sans code de calcul en commun, tombent sur le même prix.")}</p>
        </header>
        <table className="methods">
          <thead><tr><th>{t("Method", "Méthode")}</th><th>{t("Price", "Prix")}</th><th>{t("Difference", "Écart")}</th><th>{t("Time here", "Temps ici")}</th></tr></thead>
          <tbody>
            {rows.map((r, i) => (
              <tr key={r.name}>
                <th scope="row">{r.name}<small>{r.detail}</small></th>
                <td>{n(r.r.price, 4)}{r.r.error > 0 && <small>± {n(1.96 * r.r.error, 4)}</small>}</td>
                <td>{i === 0 ? "" : n(r.r.price - best, 4, true)}</td>
                <td>{r.r.us < 1000 ? `${n(r.r.us, r.r.us < 10 ? 2 : 0)} µs` : `${n(r.r.us / 1000, 1)} ms`}</td>
              </tr>
            ))}
          </tbody>
        </table>
        <div className="greeks" role="radiogroup" aria-label={t("Curve to draw", "Courbe à tracer")}>
          {names.map((name, i) => (
            <button key={name} role="radio" aria-checked={i === curve} onClick={() => setCurve(i)}>
              <span>{name}</span><output>{n(now[i] * scale[i], i === 0 ? 2 : 3, i > 0)}</output><small>{meaning[i]}</small>
            </button>
          ))}
        </div>
        <Chart height={280} label={`${names[curve]} ${t("against the asset price", "selon le prix de l'actif")}`} zero markX={c.spot} xFormat={(v) => n(v, 0)} yFormat={(v) => n(v, Math.max(...ys.map(Math.abs)) < 0.2 ? 3 : Math.max(...ys.map(Math.abs)) < 3 ? 2 : 0)}
          series={curve === 0 ? [{ x: xs, y: ys, color, width: 2.5, fill: true }, { x: xs, y: payoff, color: "#8fa5af", dash: "3 4", width: 1.5 }] : [{ x: xs, y: ys, color, width: 2.5, fill: true }]}
          readout={(x) => `${n(x, 1)}: ${n(sample(xs, ys, x), 3)}`} />
        <p className="legend"><i style={{ background: color }} />{names[curve]} {t("today, by asset price", "aujourd'hui, selon le prix de l'actif")}{curve === 0 && <><i className="dashed" />{t("Payoff at expiry", "Paiement à l'échéance")}</>}</p>
      </div>
    </section>
  );
}
