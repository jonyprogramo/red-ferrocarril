#!/usr/bin/env python3
"""
Genera las 2 graficas de la memoria a partir de los CSV de resultados/:
  resultados/tiempos.png    -> algoritmo ingenuo vs eficiente, en las dos redes
  resultados/impacto.png    -> que les pasa a los trenes afectados cuando se corta una estacion

Uso:  python3 scripts/graficas.py      (antes: make experimentos)
"""
import csv

import matplotlib
matplotlib.use("Agg")                    # sin ventana: solo guarda las imagenes
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter

COLOR = {"alta_velocidad": "#257de0", "completa": "#f47230"}   # azul y naranja
NOMBRE = {"alta_velocidad": "Red AVE", "completa": "Red completa"}   # se le añade el numero de estaciones
TEXTO = "#333333"


def leer(fichero):
    with open(fichero, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def nombre_red(red):
    """'Red AVE (40 estaciones)': el numero de estaciones se lee de tiempos.csv (columna nodos)."""
    n = next(f["nodos"] for f in leer("resultados/tiempos.csv") if f["red"] == red)
    return f"{NOMBRE[red]} ({n} estaciones)"


def numero(v, _=None):
    """1500 -> '1500', 0.5 -> '0.5', 0.0052 -> '0.0052' (sin notacion cientifica)."""
    return f"{v:.0f}" if v >= 10 else f"{v:.2g}"


def estilo(ax):
    """Ejes discretos: sin marco arriba/derecha y rejilla suave."""
    ax.spines[["top", "right"]].set_visible(False)
    ax.grid(color="#e5e5e5", linewidth=0.8)
    ax.set_axisbelow(True)


# ---------------------------------------------------------- 1) tiempos
def grafica_tiempos():
    filas = leer("resultados/tiempos.csv")
    algoritmos = [("articulacion", "ingenuo", "P. articulación: ingenuo  O(n(n+a))"),
                  ("articulacion", "BPP_nbpp_bajo", "P. articulación: BPP con nbpp y bajo  O(n+a)"),
                  ("todos_los_pares", "Dijkstra_basico", "Todos los pares: Dijkstra básico ×n  O(n³)"),
                  ("todos_los_pares", "Dijkstra_cola", "Todos los pares: Dijkstra con cola ×n  O(a·n log n)"),
                  ("todos_los_pares", "Floyd", "Todos los pares: Floyd  O(n³)")]

    fig, ax = plt.subplots(figsize=(10, 4.5))
    alto = 0.38
    for i, red in enumerate(["alta_velocidad", "completa"]):
        ms = []
        for problema, alg, _ in algoritmos:
            fila = next(f for f in filas if f["red"] == red and f["problema"] == problema and f["algoritmo"] == alg)
            ms.append(float(fila["ms"]))
        y = [k + (i - 0.5) * (alto + 0.02) for k in range(len(algoritmos))]
        ax.barh(y, ms, height=alto, color=COLOR[red], label=nombre_red(red))
        for yi, v in zip(y, ms):                         # valor al final de cada barra
            ax.text(v * 1.15, yi, numero(v) + " ms", va="center", fontsize=8, color=TEXTO)

    ax.set_yticks(range(len(algoritmos)))
    ax.set_yticklabels([a[2] for a in algoritmos], color=TEXTO)
    ax.invert_yaxis()
    ax.set_xscale("log")                                 # de milesimas de ms a cientos de ms: escala logaritmica
    ax.set_xlim(right=ax.get_xlim()[1] * 8)
    ax.set_xlabel("Tiempo (ms, escala logarítmica)", color=TEXTO)
    ax.set_title("Distintos algoritmos para el mismo problema (Tema 4)", loc="left", color=TEXTO, pad=34)
    estilo(ax)
    ax.grid(axis="y", visible=False)
    ax.xaxis.set_major_formatter(FuncFormatter(numero))
    ax.legend(frameon=False, loc="lower left", bbox_to_anchor=(-0.01, 1.0), ncol=2)
    fig.tight_layout()
    fig.savefig("resultados/tiempos.png", dpi=200)
    print("Guardada resultados/tiempos.png")


# ---------------------------------------------------------- 2) impacto
def grafica_impacto():
    """Sumando todos los cortes posibles: que % de los trenes afectados se desvia, se queda sin ruta o se acorta."""
    filas = leer("resultados/impacto.csv")
    tipos = [("con_desvio", "Con desvío", "#257de0"),
             ("sin_ruta", "Sin ruta posible", "#f47230"),
             ("acortados", "Acortados (empezaban o acababan ahí)", "#b0b0b0")]
    fig, ax = plt.subplots(figsize=(9, 3.2))
    redes = ["alta_velocidad", "completa"]
    for i, red in enumerate(redes):
        datos = [f for f in filas if f["red"] == red]
        total = sum(int(f["servicios_afectados"]) for f in datos)
        izquierda = 0
        for columna, nombre, color in tipos:
            pct = 100 * sum(int(f[columna]) for f in datos) / total
            ax.barh(i, pct, left=izquierda, height=0.55, color=color, edgecolor="white", linewidth=2,
                    label=nombre if i == 0 else None)
            if pct >= 6:                                   # el % escrito dentro de cada trozo
                ax.text(izquierda + pct / 2, i, f"{pct:.0f} %", ha="center", va="center", color="white",
                        fontsize=10, fontweight="bold")
            izquierda += pct
    ax.set_yticks(range(len(redes)))
    ax.set_yticklabels([nombre_red(r) for r in redes], color=TEXTO)
    ax.invert_yaxis()
    ax.set_xlim(0, 100)
    ax.set_xlabel("% de los servicios afectados (sumando el corte de cada estación)", color=TEXTO)
    ax.set_title("¿Qué les pasa a los servicios de tren cuando se corta una estación?", loc="left", color=TEXTO, pad=34)
    ax.spines[["top", "right"]].set_visible(False)
    ax.legend(frameon=False, loc="lower left", bbox_to_anchor=(-0.01, 1.0), ncol=3, fontsize=9)
    fig.tight_layout()
    fig.savefig("resultados/impacto.png", dpi=200)
    print("Guardada resultados/impacto.png")


grafica_tiempos()
grafica_impacto()
