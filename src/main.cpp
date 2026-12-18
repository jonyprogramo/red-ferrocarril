// Programa principal: se usa con comandos, igual que el ejemplo de clase (aed-grafos-ejemplo).
//   ./ferrocarril --ayuda
//   ./ferrocarril data/completa.graph mapa
//   ./ferrocarril data/completa.graph estaciones [texto]
//   ./ferrocarril data/completa.graph info
//   ./ferrocarril data/completa.graph criticas [--mapa]
//   ./ferrocarril data/completa.graph ruta atocha barcelona-sants [--accidente calatayud] [--mapa]
//   ./ferrocarril data/completa.graph accidente calatayud [--mapa]
// Con --tiempo, las rutas y los desvios buscan el camino mas RAPIDO (minutos estimados) en vez del mas CORTO (km).
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>

#include "caminos.h"
#include "mapa.h"
#include "recorridos.h"
#include "trenes.h"

Grafo red;
vector<Tren> trenes;
string ficheroGeojson;   // forma real de las vias, para dibujar el mapa
string unidad = "km";    // unidad del peso de las aristas: "km" o "min" (con --tiempo)

const string USO =
    "Uso:\n"
    "  ./ferrocarril FICHERO mapa\n"
    "  ./ferrocarril FICHERO estaciones [TEXTO]\n"
    "  ./ferrocarril FICHERO info\n"
    "  ./ferrocarril FICHERO criticas [--mapa]\n"
    "  ./ferrocarril FICHERO ruta ORIGEN DESTINO [--accidente ESTACION] [--mapa]\n"
    "  ./ferrocarril FICHERO accidente ESTACION [--mapa]\n"
    "  (en ruta y accidente, --tiempo busca el camino mas rapido en vez del mas corto)\n"
    "Consulta ./ferrocarril --ayuda para ver ejemplos.\n";

const string AYUDA =
    "Red ferroviaria espanola: puntos de articulacion, rutas y desvios por accidentes.\n\n"
    "FICHERO es data/alta_velocidad.graph o data/completa.graph.\n\n"
    "  mapa                    mapa de la red con todas las estaciones y los puntos de articulacion\n"
    "  estaciones [TEXTO]      lista las estaciones (todas, o las que contienen TEXTO)\n"
    "  info                    resumen de la red\n"
    "  criticas                puntos de articulacion: estaciones que, si se cortan, aumentan\n"
    "                          los componentes conexos de la red (BPP con nbpp y bajo)\n"
    "  ruta ORIGEN DESTINO     ruta mas corta en km (Dijkstra), con su tiempo estimado\n"
    "     --accidente ESTACION   ...y el desvio si esa estacion esta cortada\n"
    "  accidente ESTACION      corta la estacion: estaciones aisladas, nuevos puntos de articulacion y\n"
    "                          desvios de todos los trenes que pasaban por ahi\n"
    "  --mapa                  ademas, genera mapa.html y lo abre en el navegador\n"
    "  --tiempo                en ruta y accidente: camino mas RAPIDO (minutos estimados: alta\n"
    "                          velocidad a 250 km/h, convencional a 100 km/h) en vez del mas CORTO\n\n"
    "Las estaciones se escriben con su nombre o un trozo, sin importar mayusculas ni tildes\n"
    "(atocha, cordoba, calatayud...). Si el nombre tiene espacios, va entre comillas.\n\n"
    "Ejemplos:\n"
    "  ./ferrocarril data/completa.graph mapa\n"
    "  ./ferrocarril data/completa.graph ruta atocha barcelona-sants --mapa\n"
    "  ./ferrocarril data/completa.graph ruta atocha barcelona-sants --accidente calatayud --mapa\n"
    "  ./ferrocarril data/completa.graph ruta atocha barcelona-sants --accidente calatayud --tiempo\n"
    "  ./ferrocarril data/completa.graph accidente calatayud --mapa\n";

// ---------------------------------------------------------- ayudas

