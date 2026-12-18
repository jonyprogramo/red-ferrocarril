# Red ferroviaria española: accidentes y desvíos

Proyecto de la Actividad 4 de Algoritmos y Estructuras de Datos I (Tema 4: Grafos), Universidad de Murcia.

Modela la red ferroviaria española como un grafo no dirigido con pesos (vías reales del CNIG y servicios de Renfe) y estudia qué ocurre cuando una estación queda cortada por un accidente: puntos de articulación, estaciones aisladas y desvíos de los trenes, tanto por el camino más corto (km) como por el más rápido (tiempo estimado). Los algoritmos están en C++; Python solo prepara los datos y dibuja las gráficas.

Hay dos redes: `data/alta_velocidad.graph` (40 estaciones) y `data/completa.graph` (747 estaciones).

## Requisitos

- Linux, macOS o WSL con `g++` (o `clang`) y `make`.
- Python 3 con `matplotlib` para las gráficas, y con `requirements.txt` para regenerar los datos.

## Instalación

```bash
make
```

## Uso

```bash
./ferrocarril --ayuda
```

```bash
./ferrocarril data/completa.graph info
./ferrocarril data/completa.graph estaciones zaragoza
./ferrocarril data/completa.graph criticas
./ferrocarril data/completa.graph ruta atocha barcelona-sants
./ferrocarril data/completa.graph ruta atocha barcelona-sants --accidente calatayud
./ferrocarril data/completa.graph accidente calatayud
```

- `criticas`: puntos de articulación de la red.
- `ruta`: camino mínimo con Dijkstra; con `--accidente ESTACION`, el desvío si esa estación está cortada.
- `accidente`: componentes conexos tras el corte, nuevos puntos de articulación y desvíos de los trenes afectados.
- `--tiempo` (en `ruta` y `accidente`): busca el camino más rápido en lugar del más corto.
- Las estaciones se escriben con su nombre o un trozo, sin importar mayúsculas ni tildes.

## Ver el resultado en un mapa

Añade `--mapa` a `criticas`, `ruta` o `accidente`, o usa el comando `mapa`:

```bash
./ferrocarril data/completa.graph ruta atocha barcelona-sants --accidente calatayud --mapa
```

Se genera `mapa.html` (Leaflet) y se abre en el navegador. Hace falta conexión a Internet.

## Experimentos

```bash
make experimentos
make graficas
```

Se guardan en `resultados/`:

- `tiempos.csv` y `tiempos.png`: comparación de algoritmos (BPP y BPA; puntos de articulación ingenuo y con `nbpp`/`bajo`; Dijkstra básico, con cola y Floyd), con comprobación de que dan el mismo resultado.
- `impacto.csv` e `impacto.png`: efecto de cortar cada estación en las dos redes.
- `km_vs_tiempo.csv`: ruta más corta frente a ruta más rápida.

Todo es determinista salvo los milisegundos, que dependen del ordenador.

## Regenerar los datos

1. Descargar del [Centro de Descargas del CNIG](https://centrodedescargas.cnig.es) *Redes de Transporte – Red ferroviaria* (`rt_ffcc.gpkg`) y guardarlo como `data/raw/red_ferroviaria.gpkg`.
2. Descargar el [GTFS de Renfe](https://data.renfe.com) (AV, LD y MD) como `data/raw/google_transit.zip`.
3. Ejecutar:

```bash
pip install -r requirements.txt
make datos
```

## Estructura

- `src/`: código C++ (grafo, recorridos, caminos mínimos, trenes, mapa, programa principal y experimentos).
- `scripts/`: preparación de los datos y gráficas en Python.
- `data/`: redes preparadas.
- `resultados/`: CSV y gráficas de los experimentos.

## Autores

- Jonathan Moreno Moreno
