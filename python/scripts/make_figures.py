"""Draw the figures from the files in data/ and results/.

Usage: python python/scripts/make_figures.py [--lang en|fr] [--out docs/figures]
"""

import argparse
import json
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from matplotlib.colors import LinearSegmentedColormap, TwoSlopeNorm

ROOT = Path(__file__).resolve().parents[2]
BLUE, ORANGE, GREEN, RED, GREY, INK = "#2563a8", "#d9730d", "#2f8f5b", "#b83232", "#8a8f98", "#22262b"
plt.rcParams.update({
    "font.family": ["Inter", "DejaVu Sans"], "font.size": 10, "axes.edgecolor": GREY,
    "axes.labelcolor": INK, "text.color": INK, "xtick.color": INK, "ytick.color": INK,
    "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True, "grid.color": "#e6e8eb",
    "axes.axisbelow": True, "axes.titlelocation": "left", "axes.titleweight": "semibold",
    "axes.titlesize": 11, "legend.frameon": False, "savefig.dpi": 200, "savefig.bbox": "tight"})

TEXT = {
    "en": {
        "conv_x": "Steps (tree, PDE) or samples (Monte Carlo)", "conv_y": "Error against closed form",
        "tree": "Binomial tree", "pde": "PDE, Crank-Nicolson", "mc_plain": "Monte Carlo (std. error)",
        "mc_reduced": "Monte Carlo, variance reduced", "k": "Log-moneyness ln(K/F)", "iv": "Implied vol (%)",
        "quotes": "Quotes", "fit": "SVI fit", "days": "days", "expiry": "Days to expiry",
        "inputs": "Number of market inputs", "ms": "Time (ms)", "price": "One price",
        "aad": "All sensitivities, AAD", "bump": "All sensitivities, bump",
        "pnl": "One-day P&L (thousand $)", "freq": "Days", "hedged": "Delta-hedged book",
        "unhedged": "Unhedged book", "spot": "Spot move", "vol": "Vol move (points)",
        "actual": "Full revaluation (thousand $)", "taylor": "Greeks estimate (thousand $)",
        "simple": "Delta, gamma, vega", "cross": "+ vanna, volga",
        "freq_x": "Hedges per year", "sd": "Std. dev. of final P&L ($)", "sim": "Simulation",
        "law": "1/√n", "costs": "With 0.05 % trading costs", "rv": "Realized vol (%)",
        "mean": "Final P&L ($)", "band": "Mean ± 1 std. dev.", "sold": "Vol sold: 20 %",
        "heston": "Heston, 5 parameters in all", "svi": "SVI, 5 per expiry"},
    "fr": {
        "conv_x": "Nombre de pas (arbre, EDP) ou de tirages (Monte Carlo)",
        "conv_y": "Erreur par rapport à la formule", "tree": "Arbre binomial",
        "pde": "EDP, Crank-Nicolson", "mc_plain": "Monte Carlo (erreur type)",
        "mc_reduced": "Monte Carlo, variance réduite", "k": "Position du strike ln(K/F)",
        "iv": "Volatilité implicite (%)", "quotes": "Prix du marché", "fit": "Courbe SVI", "days": "jours",
        "expiry": "Jours avant échéance", "inputs": "Nombre de données de marché", "ms": "Temps (ms)",
        "price": "Un seul prix", "aad": "Toutes les sensibilités, AAD",
        "bump": "Toutes les sensibilités, bump", "pnl": "P&L sur un jour (milliers de $)", "freq": "Jours",
        "hedged": "Portefeuille couvert en delta", "unhedged": "Portefeuille non couvert",
        "spot": "Mouvement de l'indice", "vol": "Mouvement de la vol (points)",
        "actual": "Recalcul complet (milliers de $)", "taylor": "Estimation par les greeks (milliers de $)",
        "simple": "Delta, gamma, vega", "cross": "+ vanna, volga",
        "freq_x": "Couvertures par an", "sd": "Écart-type du résultat (€)", "sim": "Simulation",
        "law": "1/√n", "costs": "Avec 0,05 % de frais", "rv": "Volatilité réelle (%)",
        "mean": "Résultat final (€)", "band": "Moyenne ± 1 écart-type", "sold": "Volatilité vendue : 20 %",
        "heston": "Heston, 5 paramètres en tout", "svi": "SVI, 5 par échéance"}}


def convergence(ax, t):
    data = pd.read_csv(ROOT / "results" / "convergence.csv")
    for method, color, marker in (("tree", BLUE, "o"), ("pde", GREEN, "s"), ("mc_plain", GREY, "^"),
                                  ("mc_reduced", ORANGE, "D")):
        d = data[data["method"] == method]
        ax.loglog(d["size"], d["error"], color=color, marker=marker, ms=4, label=t[method])
    ax.set(xlabel=t["conv_x"], ylabel=t["conv_y"])
    ax.legend(fontsize=9)


