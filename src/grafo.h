// Grafo de la red ferroviaria (Tema 4): grafo NO dirigido y con pesos G = (V, A, W)
//   V = estaciones (n nodos, numerados 0..n-1)
//   A = tramos de via entre dos estaciones (a aristas)
//   W = peso de cada arista: los km reales de via o, con la opcion --tiempo, los minutos estimados
//       (alta velocidad a 250 km/h y convencional a 100 km/h)
//
// Representacion: LISTAS DE ADYACENCIA. La red es un grafo escaso (a << n^2: en la red completa
// hay unas 1000 aristas frente a las n^2 = 550.000 casillas de una matriz), asi que las listas
// ocupan O(n + a) y los recorridos (BPP, BPA, Dijkstra con cola) son O(n + a) u O(a log n).
// La MATRIZ DE COSTES (matriz()) solo se construye para Floyd, que la necesita.
#ifndef GRAFO_H
#define GRAFO_H

#include <string>
#include <vector>

using namespace std;

const double INF = 1e18;   // "infinito": coste de ir a un nodo al que no se puede llegar

struct Estacion {
    string codigo;   // codigo de la estacion en Renfe
    string nombre;
    double lat, lon;
};

struct Tramo {
    int destino;
    double km;     // distancia real
    double min;    // tiempo estimado
    double peso;   // el que usan los algoritmos: km o min, segun se lea el grafo
};

class Grafo {
public:
    bool leer(string fichero, bool porTiempo = false);   // peso = min si porTiempo, si no km. false si no se abre

    int numNodos() const { return nodos.size(); }
    int numTramos() const { return tramos; }
    const Estacion& estacion(int v) const { return nodos[v]; }
    const vector<Tramo>& vecinos(int v) const { return ady[v]; }
    bool estaCortada(int v) const { return cortada[v]; }

    Grafo cortarEstacion(int v) const;      // COPIA de la red con la estacion v cortada (accidente)

    vector<vector<double>> matriz() const;  // matriz de costes n x n (solo para Floyd)

private:
    vector<Estacion> nodos;
    vector<vector<Tramo>> ady;
    vector<bool> cortada;
    int tramos = 0;
};

#endif
