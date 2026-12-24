import { useEffect, useState } from "react";
import { background } from "./engine/client";
import { Slider, useText } from "./lib";

const PATHS = 20000;
interface Run { start: number; aad?: number; bump?: number; guess: number; gap?: number }

export default function Race() {
  const { t, n } = useText();
  const [periods, setPeriods] = useState(32), [run, setRun] = useState<Run | null>(null), [clock, setClock] = useState(0);
  const inputs = 2 * periods + 2, busy = run !== null && run.bump === undefined;
  useEffect(() => {
    if (!busy) return;
    let frame = 0;
    const tick = () => { setClock(performance.now() - run!.start); frame = requestAnimationFrame(tick); };
    frame = requestAnimationFrame(tick);
    return () => cancelAnimationFrame(frame);
  }, [busy, run]);

  const start = async () => {
    // A short run first, so that neither lane pays for compiling the engine. Then one plain
    // price tells how long bumping should take.
    setRun({ start: performance.now(), guess: Infinity });
    await Promise.all([background[0].run("raceAad", periods, 4000), background[1].run("raceBump", periods, 1000)]);
    const { ms } = await background[0].run("racePrice", periods, PATHS);
    const s: Run = { start: performance.now(), guess: 0.15 * 2 * inputs * ms };
    setClock(0); setRun(s);
    const a = background[0].run("raceAad", periods, PATHS).then((r) => { setRun((x) => x && { ...x, aad: r.ms }); return r.value as Float64Array; });
    const b = background[1].run("raceBump", periods, PATHS).then((r) => { setRun((x) => x && { ...x, bump: r.ms }); return r.value as Float64Array; });
    const [x, y] = await Promise.all([a, b]);
    setRun((r) => r && { ...r, gap: Math.max(...x.map((v, i) => Math.abs(v - y[i]))) });
  };
  const ms = (v: number) => (v < 1000 ? `${n(v, 0)} ms` : `${n(v / 1000, 2)} s`);
  const lane = (name: string, text: string, done: number | undefined, guess: number, tone: string) => (
    <div className="lane">
      <h2>{name}</h2><p>{text}</p>
      <div className="track"><i style={{ transform: `scaleX(${!run ? 0 : done !== undefined ? 1 : Math.min(clock / guess, 0.97)})`, background: tone }} /></div>
      <output>{!run ? "" : ms(done ?? clock)}</output>
    </div>
  );
  return (
    <section className="race">
      <header>
        <h1>{run?.aad && run.bump ? t(`${n(run.bump / run.aad, 0)} times faster, for the same ${inputs} numbers`, `${n(run.bump / run.aad, 0)} fois plus vite, pour les mêmes ${inputs} nombres`) : t("Two ways to ask how a price reacts", "Deux façons de demander comment un prix réagit")}</h1>
        <p>{t("A bank needs the sensitivity of each price to every rate and every volatility it depends on. Both methods run now, on your device, on the same simulated paths.", "Une banque a besoin de la sensibilité de chaque prix à chaque taux et à chaque volatilité dont il dépend. Les deux méthodes tournent maintenant, sur ton appareil, avec les mêmes trajectoires.")}</p>
      </header>
      <div className="race-setup">
        <Slider label={t("Market inputs", "Données de marché")} value={periods} min={1} max={64} step={1} show={n(inputs, 0)} onChange={(v) => { if (!busy) { setPeriods(v); setRun(null); } }} />
        <button className="primary" disabled={busy} onClick={start}>{busy ? t("Running…", "En cours…") : run ? t("Run again", "Relancer") : t("Start the race", "Lancer la course")}</button>
      </div>
      {lane(t("Backward, once", "À l'envers, une fois"), t("Adjoint differentiation records one calculation and walks it back. One pass gives every sensitivity.", "La différentiation adjointe enregistre un calcul et le remonte. Un seul passage donne toutes les sensibilités."), run?.aad, (run?.guess ?? 1) / 9, "#45b39c")}
      {lane(t("Nudge and repeat", "Secouer et recommencer"), t(`Move each input up, then down, and price again: ${2 * inputs} more prices on the same draws.`, `Bouger chaque donnée vers le haut, puis vers le bas, et recalculer : ${2 * inputs} prix de plus, avec les mêmes tirages.`), run?.bump, run?.guess ?? 1, "#f39a4f")}
      {run?.gap !== undefined && <p className="reading" role="status">{t(`Largest difference between the two sets of answers: ${n(run.gap, 4)}.`, `Plus grand écart entre les deux séries de réponses : ${n(run.gap, 4)}.`)}</p>}
    </section>
  );
}
