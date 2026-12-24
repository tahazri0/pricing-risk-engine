import "@fontsource-variable/mona-sans/wdth.css";
import "./style.css";
import { Component, lazy, StrictMode, type ReactNode, Suspense, useEffect, useState } from "react";
import { createRoot } from "react-dom/client";
import BookView from "./Book";
import { loadEngine, type Engine } from "./engine/load";
import Hedge from "./Hedge";
import { EngineContext, LangContext, type Lang } from "./lib";
import Pricer, { START, type Contract } from "./Pricer";
import Race from "./Race";

const Surface = lazy(() => import("./Surface"));
const TABS = [["surface", "Surface", "Surface"], ["price", "Price", "Prix"], ["hedge", "Hedge", "Couverture"], ["risk", "Risk", "Risque"], ["speed", "Speed", "Vitesse"]] as const;
type Tab = (typeof TABS)[number][0];
const fromHash = (): Tab => TABS.find(([id]) => `#${id}` === location.hash)?.[0] ?? "surface";
const firstLang = (): Lang => {
  try { const saved = localStorage.getItem("lang"); if (saved === "en" || saved === "fr") return saved; } catch { /* storage may be blocked */ }
  return navigator.language.startsWith("fr") ? "fr" : "en";
};

/** Keeps the rest of the page alive if one screen fails. */
class Guard extends Component<{ children: ReactNode; message: string; retry: string }, { failed: boolean }> {
  state = { failed: false };
  static getDerivedStateFromError() { return { failed: true }; }
  render() {
    if (!this.state.failed) return this.props.children;
    return <div className="message"><p>{this.props.message}</p><button className="primary" onClick={() => this.setState({ failed: false })}>{this.props.retry}</button></div>;
  }
}

function App() {
  const [engine, setEngine] = useState<Engine | null>(null), [failed, setFailed] = useState(false);
  const [tab, setTab] = useState(fromHash), [lang, setLang] = useState(firstLang), [contract, setContract] = useState<Contract>(START);
  useEffect(() => { loadEngine().then(setEngine, () => setFailed(true)); }, []);
  useEffect(() => { const f = () => { setTab(fromHash()); scrollTo(0, 0); }; addEventListener("hashchange", f); return () => removeEventListener("hashchange", f); }, []);
  useEffect(() => { document.documentElement.lang = lang; try { localStorage.setItem("lang", lang); } catch { /* storage may be blocked */ } }, [lang]);
  const fr = lang === "fr";
  return (
    <LangContext value={lang}>
      <header className="bar">
        <a className="brand" href="#surface">pricing-risk-engine</a>
        <nav aria-label={fr ? "Écrans" : "Screens"}>{TABS.map(([id, en, french]) => <a key={id} href={`#${id}`} aria-current={id === tab ? "page" : undefined}>{fr ? french : en}</a>)}</nav>
        <a className="code" href="https://github.com/tahazri0/pricing-risk-engine">{fr ? "Code source" : "Source code"}</a>
        <button className="lang" onClick={() => setLang(fr ? "en" : "fr")} lang={fr ? "en" : "fr"}>{fr ? "English" : "Français"}</button>
      </header>
      <main>
        {failed ? <p className="message">{fr ? "Le moteur n'a pas pu se charger. Ce site demande un navigateur récent avec WebAssembly : mets-le à jour, puis recharge la page." : "The engine could not load. This site needs a recent browser with WebAssembly: update yours, then reload the page."}</p>
          : !engine ? <p className="message">{fr ? "Chargement du moteur C++…" : "Loading the C++ engine…"}</p>
          : <EngineContext value={engine}><Guard key={tab} message={fr ? "Le moteur a refusé ces valeurs." : "The engine rejected these values."} retry={fr ? "Repartir des valeurs de départ" : "Start again from the first values"}>
              {tab === "surface" && <Suspense><Surface onPrice={(c) => { setContract({ ...START, ...c }); location.hash = "price"; }} /></Suspense>}
              {tab === "price" && <Pricer contract={contract} onChange={setContract} />}
              {tab === "hedge" && <Hedge />}
              {tab === "risk" && <BookView />}
              {tab === "speed" && <Race />}
            </Guard></EngineContext>}
      </main>
    </LangContext>
  );
}

createRoot(document.getElementById("root")!).render(<StrictMode><App /></StrictMode>);
if (import.meta.env.PROD && "serviceWorker" in navigator) navigator.serviceWorker.register("./sw.js").catch(() => {});
