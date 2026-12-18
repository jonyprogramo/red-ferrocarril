#!/usr/bin/env python3
"""
Construye la red ferroviaria FISICA (peso = km reales) a partir de:
  - data/raw/red_ferroviaria.gpkg   (CNIG, Redes de Transporte - ferrocarril)
  - data/raw/google_transit.zip     (Renfe GTFS: nombres de estaciones y trenes reales)

Genera, para la red 'completa' y la de 'alta_velocidad':
  data/<red>.graph    estaciones/nudos y tramos (km)          -> lo lee el C++
  data/<red>.trenes   recorridos de trenes reales (paradas)   -> para los desvios
  data/<red>.geojson  forma real de cada tramo                 -> para dibujar las rutas
  data/<red>_vias.geojson  la via fisica tal cual              -> para dibujar el fondo del mapa
  data/informe_red.txt resumen de la limpieza                 -> para la memoria

Uso:  python3 scripts/preparar_red.py
"""
import json
import os
import sys
from collections import defaultdict

import geopandas as gpd
import numpy as np
import shapely
from pyproj import Geod
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from shapely.geometry import LineString, Point
from shapely.ops import substring

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import leer_gtfs as gtfs  # lectura del GTFS de Renfe

GPKG = "data/raw/red_ferroviaria.gpkg"
ZIP_GTFS = "data/raw/google_transit.zip"
SALIDA = "data"

# Decision 1a: que vias entran
ANCHOS_VALIDOS = {"Ibérico", "UIC", "Mixto", "Desconocido"}   # + Desconocido (decision 2a)
TOL_UNION_M = 5          # dos extremos a menos de 5 m = la misma pieza de LEGO
TOL_CRUCE_M = 10         # un extremo a menos de 10 m del MEDIO de otra via = cruce en T
RADIO_OBRAS_M = 8000     # vias en obras aceptadas alrededor de una estacion cuyas vias estan en obras
MAX_ESTACION_M = 500     # decision 2a: estacion Renfe enganchada a <= 500 m de la via
RADIO_VIAS_M = 200     # decision 1a: la estacion se une a TODAS las vias a <= 200 m
CERCA_EXTREMO_M = 30     # si la estacion cae a <30 m de un extremo, usamos ese extremo
SIMPLIFICAR_MAPA_M = 10  # para el mapa: quitar puntos que se desvian < 10 m

GEOD = Geod(ellps="GRS80")
METROS = "EPSG:25830"    # UTM 30N: coordenadas en metros (para medir y cortar)
GRADOS = "EPSG:4258"     # ETRS89 lat/lon (lo que usan CNIG y Renfe)
informe = []


def log(texto):
    print(texto)
    informe.append(texto)


# ------------------------------------------------------------- 1. leer vias
def cargar_tramos(ruta):
    t = gpd.read_file(ruta, layer="rt_tramofc_linea")
    log(f"Tramos en el fichero: {len(t)}")
    troncal = (t["tipo_lined"] == "Tren") & (t["tipo_tramd"] == "Troncal") & t["ancho_viad"].isin(ANCHOS_VALIDOS)
    filtro = troncal & t["estadofisd"].isin(["En servicio", "En construcción"])
    t = t[filtro].copy()
    t["obras"] = t["estadofisd"] == "En construcción"   # luego solo se quedan las de alrededor de estaciones en obras
    log(f"  tras filtro (tren, troncal, ancho ibérico/UIC/mixto, en servicio o en obras): {len(t)}")

    t["geometry"] = shapely.force_2d(t.geometry.values)
    t = t.explode(index_parts=False).reset_index(drop=True)
    if t.total_bounds[0] > 30:   # por si las coordenadas vienen como (lat, lon)
        t["geometry"] = shapely.transform(t.geometry.values, lambda c: c[:, ::-1])

    p = t.geometry.representative_point()
    islas = (p.y < 30) | ((p.x > 1.1) & (p.y < 40.2))        # Canarias y Baleares
    t = t[~islas].copy()
    log(f"  solo peninsula: {len(t)}")

    t["km"] = [GEOD.geometry_length(g) / 1000 for g in t.geometry]
    t["av"] = (t["uso_ppald"] == "Uso predominante Alta Velocidad") | (t["ancho_viad"] == "UIC")  # decision 3a
    return t[["km", "av", "obras", "geometry"]].to_crs(METROS).reset_index(drop=True)


