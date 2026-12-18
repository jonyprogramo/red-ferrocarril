#include "grafo.h"

#include <fstream>
#include <sstream>

// Formato del fichero .graph:
//   lineas con # al principio  -> comentarios
//   N M                        -> numero de nodos y de aristas
//   N lineas: id codigo lat lon nombre
//   M lineas: u v km min
bool Grafo::leer(string fichero, bool porTiempo) {
    ifstream f(fichero);
    if (!f) return false;

    string linea;
    while (getline(f, linea) && (linea.empty() || linea[0] == '#')) {}   // saltar comentarios y lineas vacias
    int n = 0, m = 0;
    stringstream(linea) >> n >> m;

    nodos.assign(n, Estacion());
    ady.assign(n, vector<Tramo>());
    cortada.assign(n, false);
    tramos = 0;
    for (int i = 0; i < n; i++) {
        int id;
        Estacion e;
        f >> id >> e.codigo >> e.lat >> e.lon;
        getline(f, e.nombre);                                    // el nombre es el resto de la linea
        if (!e.nombre.empty() && e.nombre.back() == '\r') e.nombre.pop_back();   // ficheros con fin de linea de Windows
        if (!e.nombre.empty() && e.nombre[0] == ' ') e.nombre.erase(0, 1);      // quitar el espacio del principio
        nodos[id] = e;
    }
    for (int i = 0; i < m; i++) {
        int u, v;
        double km, min;
        f >> u >> v >> km >> min;
        double peso = porTiempo ? min : km;
        ady[u].push_back({v, km, min, peso});    // no dirigido: la arista va en las dos listas
        ady[v].push_back({u, km, min, peso});
        tramos++;
    }
    return true;
}

Grafo Grafo::cortarEstacion(int x) const {
    Grafo g = *this;                             // copia: la red original no se toca
    for (Tramo t : ady[x]) {                     // quitar x de la lista de cada vecino
        vector<Tramo>& lista = g.ady[t.destino];
        for (int i = 0; i < (int)lista.size(); i++)
            if (lista[i].destino == x) {
                lista.erase(lista.begin() + i);
                break;
            }
        g.tramos--;
    }
    g.ady[x].clear();
    g.cortada[x] = true;
    return g;
}

// Matriz de costes: M[v][w] = peso del tramo v-w, 0 en la diagonal e INF si no hay tramo directo
vector<vector<double>> Grafo::matriz() const {
    int n = numNodos();
    vector<vector<double>> M(n, vector<double>(n, INF));
    for (int v = 0; v < n; v++) {
        M[v][v] = 0;
        for (Tramo t : ady[v])
            if (t.peso < M[v][t.destino]) M[v][t.destino] = t.peso;   // si hubiera tramos repetidos, el menor
    }
    return M;
}