// Pasa un texto a minusculas y sin tildes, para buscar sin preocuparse de como se escribe ("cordoba" = "Córdoba")
string normalizar(string s) {
    const vector<string> conTilde = {"á", "é", "í", "ó", "ú", "à", "è", "ò", "ï", "ü", "ñ", "ç",
                                     "Á", "É", "Í", "Ó", "Ú", "À", "È", "Ò", "Ñ", "Ç"};
    const vector<string> sinTilde = {"a", "e", "i", "o", "u", "a", "e", "o", "i", "u", "n", "c",
                                     "a", "e", "i", "o", "u", "a", "e", "o", "n", "c"};
    for (int i = 0; i < (int)conTilde.size(); i++) {
        size_t pos;
        while ((pos = s.find(conTilde[i])) != string::npos) s.replace(pos, conTilde[i].size(), sinTilde[i]);
    }
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    return s;
}

// Estaciones cuyo nombre contiene 'texto' (sin mirar mayusculas ni tildes)
vector<int> estacionesCon(string texto) {
    string buscado = normalizar(texto);
    vector<int> lista;
    for (int v = 0; v < red.numNodos(); v++)
        if (normalizar(red.estacion(v).nombre).find(buscado) != string::npos) lista.push_back(v);
    return lista;
}

// Busca UNA estacion por su nombre o por un trozo. Si hay varias posibles, las muestra y devuelve -1.
int buscarEstacion(string texto) {
    vector<int> encontradas = estacionesCon(texto);
    for (int v : encontradas)
        if (normalizar(red.estacion(v).nombre) == normalizar(texto)) return v;   // nombre exacto: esa
    if (encontradas.size() == 1) return encontradas[0];
    if (encontradas.empty()) {
        cout << "No hay ninguna estacion con \"" << texto << "\".\n";
    } else {
        cout << "Hay varias estaciones con \"" << texto << "\", escribe el nombre mas completo"
             << " (consulta: ./ferrocarril FICHERO estaciones " << texto << "):\n";
        for (int i = 0; i < (int)encontradas.size() && i < 15; i++)
            cout << "  " << red.estacion(encontradas[i]).nombre << "\n";
    }
    return -1;
}

// Para ordenar estaciones por orden alfabetico
bool antesEnAlfabeto(int a, int b) {
    return normalizar(red.estacion(a).nombre) < normalizar(red.estacion(b).nombre);
}

string nombreTren(const Tren& t) {
    return t.tipo + " " + red.estacion(t.paradas[0]).nombre + " -> " + red.estacion(t.paradas.back()).nombre;
}

// Ruta de menor peso (km, o minutos con --tiempo) de o a d con Dijkstra (vacia si no hay camino) y su coste
vector<int> rutaMinima(const Grafo& g, int o, int d, double& coste) {
    vector<double> D;
    vector<int> P;
    dijkstraCola(g, o, D, P);
    coste = D[d];
    if (coste == INF) return {};
    return camino(P, o, d);
}

// 150 -> "2 h 30 min"   (-20 -> "-20 min")
string textoTiempo(double minutos) {
    string signo = minutos < 0 ? "-" : "";
    int m = (int)(abs(minutos) + 0.5);
    if (m < 60) return signo + to_string(m) + " min";
    return signo + to_string(m / 60) + " h " + to_string(m % 60) + " min";
}

// Escribe una ruta con sus km y su tiempo estimado
void escribirRuta(const vector<int>& r) {
    if (r.empty()) {
        cout << "  NO HAY CAMINO\n";
        return;
    }
    double km, min;
    medirCamino(red, r, km, min);
    cout << "  " << km << " km, " << textoTiempo(min) << " (estimado): ";
    for (int i = 0; i < (int)r.size(); i++) cout << (i > 0 ? " > " : "") << red.estacion(r[i]).nombre;
    cout << "\n";
}

// ---------------------------------------------------------- comandos

