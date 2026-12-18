#!/usr/bin/env python3
"""
Deja la red SOLO con estaciones: quita los nudos de vias (bifurcaciones sin estacion).

Cada nudo se elimina uniendo directamente cada pareja de vecinos suyos con un tramo
que mide la suma de los dos tramos (si ya habia un tramo entre ellos, se queda el mas corto).
Asi las distancias entre estaciones no cambian. La forma de los tramos nuevos (para el mapa)
es la union de las formas de los dos tramos originales.

Ademas calcula el TIEMPO ESTIMADO de cada tramo: los km de alta velocidad a VEL_AV y el resto a
VEL_CONV. El CNIG no trae la velocidad real de cada via, asi que son velocidades medias supuestas.

Lee y reescribe data/<red>.graph, .trenes y .geojson.
Uso:  python3 scripts/solo_estaciones.py
"""
import json
import math

REDES = ["alta_velocidad", "completa"]
VEL_AV = 250     # km/h medios en alta velocidad (Madrid-Barcelona: 621 km en unas 2 h 30 min)
VEL_CONV = 100   # km/h medios en via convencional (Larga y Media Distancia)


def minutos(km, km_av):
    return 60 * (km_av / VEL_AV + (km - km_av) / VEL_CONV)


def leer_graph(ruta):
    lineas = [l.rstrip("\n") for l in open(ruta, encoding="utf-8") if not l.startswith("#")]
    n, m = map(int, lineas[0].split())
    nodos = {}
    for l in lineas[1:1 + n]:
        id_, codigo, lat, lon, nombre = l.split(" ", 4)
        nodos[int(id_)] = (codigo, float(lat), float(lon), nombre)
    tramos = [l.split() for l in lineas[1 + n:1 + n + m]]
    return nodos, [(int(t[0]), int(t[1]), float(t[2])) for t in tramos]   # 'u v km' o 'u v km min' 


def distancia(p, q):
    """Distancia aproximada (en grados) entre dos puntos [lon, lat]: solo para orientar las formas."""
    return math.hypot(p[0] - q[0], p[1] - q[1])


def quitar_nudos(nombre):
    nodos, tramos = leer_graph(f"data/{nombre}.graph")
    geo = json.load(open(f"data/{nombre}.geojson", encoding="utf-8"))

    # Forma de cada tramo, orientada de u a v. km_av = cuantos km son de alta velocidad.
    forma = {}
    for f in geo["features"]:
        u, v = f["properties"]["u"], f["properties"]["v"]
        puntos = f["geometry"]["coordinates"]
        pu = [nodos[u][2], nodos[u][1]]                  # [lon, lat] del nodo u
        if distancia(puntos[-1], pu) < distancia(puntos[0], pu):
            puntos = puntos[::-1]                        # que empiece en u
        prop = f["properties"]
        km_av = prop["km_av"] if "km_av" in prop else (prop["km"] if prop["av"] else 0.0)
        forma[(u, v)] = (puntos, km_av)

    # vecinos[u][v] = (km, forma de u a v, km de alta velocidad)
    vecinos = {u: {} for u in nodos}

    def poner(u, v, km, puntos, km_av):
        if v in vecinos[u] and vecinos[u][v][0] <= km:
            return                                       # ya habia uno mas corto
        vecinos[u][v] = (km, puntos, km_av)
        vecinos[v][u] = (km, puntos[::-1], km_av)

    for u, v, km in tramos:
        puntos, km_av = forma[(u, v)]
        poner(u, v, km, puntos, km_av)

    # Quitar los nudos uno a uno
    for x in sorted(nodos):
        if nodos[x][0] != "-":
            continue
        lista = list(vecinos[x].items())
        for i in range(len(lista)):
            for j in range(i + 1, len(lista)):
                a, (km_a, forma_a, av_a) = lista[i]      # forma_a va de x a 'a'
                b, (km_b, forma_b, av_b) = lista[j]
                poner(a, b, round(km_a + km_b, 3), forma_a[::-1] + forma_b[1:], av_a + av_b)
        for a in vecinos[x]:
            del vecinos[a][x]
        del vecinos[x]

    # Renumerar las estaciones 0, 1, 2...
    estaciones = sorted(vecinos)
    nuevo = {viejo: i for i, viejo in enumerate(estaciones)}
    aristas = sorted((nuevo[u], nuevo[v], d) for u in vecinos for v, d in vecinos[u].items() if u < v)

    with open(f"data/{nombre}.graph", "w", encoding="utf-8") as f:
        f.write(f"# Red ferroviaria '{nombre}' (solo estaciones) - CNIG (vias) + Renfe GTFS (nombres)\n")
        f.write("# Formato: N M | N lineas 'id codigo lat lon nombre' | M lineas 'u v km min'\n")
        f.write(f"# min = tiempo estimado (alta velocidad a {VEL_AV} km/h, convencional a {VEL_CONV} km/h)\n")
        f.write(f"{len(estaciones)} {len(aristas)}\n")
        for viejo in estaciones:
            codigo, lat, lon, nom = nodos[viejo]
            f.write(f"{nuevo[viejo]} {codigo} {lat:.6f} {lon:.6f} {nom}\n")
        for u, v, (km, _, km_av) in aristas:
            f.write(f"{u} {v} {km:.3f} {minutos(km, km_av):.2f}\n")

    features = []
    for u, v, (km, puntos, km_av) in aristas:
        features.append({"type": "Feature",
                         "properties": {"u": u, "v": v, "km": round(km, 3), "km_av": round(km_av, 3),
                                        "av": km_av > km / 2},
                         "geometry": {"type": "LineString", "coordinates": puntos}})
    with open(f"data/{nombre}.geojson", "w", encoding="utf-8") as f:
        json.dump({"type": "FeatureCollection", "features": features}, f)

    # Los trenes solo paran en estaciones: basta con cambiar los numeros
    lineas = open(f"data/{nombre}.trenes", encoding="utf-8").read().splitlines()
    with open(f"data/{nombre}.trenes", "w", encoding="utf-8") as f:
        for l in lineas:
            partes = l.split()
            if l.startswith("#") or len(partes) == 1:
                f.write(l + "\n")
            else:
                f.write(" ".join(partes[:3] + [str(nuevo[int(p)]) for p in partes[3:]]) + "\n")

    nudos = sum(1 for x in nodos if nodos[x][0] == "-")
    print(f"{nombre}: {len(nodos)} nodos -> {len(estaciones)} estaciones ({nudos} nudos quitados), "
          f"{len(tramos)} -> {len(aristas)} tramos")


for red in REDES:
    quitar_nudos(red)
