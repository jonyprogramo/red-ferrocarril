#include "recorridos.h"

#include <queue>

// ---------------------------------------------------------- componentes conexos (4.3.1)

// bpp(v): marcar v y recorrer en profundidad cada adyacente no visitado
void bpp(const Grafo& g, int v, int c, vector<int>& marca) {
    marca[v] = c;
    for (Tramo t : g.vecinos(v))
        if (marca[t.destino] == NO_VISITADO) bpp(g, t.destino, c, marca);
}

// bpa(s): igual pero con una cola C (primero los adyacentes cercanos, luego los lejanos)
void bpa(const Grafo& g, int s, int c, vector<int>& marca) {
    queue<int> C;
    marca[s] = c;
    C.push(s);
    while (!C.empty()) {
        int v = C.front();
        C.pop();
        for (Tramo t : g.vecinos(v))
            if (marca[t.destino] == NO_VISITADO) {
                marca[t.destino] = c;
                C.push(t.destino);
            }
    }
}

// Cada llamada a bpp desde el bucle principal recorre un componente conexo entero
int componentesBPP(const Grafo& g, vector<int>& marca) {
    marca.assign(g.numNodos(), NO_VISITADO);     // BorraMarcas
    int c = 0;
    for (int v = 0; v < g.numNodos(); v++)
        if (!g.estaCortada(v) && marca[v] == NO_VISITADO) {
            bpp(g, v, c, marca);
            c++;
        }
    return c;
}

int componentesBPA(const Grafo& g, vector<int>& marca) {
    marca.assign(g.numNodos(), NO_VISITADO);     // BorraMarcas
    int c = 0;
    for (int v = 0; v < g.numNodos(); v++)
        if (!g.estaCortada(v) && marca[v] == NO_VISITADO) {
            bpa(g, v, c, marca);
            c++;
        }
    return c;
}

// ---------------------------------------------------------- puntos de articulacion (4.3.5.1)

vector<int> articulacionIngenuo(const Grafo& g) {
    vector<int> marca, resultado;
    int antes = componentesBPP(g, marca);
    for (int v = 0; v < g.numNodos(); v++) {
        if (g.vecinos(v).empty()) continue;
        int despues = componentesBPP(g.cortarEstacion(v), marca);
        if (despues > antes) resultado.push_back(v);
    }
    return resultado;
}

// BPP que calcula, para cada nodo v:
//   nbpp[v] = numero de orden en que se visita v (1, 2, 3... ; NO_VISITADO si aun no se ha visitado)
//   bajo[v] = el nbpp mas pequeno al que se puede llegar desde v bajando por el arbol de la BPP
//             y subiendo despues por, como mucho, una arista de retroceso
// v es punto de articulacion si:
//   - v es la RAIZ del arbol y tiene 2 o mas hijos, o
//   - v NO es la raiz y tiene algun hijo w con bajo[w] >= nbpp[v] (desde w no se puede
//     volver por encima de v sin pasar por v)
void bppArticulacion(const Grafo& g, int v, int padre, int& contador, vector<int>& nbpp, vector<int>& bajo,
                     vector<bool>& esArticulacion, vector<pair<int, int>>& puentes) {
    nbpp[v] = contador;
    bajo[v] = contador;
    contador++;
    int hijos = 0;
    for (Tramo t : g.vecinos(v)) {
        int w = t.destino;
        if (nbpp[w] == NO_VISITADO) {            // arista del arbol: w es hijo de v
            hijos++;
            bppArticulacion(g, w, v, contador, nbpp, bajo, esArticulacion, puentes);
            bajo[v] = min(bajo[v], bajo[w]);
            if (padre != -1 && bajo[w] >= nbpp[v]) esArticulacion[v] = true;
            if (bajo[w] > nbpp[v]) puentes.push_back({v, w});   // w no puede ni llegar a v: v-w es puente
        } else if (w != padre) {                 // arista de retroceso a un antecesor
            bajo[v] = min(bajo[v], nbpp[w]);
        }
    }
    if (padre == -1 && hijos >= 2) esArticulacion[v] = true;  // caso especial: la raiz
}

vector<int> articulacionBPP(const Grafo& g, vector<pair<int, int>>& puentes) {
    int n = g.numNodos();
    int contador = 1;                            // nbpp empieza en 1, como en los ejemplos de clase
    vector<int> nbpp(n, NO_VISITADO), bajo(n, NO_VISITADO);
    vector<bool> esArticulacion(n, false);
    puentes.clear();
    for (int v = 0; v < n; v++)                  // una BPP por cada componente conexo
        if (!g.estaCortada(v) && nbpp[v] == NO_VISITADO)
            bppArticulacion(g, v, -1, contador, nbpp, bajo, esArticulacion, puentes);

    vector<int> resultado;
    for (int v = 0; v < n; v++)
        if (esArticulacion[v]) resultado.push_back(v);
    return resultado;
}