// Paso 1 y 2: la red y sus puntos debiles (los puntos de articulacion ya calculados)
void mapaRed(const vector<int>& puntosArticulacion) {
    DatosMapa datos;
    datos.titulo = "Red ferroviaria: " + to_string(red.numNodos()) + " estaciones";
    datos.criticas = puntosArticulacion;
    escribirMapa(red, ficheroGeojson, datos);
}

void mapa() {
    vector<pair<int, int>> puentes;
    mapaRed(articulacionBPP(red, puentes));
}

void estaciones(string texto) {
    vector<int> lista = estacionesCon(texto);
    sort(lista.begin(), lista.end(), antesEnAlfabeto);
    if (texto.empty()) cout << "Estaciones: " << lista.size() << "\n";
    else cout << "Estaciones con \"" << texto << "\": " << lista.size() << "\n";
    for (int v : lista) {
        int pasan = 0;
        for (const Tren& t : trenes)
            if (pasaPor(t, v)) pasan++;
        cout << "  " << red.estacion(v).nombre << "  (pasan " << pasan << " servicios)\n";
    }
}

void info() {
    vector<int> comp;
    vector<pair<int, int>> puentes;
    cout << "Estaciones: " << red.numNodos() << "\n"
         << "Tramos entre estaciones: " << red.numTramos() << "\n"
         << "Componentes conexos (BPP): " << componentesBPP(red, comp) << "\n"
         << "Puntos de articulacion: " << articulacionBPP(red, puentes).size() << "\n"
         << "Servicios de Renfe (patrones de paradas): " << trenes.size() << "\n";
}

void criticas(bool conMapa) {
    vector<pair<int, int>> puentes;
    vector<int> lista = articulacionBPP(red, puentes);
    sort(lista.begin(), lista.end(), antesEnAlfabeto);
    cout << "Puntos de articulacion (si se cortan, aumentan los componentes conexos de la red):\n";
    for (int v : lista) cout << "  - " << red.estacion(v).nombre << "\n";
    cout << "Total: " << lista.size() << " puntos de articulacion y " << puentes.size()
         << " puentes (tramos sin alternativa)\n";
    if (conMapa) mapaRed(lista);
}

// Paso 3 y 4: ruta normal y, si hay accidente en x, el desvio
void ruta(int o, int d, int x, bool conMapa) {
    DatosMapa datos;
    datos.titulo = red.estacion(o).nombre + " -> " + red.estacion(d).nombre;
    double coste;
    datos.ruta = rutaMinima(red, o, d, coste);
    cout << (unidad == "km" ? "Ruta mas corta:\n" : "Ruta mas rapida:\n");
    escribirRuta(datos.ruta);

    if (x != -1) {
        datos.accidente = x;
        if (x == o || x == d) {
            cout << "El accidente es en el origen o en el destino: no se puede hacer el viaje.\n";
        } else {
            cout << "Con accidente en " << red.estacion(x).nombre << ":\n";
            bool pasaba = find(datos.ruta.begin(), datos.ruta.end(), x) != datos.ruta.end();
            if (!pasaba) {
                cout << "  La ruta no pasaba por ahi: no cambia.\n";   // no hace falta recalcular nada
            } else {
                double costeDesvio;
                datos.desvio = rutaMinima(red.cortarEstacion(x), o, d, costeDesvio);
                if (datos.desvio.empty()) {
                    cout << "  NO HAY RUTA ALTERNATIVA\n";
                } else {
                    escribirRuta(datos.desvio);
                    double km0, min0, km1, min1;
                    medirCamino(red, datos.ruta, km0, min0);
                    medirCamino(red, datos.desvio, km1, min1);
                    cout << "  El desvio supone " << km1 - km0 << " km y " << textoTiempo(min1 - min0) << " mas";
                    if (coste > 0) cout << " (" << (int)(100 * (costeDesvio - coste) / coste) << " % mas "
                                        << (unidad == "km" ? "largo" : "lento") << ")";
                    cout << "\n";
                }
            }
        }
    }
    if (conMapa) escribirMapa(red, ficheroGeojson, datos);
}

