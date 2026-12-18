// Recorridos del Tema 4 y sus aplicaciones en grafos no dirigidos:
//   - componentes conexos con BPP (busqueda primero en profundidad) y BPA (primero en anchura)  (4.3.1)
//   - puntos de articulacion: algoritmo ingenuo y algoritmo eficiente con BPP, nbpp y bajo     (4.3.5.1)
#ifndef RECORRIDOS_H
#define RECORRIDOS_H

#include "grafo.h"

const int NO_VISITADO = -1;

// marca[v] = numero del componente conexo de v (NO_VISITADO si v esta cortada).
// Devuelven cuantos componentes conexos hay.  O(n + a)
int componentesBPP(const Grafo& g, vector<int>& marca);
int componentesBPA(const Grafo& g, vector<int>& marca);

// Ingenuo: quitar cada nodo y comprobar con BPP si aumenta el numero de componentes conexos.  O(n (n + a))
vector<int> articulacionIngenuo(const Grafo& g);

// Eficiente: una sola BPP calculando nbpp[v] y bajo[v].  O(n + a)
// (en la bibliografia se conoce como algoritmo de Hopcroft-Tarjan)
// Tambien devuelve los puentes: aristas que, si se quitan, aumentan los componentes conexos.
vector<int> articulacionBPP(const Grafo& g, vector<pair<int, int>>& puentes);

#endif