def smiles(fig, t):
    points = pd.read_csv(ROOT / "data" / "implied_vols.csv")
    slices = pd.read_csv(ROOT / "data" / "svi_slices.csv")
    for ax, i in zip(fig.subplots(2, 3).flat, (0, 2, 4, 6, 7, 9)):
        s = slices.iloc[i]
        d = points[points["expiry"] == s["expiry"]]
        k = np.linspace(d["k"].min(), d["k"].max(), 300)
        y = k - s["m"]
        w = s["a"] + s["b"] * (s["rho"] * y + np.sqrt(y**2 + s["s"] ** 2))
        ax.plot(d["k"], 100 * d["iv"], ".", color=BLUE, ms=4, alpha=0.6, label=t["quotes"])
        ax.plot(k, 100 * np.sqrt(w / s["t"]), color=ORANGE, lw=1.6, label=t["fit"])
        ax.set_title(f"{365 * s['t']:.0f} {t['days']}")
        if i == 0:
            ax.legend(fontsize=9)
        if ax.get_subplotspec().is_first_col():
            ax.set_ylabel(t["iv"])
        if ax.get_subplotspec().is_last_row():
            ax.set_xlabel(t["k"])


def surface(fig, t):
    s = pd.read_csv(ROOT / "data" / "svi_slices.csv")
    k = np.linspace(-0.15, 0.08, 80)
    y = k[None, :] - s["m"].to_numpy()[:, None]
    w = s["a"].to_numpy()[:, None] + s["b"].to_numpy()[:, None] * (
        s["rho"].to_numpy()[:, None] * y + np.sqrt(y**2 + s["s"].to_numpy()[:, None] ** 2))
    vol = 100 * np.sqrt(w / s["t"].to_numpy()[:, None])
    ax = fig.add_subplot(projection="3d")
    days = 365 * s["t"].to_numpy()
    ax.plot_surface(np.tile(k, (len(s), 1)), np.tile(days[:, None], (1, len(k))), vol, cmap="viridis",
                    lw=0, antialiased=True, rcount=len(s), ccount=80)
    ax.set_xlabel(t["k"], labelpad=8)
    ax.set_ylabel(t["expiry"], labelpad=8)
    ax.set_zlabel(t["iv"], labelpad=4)
    ax.view_init(24, -52)
    ax.set_box_aspect(None, zoom=0.86)


def aad(ax, t):
    d = pd.read_csv(ROOT / "results" / "aad_scaling.csv")
    for column, color, name in (("bump_ms", GREY, "bump"), ("aad_ms", ORANGE, "aad"),
                                ("price_ms", BLUE, "price")):
        ax.loglog(d["inputs"], d[column], color=color, marker="o", ms=4, label=t[name])
    ax.set_xticks(d["inputs"], d["inputs"])
    ax.minorticks_off()
    ax.set(xlabel=t["inputs"], ylabel=t["ms"])
    last = d.iloc[-1]
    ax.annotate(f"× {last['bump_ms'] / last['aad_ms']:.0f}", (last["inputs"], np.sqrt(
        last["bump_ms"] * last["aad_ms"])), ha="right", va="center", weight="semibold")
    ax.legend(fontsize=9)


def histogram(ax, t):
    d = pd.read_csv(ROOT / "results" / "historical_pnl.csv").iloc[-500:]
    report = json.loads((ROOT / "results" / "risk_report.json").read_text())
    bins = np.linspace(-60, 30, 61)
    ax.hist(np.clip(d["pnl_unhedged"] / 1e3, -60, 30), bins, color=GREY, alpha=0.55, label=t["unhedged"])
    ax.hist(np.clip(d["pnl"] / 1e3, -60, 30), bins, color=BLUE, alpha=0.75, label=t["hedged"])
    for value, name, style in ((report["var99"], "VaR 99 %", "-"), (report["es975"], "ES 97.5 %", "--")):
        ax.axvline(-value / 1e3, color=RED, ls=style, lw=1.4, label=f"{name}: {value / 1e3:.1f}k $")
    ax.set_yscale("symlog", linthresh=1)
    ax.set_yticks([0, 1, 10, 100], ["0", "1", "10", "100"])
    ax.set(xlabel=t["pnl"], ylabel=t["freq"], ylim=(0, None))
    ax.legend(fontsize=9)


def grid(ax, t):
    g = json.loads((ROOT / "results" / "risk_report.json").read_text())["scenario_grid"]
    z = np.array(g["pnl"]) / 1e3
    diverging = LinearSegmentedColormap.from_list("pnl", ["#b83232", "#f7f7f7", "#2563a8"])
    ax.imshow(z, cmap=diverging, norm=TwoSlopeNorm(0, -150, 150), aspect="auto")
    for (i, j), value in np.ndenumerate(z):
        ax.text(j, i, f"{value:,.0f}", ha="center", va="center", fontsize=9,
                color="white" if value < -100 else INK)
    ax.set_xticks(range(z.shape[1]), [f"{100 * s:+.0f} %" for s in g["spot"]])
    ax.set_yticks(range(z.shape[0]), [f"{100 * v:+.0f}" for v in g["vol"]])
    ax.set(xlabel=t["spot"], ylabel=t["vol"])
    ax.grid(False)