// Paso 5: impacto de un accidente en x sobre toda la red y los trenes reales
void accidente(int x, bool conMapa) {
    DatosMapa datos;
    datos.titulo = "Accidente en " + red.estacion(x).nombre;
    datos.accidente = x;
    Grafo rota = red.cortarEstacion(x);
    cout << "*** Accidente en " << red.estacion(x).nombre << " ***\n";

    // 1) Estaciones aisladas: las que no estan en el componente conexo mas grande (BPP)
    vector<int> marca;
    int componentes = componentesBPP(rota, marca);
    vector<int> tam(componentes, 0);
    for (int v = 0; v < rota.numNodos(); v++)
        if (marca[v] != NO_VISITADO) tam[marca[v]]++;
    int mayor = 0;
    for (int c = 1; c < componentes; c++)
        if (tam[c] > tam[mayor]) mayor = c;
    for (int v = 0; v < rota.numNodos(); v++)
        if (marca[v] != NO_VISITADO && marca[v] != mayor) datos.aisladas.push_back(v);
    cout << "La red queda en " << componentes << " componente(s) conexo(s). Estaciones aisladas: "
         << datos.aisladas.size() << "\n";
    for (int i = 0; i < (int)datos.aisladas.size() && i < 10; i++)
        cout << "  - " << red.estacion(datos.aisladas[i]).nombre << "\n";
    if (datos.aisladas.size() > 10) cout << "  ... y " << datos.aisladas.size() - 10 << " mas\n";

    // 2) Nuevos puntos de articulacion (algoritmo con BPP antes y despues del corte)
    vector<pair<int, int>> puentes;
    vector<int> antes = articulacionBPP(red, puentes);
    vector<int> despues = articulacionBPP(rota, puentes);
    vector<bool> eraCritica(red.numNodos(), false);
    for (int v : antes) eraCritica[v] = true;
    for (int v : antes)
        if (v != x) datos.criticas.push_back(v);
    for (int v : despues)
        if (!eraCritica[v]) datos.nuevasCriticas.push_back(v);
    cout << "Nuevos puntos de articulacion: ";
    for (int i = 0; i < (int)datos.nuevasCriticas.size(); i++)
        cout << (i > 0 ? ", " : "") << red.estacion(datos.nuevasCriticas[i]).nombre;
    if (datos.nuevasCriticas.empty()) cout << "ninguna";
    cout << "\n";

    // 3) Desvios de los trenes reales que pasaban por x (Dijkstra con las mismas paradas, sin x)
    int acortados;
    vector<Desvio> desvios = calcularDesvios(rota, trenes, x, acortados);
    int conDesvio = 0, sinRuta = 0, muyLargos = 0, circulaciones = 0;
    for (const Desvio& d : desvios) {
        if (d.costeDespues == INF) sinRuta++;
        else conDesvio++;
        if (d.costeDespues != INF && d.costeDespues > 2 * d.costeAntes) muyLargos++;
    }
    for (const Tren& t : trenes)
        if (pasaPor(t, x)) circulaciones += t.frecuencia;
    // Un "servicio" es un patron de paradas (ej. AV Madrid -> Barcelona parando en Zaragoza);
    // su frecuencia es cuantas circulaciones (trenes reales del horario) siguen ese patron.
    cout << "\nServicios afectados: " << desvios.size() + acortados << " (" << circulaciones << " circulaciones) -> "
         << conDesvio << " con desvio, " << sinRuta << " sin ruta posible, " << acortados
         << " acortados (empezaban o acababan aqui)\n";
    if (muyLargos > 0)
        cout << "De los desviados, " << muyLargos << " tendrian que recorrer MAS DEL DOBLE (en la realidad se cancelarian)\n";
    if (!desvios.empty()) cout << "\nPrimeros servicios (los mas frecuentes):\n";
    for (int i = 0; i < (int)desvios.size() && i < 10; i++) {
        const Desvio& d = desvios[i];
        cout << "  " << nombreTren(trenes[d.tren]) << " (frec. " << trenes[d.tren].frecuencia << "): " << d.costeAntes
             << " " << unidad << " -> ";
        if (d.costeDespues == INF) cout << "SIN RUTA\n";
        else if (d.costeDespues <= d.costeAntes) cout << d.costeDespues << " " << unidad << " (se salta la parada, sin rodeo)\n";
        else cout << d.costeDespues << " " << unidad << " (+" << d.costeDespues - d.costeAntes << ")"
                  << (d.costeDespues > 2 * d.costeAntes ? "  [mas del doble]" : "") << "\n";
    }
    if (desvios.size() > 10) cout << "  ... y " << desvios.size() - 10 << " mas\n";

    // En el mapa se dibuja el tren afectado mas frecuente: su ruta normal y su desvio (si lo hay)
    if (conMapa) {
        if (!desvios.empty()) {
            const Desvio& d = desvios[0];
            datos.titulo += " | " + nombreTren(trenes[d.tren]) + (d.costeDespues == INF ? " (sin ruta posible)" : "");
            datos.ruta = trenes[d.tren].recorrido;
            datos.desvio = d.recDespues;
        }
        escribirMapa(red, ficheroGeojson, datos);
    }
}

