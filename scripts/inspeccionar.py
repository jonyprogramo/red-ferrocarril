#!/usr/bin/env python3
"""
Inspeccion rapida (NO modifica nada) del .gpkg del CNIG.

Uso:
  python3 scripts/inspeccionar.py data/raw/red_ferroviaria.gpkg > inspeccion.txt
"""
import sys

import geopandas as gpd
import pandas as pd
import pyogrio

pd.set_option("display.width", 200)
pd.set_option("display.max_columns", 40)

gpkg = sys.argv[1]
capas = {}
print(f"===== GPKG: {gpkg}")
for nombre, tipo in pyogrio.list_layers(gpkg):
    capa = gpd.read_file(gpkg, layer=nombre)
    capas[nombre] = capa
    print(f"\n--- Capa '{nombre}' ({tipo}): {len(capa)} filas | CRS: {capa.crs}")
    print("Columnas:", list(capa.columns))
    # Columnas de texto con pocos valores distintos = categorias para filtrar
    for col in capa.columns:
        if col == "geometry" or pd.api.types.is_numeric_dtype(capa[col]):
            continue
        if capa[col].nunique() <= 40:
            print(f"  Valores de '{col}':", capa[col].value_counts(dropna=False).to_dict())

# Comprobacion de la conexion entre nodos y tramos
if "rt_nodoffcc_p" in capas and "rt_tramofc_linea" in capas:
    nodos, tramos = capas["rt_nodoffcc_p"], capas["rt_tramofc_linea"]
    print("\n===== CONEXION NODOS-TRAMOS")
    print("Tipo de geometria de los nodos:", nodos.geom_type.value_counts().to_dict())
    print("Nodos distintos:", nodos["id_nodofc"].nunique())
    por_tramo = nodos.groupby("id_tramo")["id_nodofc"].nunique()
    print("Nodos por tramo (cuantos tramos tienen 1, 2, 3...):", por_tramo.value_counts().to_dict())
    print("Tramos sin ningun nodo:", (~tramos["id_tramo"].isin(nodos["id_tramo"])).sum())
    print("Puntos por tramo (media):", round(tramos.geometry.apply(lambda g: len(g.coords)).mean(), 1))
    est = capas.get("rt_estacionffcc_p")
    if est is not None:
        print("Estaciones enlazadas a algun nodo:",
              est["id_estfc"].isin(nodos["id_estfc"]).sum(), "de", len(est))
