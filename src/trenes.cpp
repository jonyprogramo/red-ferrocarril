#include "trenes.h"

#include <fstream>
#include <sstream>

#include "caminos.h"

bool leerTrenes(string fichero, vector<Tren>& trenes) {
    ifstream f(fichero);
    if (!f) return false;

    string linea;
    while (getline(f, linea) && (linea.empty() || linea[0] == '#')) {}   // saltar comentarios y lineas vacias
    int T = 0;
    stringstream(linea) >> T;
    trenes.clear();

    trenes.resize(T);
    for (int i = 0; i < T; i++) {
        int k;
        f >> trenes[i].tipo >> trenes[i].frecuencia >> k;
        trenes[i].paradas.resize(k);
        for (int j = 0; j < k; j++) f >> trenes[i].paradas[j];
    }
    return true;
}

double rutaPorParadas(const Grafo& g, const vector<int>& paradas, vector<int>& recorrido) {
    recorrido.clear();
    recorrido.push_back(paradas[0]);
    double coste = 0;
    vector<double> D;
    vector<int> P;
    for (int i = 0; i + 1 < (int)paradas.size(); i++) {
        int a = paradas[i], b = paradas[i + 1];
        dijkstraCola(g, a, D, P);
        if (D[b] == INF) {                       // no hay via entre estas dos paradas
            recorrido.clear();
            return INF;
        }
        coste += D[b];
        vector<int> trozo = camino(P, a, b);
        for (int j = 1; j < (int)trozo.size(); j++)   // j = 1: 'a' ya esta en el recorrido
            recorrido.push_back(trozo[j]);
    }
    return coste;
}

void prepararTrenes(const Grafo& g, vector<Tren>& trenes) {
    for (Tren& t : trenes) {
        t.coste = rutaPorParadas(g, t.paradas, t.recorrido);
        t.pasa.assign(g.numNodos(), false);
        for (int v : t.recorrido) t.pasa[v] = true;
    }
}

bool pasaPor(const Tren& t, int v) {
    return t.pasa[v];
}

vector<Desvio> calcularDesvios(const Grafo& rota, const vector<Tren>& trenes, int x, int& acortados) {
    vector<Desvio> desvios;
    acortados = 0;
    for (int i = 0; i < (int)trenes.size(); i++) {
        const Tren& t = trenes[i];
        if (!pasaPor(t, x)) continue;
        if (t.paradas[0] == x || t.paradas.back() == x) {   // empieza o acaba ahi: se acorta
            acortados++;
            continue;
        }
        vector<int> paradas;                                // mismas paradas, menos la cortada
        for (int p : t.paradas)
            if (p != x) paradas.push_back(p);
        Desvio d;
        d.tren = i;
        d.costeAntes = t.coste;
        d.costeDespues = rutaPorParadas(rota, paradas, d.recDespues);
        desvios.push_back(d);
    }
    return desvios;
}
