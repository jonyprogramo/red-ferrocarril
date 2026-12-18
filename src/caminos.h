// Caminos minimos del Tema 4 (apartado 4.3.3). Coste de un camino = suma de los pesos de sus aristas
// (km, o minutos estimados si el grafo se leyo con la opcion de tiempo).
//
// Dijkstra (desde un origen a todos los demas, pesos >= 0):
//   S = conjunto de nodos ESCOGIDOS (su distancia ya es definitiva); T = V - S los CANDIDATOS.
//   Camino ESPECIAL a v: camino desde el origen en el que todos los nodos menos v estan en S.
//   D[v] = coste del camino especial mas corto hasta v;  P[v] = nodo anterior a v en ese camino.
//   En cada paso se escoge el candidato con menor D, se pasa a S y se actualiza D de sus adyacentes.
//   - Version basica (vectores D, P, S; buscar el minimo recorriendo todos los nodos): O(n^2)
//   - Version con cola de prioridad y listas de adyacencia: O(a log n)
//
// Floyd (entre todos los pares de nodos):
//   D[i][j] = coste minimo de i a j; P[i][j] = nodo intermedio k por el que pasa (-1 si van directos).
//   Para cada pivote k se mira si ir de i a j pasando por k es mas corto.  O(n^3)
#ifndef CAMINOS_H
#define CAMINOS_H

#include "grafo.h"

void dijkstraBasico(const Grafo& g, int origen, vector<double>& D, vector<int>& P);
void dijkstraCola(const Grafo& g, int origen, vector<double>& D, vector<int>& P);

// Camino de origen a destino siguiendo P hacia atras (vacio si no hay camino).
vector<int> camino(const vector<int>& P, int origen, int destino);

void floyd(const Grafo& g, vector<vector<double>>& D, vector<vector<int>>& P);

// Camino de i a j con la matriz P de Floyd: camino(i, k), k, camino(k, j). Incluye i y j.
// Solo tiene sentido si D[i][j] < INF.
vector<int> caminoFloyd(const vector<vector<int>>& P, int i, int j);

// km y minutos de un camino (lista de estaciones), sumando el tramo de menor peso entre cada par seguido
void medirCamino(const Grafo& g, const vector<int>& ruta, double& km, double& min);

#endif
