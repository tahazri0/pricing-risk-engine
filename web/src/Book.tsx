import { useEffect, useMemo, useRef, useState } from "react";
import { Choice, linspace, Slider, spy, useEngine, useText, useWidth } from "./lib";

interface Line { id: number; call: boolean; strike: number; expiry: string; contracts: number }
const example: Line[] = spy.book.map((b, id) => ({ id, call: b.type === "call", strike: b.strike, expiry: b.expiry, contracts: b.contracts }));
const NX = 33, NY = 17, SPOT = 0.2, VOL_LO = -0.08, VOL_HI = 0.24;
const sviFlat = spy.slices.flatMap((s) => s.svi), T = spy.slices.map((s) => s.t);

const mix = (a: number[], b: number[], u: number) => a.map((x, i) => x + u * (b[i] - x));
function pnlColor(v: number, scale: number) {
  const u = Math.sign(v) * Math.min(Math.sqrt(Math.abs(v) / scale), 1), rest = [28, 45, 55];
  return u >= 0 ? mix(rest, [143, 227, 180], u) : mix(rest, [255, 98, 116], -u);
}

export default function BookView() {
  const engine = useEngine(), { t, n, pct, money, date } = useText();
  const [lines, setLines] = useState(example), [hedged, setHedged] = useState(true), [days, setDays] = useState(0);
  const [move, setMove] = useState({ spot: -0.08, vol: 0.06 });
  const [ref, width] = useWidth<HTMLDivElement>(), canvas = useRef<HTMLCanvasElement>(null);

  const { book, map, shares, greeks } = useMemo(() => {
    const flat = lines.flatMap((l) => { const s = spy.slices.find((x) => x.expiry === l.expiry)!; return [l.call ? 1 : 0, 1, l.strike, s.t, 100 * l.contracts]; });
    // One carry rate for the book: the one of its first expiry, as in the published report.
    const carry = spy.slices.find((s) => s.expiry === lines[0]?.expiry)?.dividend ?? 0;
    // 400 tree steps give the published figures. The colours of the map need fewer.
    const make = (q: number, steps = 400) => new engine.Book(flat, q, spy.spot, carry, spy.curve.times, spy.curve.rates, T, sviFlat, steps);
    const bare = make(0), delta = bare.greeks()[1];
    if (!hedged) return { book: bare, map: make(0, 100), shares: 0, greeks: bare.greeks() };
    bare.delete();
    const b = make(-Math.round(delta));
    return { book: b, map: make(-Math.round(delta), 100), shares: -Math.round(delta), greeks: b.greeks() };
  }, [engine, lines, hedged]);
  

  const cells = useMemo(() => {
    const shocks: number[] = [];
    for (const v of linspace(VOL_HI, VOL_LO, NY)) for (const s of linspace(-SPOT, SPOT, NX)) shocks.push(s, v, days);
    return map.pnl(shocks);
  }, [map, days]);
  const here = book.pnl([move.spot, move.vol, days])[0];
  const scale = Math.max(1, ...Array.from(cells, Math.abs));

  useEffect(() => {
    const ctx = canvas.current!.getContext("2d")!, image = ctx.createImageData(NX, NY);
    cells.forEach((v, i) => { const [r, g, b] = pnlColor(v, scale); image.data.set([r, g, b, 255], 4 * i); });
    ctx.putImageData(image, 0, 0);
  }, [cells, scale]);

  const drag = (e: React.PointerEvent) => {
    if (e.type === "pointermove" && !(e.buttons & 1)) return;
    if (e.type === "pointerdown") e.currentTarget.setPointerCapture(e.pointerId);
    const b = e.currentTarget.getBoundingClientRect(), u = Math.min(Math.max((e.clientX - b.left) / b.width, 0), 1), v = Math.min(Math.max((e.clientY - b.top) / b.height, 0), 1);
    setMove({ spot: -SPOT + 2 * SPOT * u, vol: VOL_HI + (VOL_LO - VOL_HI) * v });
  };
  const key = (e: React.KeyboardEvent) => {
    const step = { ArrowLeft: [-0.01, 0], ArrowRight: [0.01, 0], ArrowUp: [0, 0.01], ArrowDown: [0, -0.01] }[e.key];
    if (!step) return;
    e.preventDefault();
    setMove((m) => ({ spot: Math.min(Math.max(m.spot + step[0], -SPOT), SPOT), vol: Math.min(Math.max(m.vol + step[1], VOL_LO), VOL_HI) }));
  };
  const edit = (id: number, patch: Partial<Line>) => setLines(lines.map((l) => (l.id === id ? { ...l, ...patch } : l)));
  const height = Math.max(240, Math.min(0.56 * width, 440));
  const published = lines === example && hedged;
  const [, delta, gamma, vega, theta] = greeks;
  return (
    <section className="split">
      <aside className="panel book">
        <p className="field">{t("Options on SPY, 100 shares each", "Options sur SPY, 100 actions chacune")}</p>
        {lines.map((l) => (
          <fieldset key={l.id}>
            <legend>{l.contracts < 0 ? t("Sold", "Vendu") : t("Bought", "Acheté")}</legend>
            <input type="number" aria-label={t("Contracts, negative if sold", "Contrats, négatif si vendus")} value={l.contracts} step={5} onChange={(e) => edit(l.id, { contracts: Math.min(Math.max(+e.target.value || 0, -1000), 1000) })} />
            <select aria-label={t("Type", "Type")} value={l.call ? "call" : "put"} onChange={(e) => edit(l.id, { call: e.target.value === "call" })}><option>put</option><option>call</option></select>
            <input type="number" aria-label="Strike" value={l.strike} step={5} onChange={(e) => edit(l.id, { strike: Math.min(Math.max(+e.target.value || 0, 300), 1200) })} />
            <select aria-label={t("Expiry", "Échéance")} value={l.expiry} onChange={(e) => edit(l.id, { expiry: e.target.value })}>{spy.slices.map((s) => <option key={s.expiry} value={s.expiry}>{date(s.expiry)}</option>)}</select>
            <button aria-label={t("Remove this line", "Retirer cette ligne")} disabled={lines.length === 1} onClick={() => setLines(lines.filter((x) => x.id !== l.id))}>×</button>
          </fieldset>
        ))}
        <div className="actions">
          {lines.length < 6 && <button onClick={() => setLines([...lines, { id: Date.now(), call: true, strike: 730, expiry: spy.slices[4].expiry, contracts: 10 }])}>{t("Add an option", "Ajouter une option")}</button>}
          {lines !== example && <button onClick={() => setLines(example)}>{t("Example book", "Portefeuille d'exemple")}</button>}
        </div>
        <Choice label={t("Hedge", "Couverture")} value={hedged ? 1 : 0} onChange={(v) => setHedged(v === 1)} options={[[1, t("Delta-hedged", "Couvert en delta")], [0, t("Unhedged", "Non couvert")]]} />
        <p className="note">{hedged ? (shares >= 0 ? t(`Holds ${n(shares, 0)} SPY shares.`, `Détient ${n(shares, 0)} actions SPY.`) : t(`Short ${n(-shares, 0)} SPY shares.`, `Vendeur de ${n(-shares, 0)} actions SPY.`)) : t("No shares held.", "Aucune action détenue.")}</p>
        <Slider label={t("Days gone by", "Jours écoulés")} value={days} min={0} max={15} step={1} show={n(days, 0)} onChange={setDays} />
      </aside>
      <div className="main">
        <header>
          <h1>{here < 0 ? t("In this scenario the book loses", "Dans ce scénario, le portefeuille perd") : t("In this scenario the book earns", "Dans ce scénario, le portefeuille gagne")} <output className={`big ${here >= 0 ? "up" : "down"}`}>{money(Math.abs(here), false)}</output></h1>
          <p>{t(`SPY ${pct(100 * move.spot, 1, true)}, volatility ${n(100 * move.vol, 1, true)} points. Drag the point to try another market.`, `SPY ${pct(100 * move.spot, 1, true)}, volatilité ${n(100 * move.vol, 1, true)} points. Déplace le point pour essayer un autre marché.`)}</p>
        </header>
        <div className="pad-wrap" ref={ref}>
          <div className="pad" style={{ height }} tabIndex={0} role="application" aria-label={t("Market scenario. Use the arrow keys.", "Scénario de marché. Utilise les flèches.")} onPointerDown={drag} onPointerMove={drag} onKeyDown={key}>
            <canvas ref={canvas} width={NX} height={NY} />
            <i className="cross-x" style={{ left: "50%" }} /><i className="cross-y" style={{ top: `${(100 * VOL_HI) / (VOL_HI - VOL_LO)}%` }} />
            <b style={{ left: `${(50 * (move.spot + SPOT)) / SPOT}%`, top: `${(100 * (VOL_HI - move.vol)) / (VOL_HI - VOL_LO)}%` }} />
            <span className="n">{t("Vol", "Vol")} {n(100 * VOL_HI, 0, true)}</span><span className="s">{t("Vol", "Vol")} {n(100 * VOL_LO, 0, true)}</span>
          </div>
          <p className="ends"><span>SPY {pct(-100 * SPOT, 0)}</span><span>{t("today", "aujourd'hui")}</span><span>SPY {pct(100 * SPOT, 0, true)}</span></p>
        </div>
        <dl className="facts">
          <div><dt>{t("SPY gains 1%", "SPY gagne 1 %")}</dt><dd>{money(0.01 * spy.spot * delta + 0.5 * gamma * (0.01 * spy.spot) ** 2)}</dd></div>
          <div><dt>{t("Vol gains 1 point", "La vol gagne 1 point")}</dt><dd>{money(vega)}</dd></div>
          <div><dt>{t("A quiet day passes", "Un jour calme passe")}</dt><dd>{money(theta)}</dd></div>
        </dl>
        <p className="reading">{published ? t(
          `Replayed over 500 past days, this hedged book loses more than ${money(spy.risk.var99, false)} on one day in a hundred. Its worst days average ${money(spy.risk.es975, false)}, and the worst of all, ${date(spy.risk.worst_day.date)}, was a rally.`,
          `Rejoué sur 500 jours passés, ce portefeuille couvert perd plus de ${money(spy.risk.var99, false)} un jour sur cent. Ses pires jours coûtent ${money(spy.risk.es975, false)} en moyenne, et le pire de tous, le ${date(spy.risk.worst_day.date)}, était une hausse.`)
          : t("The published VaR and expected shortfall apply to the hedged example book only.", "La VaR et l'expected shortfall publiés concernent seulement le portefeuille d'exemple couvert.")}</p>
      </div>
    </section>
  );
}