def explain(fig, t):
    d = pd.read_csv(ROOT / "results" / "historical_pnl.csv")
    r2 = json.loads((ROOT / "results" / "risk_report.json").read_text())["pnl_explain_r2"]["all_days"]
    axes = fig.subplots(1, 2, sharex=True, sharey=True)
    for ax, column, name, key, color in (
            (axes[0], "explained_simple", "simple", "delta_gamma_vega", GREY),
            (axes[1], "explained", "cross", "with_vanna_volga", BLUE)):
        ax.plot([-40, 20], [-40, 20], color=INK, lw=0.8)
        ax.plot(d["pnl"] / 1e3, d[column] / 1e3, ".", color=color, ms=5, alpha=0.6)
        ax.set(xlim=(-40, 20), ylim=(-40, 20), xlabel=t["actual"])
        ax.set_title(f"{t[name]}: R² = {r2[key]:.2f}")
    axes[0].set_ylabel(t["taylor"])


def hedging(fig, t):
    d = pd.read_csv(ROOT / "results" / "hedging.csv")
    left, right = fig.subplots(1, 2)
    f = d[d["experiment"] == "frequency"]
    left.loglog(f["x"], f["std_dev"], color=BLUE, marker="o", ms=5, label=t["sim"])
    left.loglog(f["x"], f["std_dev"].iloc[-1] * np.sqrt(f["x"].iloc[-1] / f["x"]), color=GREY,
                ls="--", lw=1, label=t["law"])
    left.set_xticks(f["x"], [f"{x:.0f}" for x in f["x"]])
    left.set_yticks([0.25, 0.5, 1, 2, 4, 8], ["0.25", "0.5", "1", "2", "4", "8"])
    left.minorticks_off()
    left.set(xlabel=t["freq_x"], ylabel=t["sd"])
    left.legend(fontsize=9)
    v = d[d["experiment"] == "realized_vol"]
    right.axhline(0, color=INK, lw=0.8)
    right.axvline(20, color=GREY, ls="--", lw=1, label=t["sold"])
    right.errorbar(100 * v["x"], v["mean"], v["std_dev"], color=ORANGE, marker="o", ms=5, capsize=4,
                   lw=1.4, label=t["band"])
    right.set(xlabel=t["rv"], ylabel=t["mean"])
    right.legend(fontsize=9)


def heston(fig, t):
    points = pd.read_csv(ROOT / "data" / "implied_vols.csv")
    curves = pd.read_csv(ROOT / "results" / "heston_curves.csv")
    expiries = sorted(points["expiry"].unique())
    for ax, i in zip(fig.subplots(1, 3), (0, 4, 8)):
        d = points[points["expiry"] == expiries[i]].sort_values("k")
        c = curves[curves["expiry"] == expiries[i]]
        ax.plot(d["k"], 100 * d["iv"], ".", color=BLUE, ms=4, alpha=0.5, label=t["quotes"])
        ax.plot(d["k"], 100 * d["svi_iv"], color=ORANGE, lw=1.4, label=t["svi"])
        ax.plot(c["k"], 100 * c["iv"], color=GREEN, lw=1.8, ls="--", label=t["heston"])
        ax.set_title(f"{365 * d['t'].iloc[0]:.0f} {t['days']}")
        ax.set_xlabel(t["k"])
        if i == 0:
            ax.set_ylabel(t["iv"])
            ax.legend(fontsize=8)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--lang", choices=TEXT, default="en")
    parser.add_argument("--out", type=Path, default=ROOT / "docs" / "figures")
    parser.add_argument("--format", default="png")
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    t = TEXT[args.lang]
    for name, draw, size, whole in (
            ("convergence", convergence, (7, 4.2), False), ("smiles", smiles, (9.5, 5.4), True),
            ("surface", surface, (7, 5.2), True), ("aad_scaling", aad, (7, 4.2), False),
            ("pnl_histogram", histogram, (7, 3.8), False), ("scenario_grid", grid, (7, 3.2), False),
            ("pnl_explain", explain, (8.4, 4.2), True),
            ("hedging", hedging, (9, 3.8), True), ("heston", heston, (10, 3.7), True)):
        fig = plt.figure(figsize=size, layout=None if name == "surface" else "constrained")
        draw(fig if whole else fig.subplots(), t)
        fig.savefig(args.out / f"{name}.{args.format}")
        plt.close(fig)


if __name__ == "__main__":
    main()