def vias_en_obras(tramos, estaciones):
    """Las vias 'En construccion' se descartan, SALVO alrededor de una estacion que tiene trenes
    pero cuyas unicas vias cercanas estan en obras (por ejemplo, una estacion en pleno soterramiento):
    alli se aceptan las vias en obras a menos de RADIO_OBRAS_M para no dejarla aislada."""
    servicio = tramos[~tramos["obras"]]
    obras = tramos[tramos["obras"]]
    en_obras = [(fila.stop_name, fila.geometry) for fila in estaciones.itertuples()
                if servicio.distance(fila.geometry).min() > MAX_ESTACION_M
                and obras.distance(fila.geometry).min() <= MAX_ESTACION_M]
    cerca = obras.geometry.apply(lambda g: any(g.distance(p) <= RADIO_OBRAS_M for _, p in en_obras))
    log(f"  estaciones con trenes cuyas vias estan en obras: {[n for n, _ in en_obras]}; "
        f"vias en obras aceptadas: {int(cerca.sum())}")
    return tramos[~tramos["obras"] | cerca].drop(columns="obras").reset_index(drop=True)


# ------------------------------------------- 1b. unir los cruces en forma de T
def unir_cruces(tramos):
    """En muchas bifurcaciones una via acaba en MITAD de otra (forma de T), no en su extremo.
    Si el extremo de una via queda a <= TOL_CRUCE_M del medio de otra, se corta esa otra
    en ese punto y se pega alli el extremo, para que las dos queden unidas."""
    lineas = list(tramos.geometry.values)
    arbol = shapely.STRtree(lineas)
    extremos = [Point(g.coords[k]) for g in lineas for k in (0, -1)]
    # Solo extremos SUELTOS: los que no tienen ningun otro extremo a <= TOL_UNION_M (la via acaba ahi de verdad)
    xy = np.array([(p.x, p.y) for p in extremos])
    vecinos = cKDTree(xy).query_ball_point(xy, TOL_UNION_M)
    sueltos = [e for e in range(len(extremos)) if len(vecinos[e]) == 1]
    av = tramos["av"].values
    i_ext, i_lin = arbol.query(extremos, predicate="dwithin", distance=TOL_CRUCE_M)
    cortes = defaultdict(list)
    for e, l in zip(i_ext, i_lin):
        if e // 2 == l:
            continue                                     # su propia via
        if len(vecinos[e]) > 1 and not (av[e // 2] and av[l]):
            continue                                     # la via sigue: solo se une si las dos son de alta velocidad
        linea = lineas[l]
        pos = linea.project(extremos[e])
        if TOL_CRUCE_M < pos < linea.length - TOL_CRUCE_M:  # cae en el medio, no en un extremo
            cortes[l].append(pos)
            punto = linea.interpolate(pos)               # pegar el extremo en el punto de corte
            c = list(lineas[e // 2].coords)
            c[0 if e % 2 == 0 else -1] = (punto.x, punto.y)
            lineas[e // 2] = LineString(c)
    filas = []
    for i, fila in enumerate(tramos.itertuples()):
        linea = lineas[i]
        pos = [0.0] + sorted(set(cortes.get(i, []))) + [linea.length]
        for a, b in zip(pos, pos[1:]):
            if b - a > 1e-6:
                trozo = substring(linea, a, b) if len(pos) > 2 else linea
                filas.append({"km": fila.km * (b - a) / linea.length, "av": fila.av, "geometry": trozo})
    log(f"  extremos sueltos: {len(sueltos)}; cruces en T unidos: {sum(len(v) for v in cortes.values())}")
    return gpd.GeoDataFrame(filas, crs=tramos.crs)


# ----------------------------------------------- 2. cortar vias en estaciones
def cortar_en_estaciones(tramos, estaciones):
    """Engancha cada estacion al punto de via mas cercano (<= MAX_ESTACION_M).
    Si cae a mitad de un tramo, lo corta en dos. Devuelve (piezas, {stop_id: (x, y)})."""
    lineas = tramos.geometry.values
    arbol = shapely.STRtree(lineas)
    puntos = estaciones.geometry.values
    (i_est, i_tr), dist = arbol.query_nearest(puntos, max_distance=MAX_ESTACION_M,
                                             return_distance=True)
    pares = {(e, tr) for e, tr in zip(i_est, i_tr)}            # la via mas cercana
    cerca = dict(zip(i_est, dist))
    e2, t2 = arbol.query(puntos, predicate="dwithin", distance=RADIO_VIAS_M)
    pares |= {(e, tr) for e, tr in zip(e2, t2) if e in cerca}  # + todas las vias a <=200 m
    cortes = defaultdict(list)
    enganche = defaultdict(list)
    distancias = list(cerca.values())
    for e, tr in sorted(pares):
        sid = estaciones.iloc[e]["stop_id"]
        linea = lineas[tr]
        pos = linea.project(estaciones.geometry.values[e])
        if pos < CERCA_EXTREMO_M:
            pos = 0.0
        elif pos > linea.length - CERCA_EXTREMO_M:
            pos = linea.length
        else:
            cortes[tr].append(pos)
        punto = linea.interpolate(pos)
        enganche[sid].append((punto.x, punto.y))

    piezas = []
    for i, fila in enumerate(tramos.itertuples()):
        linea = fila.geometry
        posiciones = [0.0] + sorted(set(cortes.get(i, []))) + [linea.length]
        for a, b in zip(posiciones, posiciones[1:]):
            if b - a < 1e-6:
                continue
            trozo = substring(linea, a, b) if len(posiciones) > 2 else linea
            piezas.append((fila.km * (b - a) / linea.length, fila.av, trozo))
    if distancias:
        log(f"  estaciones enganchadas: {len(enganche)} de {len(estaciones)} "
            f"(distancia mediana {np.median(distancias):.0f} m, maxima {max(distancias):.0f} m)")
    return piezas, enganche


# --------------------------------------------------- 3. unir piezas (LEGO)
def unir_piezas(piezas, enganche):
    """Los extremos a menos de TOL_UNION_M se consideran el mismo nodo."""
    extremos = np.array([c for _, _, g in piezas for c in (g.coords[0], g.coords[-1])])
    pares = cKDTree(extremos).query_pairs(TOL_UNION_M, output_type="ndarray")
    n = len(extremos)
    m = coo_matrix((np.ones(len(pares)), (pares[:, 0], pares[:, 1])), shape=(n, n))
    _, grupo = connected_components(m, directed=False)

    # Decision 1a: todos los puntos de una misma estacion son UN solo nodo
    arbol = cKDTree(extremos)
    filas, cols = [], []
    for puntos in enganche.values():
        ids = []
        for xy in puntos:
            d, idx = arbol.query(xy)
            if d <= TOL_UNION_M:
                ids.append(grupo[idx])
        for a in ids[1:]:
            filas.append(ids[0])
            cols.append(a)
    ng = grupo.max() + 1
    _, fusion = connected_components(coo_matrix((np.ones(len(filas)), (filas, cols)), shape=(ng, ng)),
                                     directed=False)
    grupo = fusion[grupo]

    aristas = []
    for k, (km, av, g) in enumerate(piezas):
        u, v = grupo[2 * k], grupo[2 * k + 1]
        if u != v:
            aristas.append([u, v, km, av, list(g.coords)])

    estacion_de_nodo = {}
    nodo_de_stop = {}
    for sid, puntos in enganche.items():
        d, idx = arbol.query(puntos[0])
        if d <= TOL_UNION_M:
            nodo = grupo[idx]
            nodo_de_stop[sid] = nodo
            estacion_de_nodo.setdefault(nodo, sid)   # si dos caen juntas, gana la 1a
    coords_nodo = defaultdict(list)
    for idx, g in enumerate(grupo):
        coords_nodo[g].append(extremos[idx])
    coords_nodo = {g: np.mean(c, axis=0) for g, c in coords_nodo.items()}
    return aristas, coords_nodo, estacion_de_nodo, nodo_de_stop


# ------------------------------------------------------ 4. simplificar
def simplificar(aristas, estaciones):
    """(a) poda ramales muertos sin estacion, (b) funde nodos de paso (grado 2 sin
    estacion) sumando km, (c) quita tramos repetidos entre los mismos dos nodos."""
    E = {i: a for i, a in enumerate(aristas)}
    ady = defaultdict(set)
    for i, (u, v, *_) in E.items():
        ady[u].add(i)
        ady[v].add(i)
    siguiente = len(E)

    def quitar(i):
        u, v = E[i][0], E[i][1]
        ady[u].discard(i)
        ady[v].discard(i)
        del E[i]

    cambiado = True
    while cambiado:
        cambiado = False
        for x in list(ady):
            if x in estaciones or x not in ady:
                continue
            if len(ady[x]) == 1:                                  # (a) ramal muerto
                quitar(next(iter(ady[x])))
                del ady[x]
                cambiado = True
            elif len(ady[x]) == 2:                                # (b) nodo de paso
                i, j = ady[x]
                (u1, v1, km1, av1, g1), (u2, v2, km2, av2, g2) = E[i], E[j]
                if av1 != av2:
                    continue
                a, ga = (u1, g1) if v1 == x else (v1, g1[::-1])    # dibujo a -> x
                b, gb = (v2, g2) if u2 == x else (u2, g2[::-1])    # dibujo x -> b
                quitar(i)
                quitar(j)
                del ady[x]
                if a != b:
                    E[siguiente] = [a, b, km1 + km2, av1, ga + gb[1:]]
                    ady[a].add(siguiente)
                    ady[b].add(siguiente)
                    siguiente += 1
                cambiado = True
            elif len(ady[x]) == 0:
                del ady[x]

    mejor = {}                                                    # (c) repetidos
    for i, (u, v, km, *_) in E.items():
        k = (min(u, v), max(u, v))
        if k not in mejor or km < E[mejor[k]][2]:
            mejor[k] = i
    return [E[i] for i in mejor.values()]


def componentes(aristas):
    ady = defaultdict(list)
    for u, v, *_ in aristas:
        ady[u].append(v)
        ady[v].append(u)
    visto, comps = set(), []
    for s in ady:
        if s in visto:
            continue
        pila, comp = [s], []
        visto.add(s)
        while pila:
            x = pila.pop()
            comp.append(x)
            for y in ady[x]:
                if y not in visto:
                    visto.add(y)
                    pila.append(y)
        comps.append(set(comp))
    return sorted(comps, key=len, reverse=True)


# ------------------------------------------------------ 5. construir una red
def construir_red(nombre, tramos, estaciones, recorridos):
    log(f"\n===== Red '{nombre}': {len(tramos)} tramos de partida")
    piezas, enganche = cortar_en_estaciones(tramos, estaciones)
    aristas, coords, est_nodo, nodo_stop = unir_piezas(piezas, enganche)
    log(f"  nodos tras unir piezas: {len(coords)}, tramos: {len(aristas)}")
    aristas = simplificar(aristas, set(est_nodo))

    comps = componentes(aristas)
    if nombre == "completa":
        validos = comps[0]                        # la red conectada principal
    else:                                         # AV: trozos con >= 2 estaciones
        validos = set().union(*[c for c in comps if len(c & set(est_nodo)) >= 2])
    log(f"  componentes conexos: {len(comps)} (tamaños {[len(c) for c in comps[:6]]}); "
        f"se conservan {len(validos)} nodos")
    aristas = [a for a in aristas if a[0] in validos]

    usados = sorted({n for a in aristas for n in a[:2]})
    idx = {n: i for i, n in enumerate(usados)}
    pts = gpd.GeoSeries([Point(coords[n]) for n in usados], crs=METROS).to_crs(GRADOS)
    nombres = dict(zip(estaciones["stop_id"], estaciones["stop_name"]))
    # Atocha Cercanias (18000) y Puerta de Atocha quedan fusionadas en el mismo nodo: usamos el nombre de AV
    nombres["18000"] = "Madrid-Puerta de Atocha"
    n_est = sum(1 for n in usados if n in est_nodo)
    km_total = sum(a[2] for a in aristas)
    log(f"  RESULTADO: {len(usados)} nodos ({n_est} estaciones Renfe, "
        f"{len(usados) - n_est} nudos), {len(aristas)} tramos, {km_total:.0f} km de via")

    with open(f"{SALIDA}/{nombre}.graph", "w", encoding="utf-8") as f:
        f.write(f"# Red ferroviaria fisica '{nombre}' - CNIG (vias) + Renfe GTFS (nombres)\n")
        f.write("# Formato: N M | N lineas 'id codigo lat lon nombre' | M lineas 'u v km'\n")
        f.write("# codigo = stop_id de Renfe, o '-' si es un nudo (bifurcacion) sin estacion\n")
        f.write(f"{len(usados)} {len(aristas)}\n")
        for n, p in zip(usados, pts):
            sid = est_nodo.get(n)
            f.write(f"{idx[n]} {sid or '-'} {p.y:.6f} {p.x:.6f} "
                    f"{nombres[sid] if sid else 'Nudo ferroviario'}\n")
        for u, v, km, *_ in sorted(aristas, key=lambda a: (idx[a[0]], idx[a[1]])):
            f.write(f"{idx[u]} {idx[v]} {km:.3f}\n")

    # Trenes reales: secuencia de paradas traducida a ids de nodo
    patrones = defaultdict(int)
    for tipo, paradas in recorridos.values():
        if nombre == "alta_velocidad" and tipo != "AV":
            continue
        sec = []
        for sid, _, _ in paradas:
            n = nodo_stop.get(sid)
            if n in idx and (not sec or sec[-1] != idx[n]):
                sec.append(idx[n])
        if len(sec) >= 2:
            patrones[(tipo, tuple(sec))] += 1
    with open(f"{SALIDA}/{nombre}.trenes", "w", encoding="utf-8") as f:
        f.write("# Formato: T | T lineas 'tipo frecuencia k p1 p2 ... pk' (paradas = ids del .graph)\n")
        f.write(f"{len(patrones)}\n")
        for (tipo, sec), frec in sorted(patrones.items(), key=lambda x: -x[1]):
            f.write(f"{tipo} {frec} {len(sec)} {' '.join(map(str, sec))}\n")
    log(f"  trenes (patrones de paradas distintos): {len(patrones)}")

    # Mapa: forma real de cada tramo
    lineas = gpd.GeoSeries([LineString(a[4]) for a in aristas], crs=METROS)
    lineas = lineas.simplify(SIMPLIFICAR_MAPA_M).to_crs(GRADOS)
    feats = [{"type": "Feature",
              "properties": {"u": idx[a[0]], "v": idx[a[1]], "km": round(a[2], 3), "av": bool(a[3])},
              "geometry": {"type": "LineString",
                           "coordinates": [[round(x, 5), round(y, 5)] for x, y in g.coords]}}
             for a, g in zip(aristas, lineas)]
    with open(f"{SALIDA}/{nombre}.geojson", "w", encoding="utf-8") as f:
        json.dump({"type": "FeatureCollection", "features": feats}, f)
    # Copia de la via fisica tal cual (cada trozo una vez, con su tipo): solo para dibujar el fondo del mapa.
    # solo_estaciones.py cambiara <red>.geojson, pero este fichero no lo toca.
    with open(f"{SALIDA}/{nombre}_vias.geojson", "w", encoding="utf-8") as f:
        json.dump({"type": "FeatureCollection",
                   "features": [{"type": "Feature", "properties": {"av": x["properties"]["av"]},
                                 "geometry": x["geometry"]} for x in feats]}, f)

    sin_enganche = [nombres[s] for s in estaciones["stop_id"] if s not in nodo_stop]
    log(f"  estaciones Renfe sin via cercana ({len(sin_enganche)}): {sin_enganche[:15]}")


def main():
    os.makedirs(SALIDA, exist_ok=True)
    tramos = cargar_tramos(GPKG)

    g = gtfs.leer_gtfs(ZIP_GTFS)
    recorridos = gtfs.recorridos_por_tren(g)        # ya sin extranjeras ni duplicadas
    stops = g["stops"]
    usadas_todas = {s for _, p in recorridos.values() for s, _, _ in p}
    usadas_av = {s for t, p in recorridos.values() if t == "AV" for s, _, _ in p}

    def estaciones(ids):
        e = stops[stops["stop_id"].isin(ids)]
        return gpd.GeoDataFrame(e[["stop_id", "stop_name"]].reset_index(drop=True),
                                geometry=gpd.points_from_xy(e["stop_lon"].astype(float),
                                                            e["stop_lat"].astype(float)),
                                crs=GRADOS).to_crs(METROS)

    tramos = unir_cruces(vias_en_obras(tramos, estaciones(usadas_todas)))
    construir_red("completa", tramos, estaciones(usadas_todas), recorridos)
    construir_red("alta_velocidad", tramos[tramos["av"]].reset_index(drop=True),
                  estaciones(usadas_av), recorridos)

    with open(f"{SALIDA}/informe_red.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(informe) + "\n")


if __name__ == "__main__":
    main()
