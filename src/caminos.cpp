#include "caminos.h"

#include <algorithm>
#include <queue>

void dijkstraBasico(const Grafo& g, int origen, vector<double>& D, vector<int>& P) {
    int n = g.numNodos();
    D.assign(n, INF);
    P.assign(n, -1);
    vector<bool> S(n, false);                    // S[v] = true si v ya esta escogido (si no, es candidato)
    D[origen] = 0;

    for (int paso = 0; paso < n; paso++) {
        // 1) escoger el candidato con menor D (recorriendo todos los nodos: O(n))
        int v = -1;
        for (int i = 0; i < n; i++)
            if (!S[i] && D[i] < INF && (v == -1 || D[i] < D[v])) v = i;
        if (v == -1) break;                      // los que quedan no se pueden alcanzar
        S[v] = true;

        // 2) ¿el camino especial a cada adyacente es mas corto pasando por v?
        for (Tramo t : g.vecinos(v))
            if (!S[t.destino] && D[v] + t.peso < D[t.destino]) {
                D[t.destino] = D[v] + t.peso;
                P[t.destino] = v;
            }
    }
}

void dijkstraCola(const Grafo& g, int origen, vector<double>& D, vector<int>& P) {
    int n = g.numNodos();
    D.assign(n, INF);
    P.assign(n, -1);
    // Cola de prioridad de parejas (distancia, nodo). Con greater, arriba queda el candidato con MENOR D.
    priority_queue<pair<double, int>, vector<pair<double, int>>, greater<pair<double, int>>> cola;
    D[origen] = 0;
    cola.push({0, origen});

    while (!cola.empty()) {
        double d = cola.top().first;
        int v = cola.top().second;
        cola.pop();
        if (d > D[v]) continue;                  // entrada vieja: v ya se escogio con una D menor
        for (Tramo t : g.vecinos(v))
            if (D[v] + t.peso < D[t.destino]) {
                D[t.destino] = D[v] + t.peso;
                P[t.destino] = v;
                cola.push({D[t.destino], t.destino});
            }
    }
}

vector<int> camino(const vector<int>& P, int origen, int destino) {
    vector<int> ruta;
    for (int v = destino; v != -1; v = P[v]) ruta.push_back(v);   // ir hacia atras con P
    reverse(ruta.begin(), ruta.end());
    if (ruta[0] != origen) ruta.clear();                           // no se llego al origen
    return ruta;
}

void floyd(const Grafo& g, vector<vector<double>>& D, vector<vector<int>>& P) {
    int n = g.numNodos();
    D = g.matriz();                              // al principio: solo las aristas directas
    P.assign(n, vector<int>(n, -1));
    for (int k = 0; k < n; k++)                  // k = pivote: ¿ir de i a j pasando por k es mas corto?
        for (int i = 0; i < n; i++) {
            if (D[i][k] == INF) continue;        // de i no se llega a k: no hay nada que mejorar
            for (int j = 0; j < n; j++)
                if (D[i][k] + D[k][j] < D[i][j]) {
                    D[i][j] = D[i][k] + D[k][j];
                    P[i][j] = k;
                }
        }
}

// Nodos intermedios de i a j (sin incluir i ni j), recursivamente: camino(i, k), k, camino(k, j)
void caminoIntermedio(const vector<vector<int>>& P, int i, int j, vector<int>& ruta) {
    int k = P[i][j];
    if (k == -1) return;                         // i y j van directos
    caminoIntermedio(P, i, k, ruta);
    ruta.push_back(k);
    caminoIntermedio(P, k, j, ruta);
}

vector<int> caminoFloyd(const vector<vector<int>>& P, int i, int j) {
    vector<int> ruta = {i};
    if (i == j) return ruta;
    caminoIntermedio(P, i, j, ruta);
    ruta.push_back(j);
    return ruta;
}

void medirCamino(const Grafo& g, const vector<int>& ruta, double& km, double& min) {
    km = 0;
    min = 0;
    for (int i = 0; i + 1 < (int)ruta.size(); i++) {
        Tramo mejor = {-1, 0, 0, INF};
        for (Tramo t : g.vecinos(ruta[i]))
            if (t.destino == ruta[i + 1] && t.peso < mejor.peso) mejor = t;
        km += mejor.km;
        min += mejor.min;
    }
}
