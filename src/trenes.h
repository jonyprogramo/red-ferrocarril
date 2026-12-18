// Trenes reales de Renfe y sus desvios cuando hay un accidente en una estacion.
#ifndef TRENES_H
#define TRENES_H

#include "grafo.h"

struct Tren {
    string tipo;              // "AV" o "CONV"
    int frecuencia;           // cuantos trenes reales siguen este mismo patron
    vector<int> paradas;      // estaciones donde para (ids del .graph)
    vector<int> recorrido;    // TODAS las estaciones por las que pasa (tambien las que no para)
    double coste;             // coste de su recorrido normal (km o minutos, segun el peso del grafo)
    vector<bool> pasa;        // pasa[v] = true si el tren pasa por la estacion v (tabla para consultar al instante)
};

// Un tren afectado por un accidente: su ruta antes y despues
struct Desvio {
    int tren;                     // posicion del tren en el vector de trenes
    double costeAntes, costeDespues;   // costeDespues = INF si no hay ruta
    vector<int> recDespues;       // estaciones de la ruta nueva
};

// Lee el fichero .trenes (cada linea: tipo frecuencia k p1 ... pk)
bool leerTrenes(string fichero, vector<Tren>& trenes);

// Ruta que pasa por las paradas en orden (Dijkstra entre cada par de paradas seguidas).
// Devuelve el coste total (INF si no hay camino) y deja en 'recorrido' todas las estaciones.
double rutaPorParadas(const Grafo& g, const vector<int>& paradas, vector<int>& recorrido);

// Calcula el recorrido, el coste y la tabla 'pasa' de cada tren. Se hace UNA vez al cargar los trenes.
void prepararTrenes(const Grafo& g, vector<Tren>& trenes);

bool pasaPor(const Tren& t, int v);         // consulta la tabla: O(1)

// Accidente en x: para cada tren que pasa por x, nueva ruta en la red 'rota' (mismas paradas sin x).
// Los trenes que empiezan o acaban en x no se desvian, se acortan: solo se cuentan en 'acortados'.
// Devuelve los desvios en el orden del fichero (primero los trenes mas frecuentes).
vector<Desvio> calcularDesvios(const Grafo& rota, const vector<Tren>& trenes, int x, int& acortados);

#endif