// ---------------------------------------------------------- main

int main(int argc, char* argv[]) {
    if (argc == 2 && string(argv[1]) == "--ayuda") {
        cout << AYUDA;
        return 0;
    }
    // Separar las opciones (--mapa, --accidente X) del resto de argumentos
    vector<string> args;
    bool conMapa = false, porTiempo = false;
    string textoAccidente;
    for (int i = 1; i < argc; i++) {
        string a = argv[i];
        if (a == "--mapa") conMapa = true;
        else if (a == "--tiempo") porTiempo = true;
        else if (a == "--accidente" && i + 1 < argc) textoAccidente = argv[++i];
        else args.push_back(a);
    }
    if (args.size() < 2) {
        cout << USO;
        return 1;
    }
    string fichero = args[0];
    string comando = args[1];

    string ext = ".graph";
    if (fichero.size() < ext.size() || fichero.substr(fichero.size() - ext.size()) != ext) {
        cout << "El fichero debe acabar en .graph (por ejemplo data/completa.graph)\n";
        return 1;
    }
    if (porTiempo) unidad = "min";
    if (!red.leer(fichero, porTiempo)) {
        cout << "No se puede abrir " << fichero << "\n";
        return 1;
    }
    // Los ficheros de trenes y del mapa se llaman igual pero acaban en .trenes y .geojson
    string base = fichero.substr(0, fichero.size() - ext.size());
    if (!leerTrenes(base + ".trenes", trenes)) cout << "Aviso: no encuentro " << base << ".trenes\n";
    // El recorrido de cada tren (miles de Dijkstra) solo hace falta en 'estaciones' y 'accidente'
    if (comando == "estaciones" || comando == "accidente") prepararTrenes(red, trenes);
    ficheroGeojson = base + ".geojson";

    cout << fixed << setprecision(1);
    if (comando == "mapa" && args.size() == 2) {
        mapa();
    } else if (comando == "estaciones" && args.size() <= 3) {
        estaciones(args.size() == 3 ? args[2] : "");
    } else if (comando == "info" && args.size() == 2) {
        info();
    } else if (comando == "criticas" && args.size() == 2) {
        criticas(conMapa);
    } else if (comando == "ruta" && args.size() == 4) {
        int o = buscarEstacion(args[2]);
        int d = buscarEstacion(args[3]);
        int x = -1;
        if (!textoAccidente.empty()) x = buscarEstacion(textoAccidente);
        if (o == -1 || d == -1 || (!textoAccidente.empty() && x == -1)) return 1;
        ruta(o, d, x, conMapa);
    } else if (comando == "accidente" && args.size() == 3) {
        int x = buscarEstacion(args[2]);
        if (x == -1) return 1;
        accidente(x, conMapa);
    } else {
        cout << USO;
        return 1;
    }
    return 0;
}
