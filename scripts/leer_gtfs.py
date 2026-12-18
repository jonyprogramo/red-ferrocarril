#!/usr/bin/env python3
"""
Lectura del GTFS de Renfe (AV + Larga y Media Distancia).
Lo usa scripts/preparar_red.py para sacar los nombres de las estaciones y los
recorridos reales de los trenes (lista de paradas de cada tren).
"""
import io
import os
import urllib.request
import zipfile

import pandas as pd

URL_GTFS = "https://ssl.renfe.com/gtransit/Fichero_AV_LD/google_transit.zip"
ZIP_DEFECTO = "data/raw/google_transit.zip"

# Decision 2b: se considera "alta velocidad" AVE, AVLO, AVANT, EUROMED y ALVIA.
# En el GTFS actual Renfe publica los antiguos Alvia con el nombre "Intercity".
TIPOS_AV = {"AVE", "AVLO", "AVANT", "EUROMED", "ALVIA", "INTERCITY"}
TIPOS_EXCLUIDOS = {"CHARTER"}   # trenes especiales, no son servicio regular


# ---------------------------------------------------------------- lectura
def descargar(ruta_zip):
    os.makedirs(os.path.dirname(ruta_zip), exist_ok=True)
    print(f"Descargando GTFS de Renfe en {ruta_zip} ...")
    urllib.request.urlretrieve(URL_GTFS, ruta_zip)


def leer_gtfs(ruta_zip):
    tablas = {}
    with zipfile.ZipFile(ruta_zip) as z:
        for nombre in ("stops", "routes", "trips", "stop_times"):
            with z.open(f"{nombre}.txt") as f:
                texto = io.TextIOWrapper(f, encoding="utf-8-sig")
                df = pd.read_csv(texto, dtype=str, skipinitialspace=True)
                df.columns = df.columns.str.strip()
                tablas[nombre] = df.apply(lambda c: c.str.strip())
    return tablas


def a_minutos(hora):
    """'25:10:00' -> 1510 minutos (GTFS permite horas > 24)."""
    h, m, s = (int(x) for x in hora.split(":"))
    return h * 60 + m + s / 60


def estaciones_extranjeras(stops):
    """Portugal: zona horaria Europe/Lisbon. Francia: codigo UIC empieza por 87 (y Cerbere)."""
    zona = stops.get("stop_timezone", pd.Series("Europe/Madrid", index=stops.index))
    fuera = (zona.fillna("Europe/Madrid") != "Europe/Madrid") \
        | stops["stop_id"].str.startswith("87") \
        | stops["stop_name"].str.contains("Cerbère", regex=False)
    return set(stops.loc[fuera, "stop_id"])


def alias_turisticas(stops, max_metros=1000):
    """Las paradas 'X Turístico' son duplicados de la estacion real (mismo sitio).
    Devuelve {stop_id_turistico: stop_id_real_mas_cercano}."""
    lat = stops["stop_lat"].astype(float)
    lon = stops["stop_lon"].astype(float)
    es_tur = stops["stop_name"].str.contains("Turístico", regex=False)
    alias = {}
    for i in stops.index[es_tur]:
        d = (((lat - lat[i]) ** 2 + ((lon - lon[i]) * 0.75) ** 2) ** 0.5) * 111_000
        d[es_tur] = float("inf")
        j = d.idxmin()
        if d[j] <= max_metros:
            alias[stops.at[i, "stop_id"]] = stops.at[j, "stop_id"]
    return alias


def tipo_de_ruta(fila):
    nombre = str(fila.get("route_short_name", "")).upper()
    if nombre in TIPOS_EXCLUIDOS:
        return None
    for t in TIPOS_AV:
        if t in nombre:
            return "AV"
    return "CONV"


# ---------------------------------------------------------------- recorridos
def recorridos_por_tren(g):
    """Devuelve {trip_id: (tipo, [(stop_id, llegada, salida), ...])}."""
    rutas = g["routes"].copy()
    rutas["tipo"] = rutas.apply(tipo_de_ruta, axis=1)
    rutas = rutas[rutas["tipo"].notna()]
    trips = g["trips"].merge(rutas[["route_id", "tipo"]], on="route_id")
    tipo_de = dict(zip(trips["trip_id"], trips["tipo"]))
    fuera = estaciones_extranjeras(g["stops"])
    alias = alias_turisticas(g["stops"])

    st = g["stop_times"].copy()
    st["seq"] = st["stop_sequence"].astype(int)
    st = st.sort_values(["trip_id", "seq"])
    res = {}
    for trip_id, grupo in st.groupby("trip_id", sort=False):
        if trip_id not in tipo_de:
            continue
        paradas = []
        for r in grupo.itertuples():
            sid = alias.get(r.stop_id, r.stop_id)
            if sid in fuera:
                continue
            if paradas and paradas[-1][0] == sid:      # parada repetida tras fusionar
                continue
            paradas.append((sid, a_minutos(r.arrival_time), a_minutos(r.departure_time)))
        if len(paradas) >= 2:
            res[trip_id] = (tipo_de[trip_id], paradas)
    return res
