// Experimentos reproducibles: se ejecutan sobre las dos redes y guardan CSV en resultados/.
//   1) tiempos.csv    -> algoritmos distintos para el mismo problema (mismo dataset), en las dos redes
//   2) impacto.csv    -> que pasa si se corta CADA estacion: componentes conexos, servicios afectados,
//                        sin ruta y km de mas
//   3) km_vs_tiempo.csv -> el mismo algoritmo con dos pesos: ruta mas corta (km) frente a mas rapida (min)
// Uso: ./experimentos
#include <chrono>
#include <cmath>
#include <iomanip>
#include <fstream>
#include <iostream>

#include "caminos.h"
#include "trenes.h"
#include "recorridos.h"

// Milisegundos transcurridos desde 'inicio'
double ms(chrono::steady_clock::time_point inicio) {
    return chrono::duration<double, milli>(chrono::steady_clock::now() - inicio).count();
}

bool mismasDistancias(const vector<double>& a, const vector<double>& b) {
    for (int i = 0; i < (int)a.size(); i++)
        if (fabs(a[i] - b[i]) > 1e-6) return false;
    return true;
}

// ---------------------------------------------------------- 1) tiempos

// Los algoritmos O(n + a) tardan microsegundos: se repiten y se da la media para que no salga ruido
const int REPETICIONES = 100;

// Coste real de un camino sumando la matriz de costes, para comprobar caminoFloyd
double costeCamino(const vector<vector<double>>& M, const vector<int>& ruta) {
    double total = 0;
    for (int i = 0; i + 1 < (int)ruta.size(); i++) total += M[ruta[i]][ruta[i + 1]];
    return total;
}

void experimentoTiempos(string nombre, const Grafo& g, ofstream& csv) {
    int n = g.numNodos();
    cout << "[" << nombre << "] tiempos de los algoritmos...\n";

    // Componentes conexos: BPP vs BPA (media de REPETICIONES)
    vector<int> c1, c2;
    int k1 = 0, k2 = 0;
    auto t = chrono::steady_clock::now();
    for (int r = 0; r < REPETICIONES; r++) k1 = componentesBPP(g, c1);
    double tBPP = ms(t) / REPETICIONES;
    t = chrono::steady_clock::now();
    for (int r = 0; r < REPETICIONES; r++) k2 = componentesBPA(g, c2);
    double tBPA = ms(t) / REPETICIONES;
    csv << nombre << ",componentes_conexos,BPP," << n << "," << tBPP << "," << k1 << "," << (c1 == c2) << "\n";
    csv << nombre << ",componentes_conexos,BPA," << n << "," << tBPA << "," << k2 << "," << (c1 == c2) << "\n";

    // Puntos de articulacion: ingenuo O(n(n+a)) vs BPP con nbpp y bajo O(n+a)
    vector<pair<int, int>> puentes;
    t = chrono::steady_clock::now();
    vector<int> ing = articulacionIngenuo(g);
    double tIng = ms(t);
    vector<int> efi;
    t = chrono::steady_clock::now();
    for (int r = 0; r < REPETICIONES; r++) efi = articulacionBPP(g, puentes);
    double tEfi = ms(t) / REPETICIONES;
    csv << nombre << ",articulacion,ingenuo," << n << "," << tIng << "," << ing.size() << "," << (ing == efi) << "\n";
    csv << nombre << ",articulacion,BPP_nbpp_bajo," << n << "," << tEfi << "," << efi.size() << "," << (ing == efi) << "\n";

    // Caminos minimos entre todos los pares: Dijkstra basico x n, Dijkstra con cola x n, Floyd
    vector<vector<double>> Db(n), Dc(n), Df;
    vector<vector<int>> Pf;
    vector<int> P;
    t = chrono::steady_clock::now();
    for (int s = 0; s < n; s++) dijkstraBasico(g, s, Db[s], P);
    double tDb = ms(t);
    t = chrono::steady_clock::now();
    for (int s = 0; s < n; s++) dijkstraCola(g, s, Dc[s], P);
    double tDc = ms(t);
    t = chrono::steady_clock::now();
    floyd(g, Df, Pf);
    double tF = ms(t);
    bool iguales = true;
    for (int s = 0; s < n; s++)
        if (!mismasDistancias(Db[s], Dc[s]) || !mismasDistancias(Dc[s], Df[s])) iguales = false;
    csv << nombre << ",todos_los_pares,Dijkstra_basico," << n << "," << tDb << ",," << iguales << "\n";
    csv << nombre << ",todos_los_pares,Dijkstra_cola," << n << "," << tDc << ",," << iguales << "\n";
    csv << nombre << ",todos_los_pares,Floyd," << n << "," << tF << ",," << iguales << "\n";

    // Comprobacion: el camino que reconstruye caminoFloyd con la matriz P cuesta exactamente D[i][j]
    vector<vector<double>> M = g.matriz();
    long comprobados = 0;
    bool caminosOk = true;
    t = chrono::steady_clock::now();
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++)
            if (i != j && Df[i][j] < INF) {
                if (fabs(costeCamino(M, caminoFloyd(Pf, i, j)) - Df[i][j]) > 1e-6) caminosOk = false;
                comprobados++;
            }
    double tCam = ms(t);
    csv << nombre << ",reconstruir_caminos,caminoFloyd," << n << "," << tCam << "," << comprobados << "," << caminosOk << "\n";

    cout << "  articulacion: ingenuo " << tIng << " ms, BPP con nbpp y bajo " << tEfi << " ms"
         << (ing == efi ? " (coinciden)" : " (NO COINCIDEN)") << "\n"
         << "  todos los pares: Dijkstra basico " << tDb << " ms, con cola " << tDc << " ms, Floyd " << tF
         << " ms" << (iguales ? " (mismas distancias)" : " (DISTINTAS)") << "\n"
         << "  caminoFloyd: " << comprobados << " caminos reconstruidos"
         << (caminosOk ? " (su coste coincide con D)" : " (ERROR: coste distinto de D)") << "\n";
}

// ---------------------------------------------------------- 2) impacto de los accidentes

// Corta una a una todas las estaciones y apunta que pasa (lo mismo que el comando 'accidente').
void experimentoImpacto(string nombre, const Grafo& g, const vector<Tren>& trenes, ofstream& csv) {
    cout << "[" << nombre << "] cortando cada estacion...\n";
    vector<pair<int, int>> puentes;
    vector<int> lista = articulacionBPP(g, puentes);
    vector<bool> esCritica(g.numNodos(), false);
    for (int v : lista) esCritica[v] = true;

    for (int x = 0; x < g.numNodos(); x++) {
        Grafo rota = g.cortarEstacion(x);
        vector<int> comp;
        int componentes = componentesBPP(rota, comp);
        int acortados;
        vector<Desvio> desvios = calcularDesvios(rota, trenes, x, acortados);
        int conDesvio = 0, sinRuta = 0;
        double kmExtra = 0;
        for (const Desvio& d : desvios) {
            if (d.costeDespues == INF) sinRuta++;
            else {
                conDesvio++;
                if (d.costeDespues > d.costeAntes) kmExtra += d.costeDespues - d.costeAntes;   // saltarse la parada no cuenta como rodeo
            }
        }
        csv << nombre << ",\"" << g.estacion(x).nombre << "\"," << esCritica[x] << "," << componentes << ","
            << desvios.size() + acortados << "," << conDesvio << "," << sinRuta << "," << acortados << ","
            << (conDesvio > 0 ? kmExtra / conDesvio : 0) << "\n";
    }
}

// ---------------------------------------------------------- 3) ruta mas corta (km) frente a ruta mas rapida (tiempo)

// Mismo algoritmo (Dijkstra con cola) con dos pesos distintos sobre la misma red: ¿cuantas veces la ruta
// mas rapida no es la mas corta, cuantos km de mas recorre y cuanto tiempo ahorra?
void experimentoKmTiempo(string nombre, const Grafo& gKm, const Grafo& gMin, ofstream& csv) {
    cout << "[" << nombre << "] ruta mas corta frente a ruta mas rapida...\n";
    int n = gKm.numNodos();
    long pares = 0, distintas = 0;
    double sumaKmDeMas = 0, sumaMinAhorrados = 0, maxAhorro = 0;
    int ejemploO = -1, ejemploD = -1;
    vector<double> Dk, Dm;
    vector<int> Pk, Pm;
    for (int o = 0; o < n; o++) {
        dijkstraCola(gKm, o, Dk, Pk);
        dijkstraCola(gMin, o, Dm, Pm);
        for (int d = o + 1; d < n; d++) {
            if (Dk[d] == INF) continue;
            pares++;
            double kmCorta, minCorta, kmRapida, minRapida;
            medirCamino(gKm, camino(Pk, o, d), kmCorta, minCorta);
            medirCamino(gMin, camino(Pm, o, d), kmRapida, minRapida);
            if (minCorta - minRapida > 0.5) {               // la mas rapida ahorra al menos medio minuto
                distintas++;
                sumaKmDeMas += kmRapida - kmCorta;
                sumaMinAhorrados += minCorta - minRapida;
                if (minCorta - minRapida > maxAhorro) {
                    maxAhorro = minCorta - minRapida;
                    ejemploO = o;
                    ejemploD = d;
                }
            }
        }
    }
    csv << nombre << "," << pares << "," << distintas << "," << 100.0 * distintas / pares << ","
        << (distintas > 0 ? sumaKmDeMas / distintas : 0) << "," << (distintas > 0 ? sumaMinAhorrados / distintas : 0)
        << "," << maxAhorro << ",\"" << (ejemploO >= 0 ? gKm.estacion(ejemploO).nombre : "") << "\",\""
        << (ejemploD >= 0 ? gKm.estacion(ejemploD).nombre : "") << "\"\n";
    cout << "  " << distintas << " de " << pares << " pares (" << 100.0 * distintas / pares
         << " %) tienen una ruta mas rapida distinta de la mas corta\n";
}

// ---------------------------------------------------------- main

int main() {
    ofstream tiempos("resultados/tiempos.csv"), impacto("resultados/impacto.csv"), kmTiempo("resultados/km_vs_tiempo.csv");
    if (!tiempos || !impacto || !kmTiempo) {
        cout << "No se puede escribir en resultados/ (crea la carpeta o usa 'make experimentos')\n";
        return 1;
    }
    tiempos << "red,problema,algoritmo,nodos,ms,resultado,coinciden\n";
    impacto << fixed << setprecision(1);
    impacto << "red,estacion,articulacion,componentes,servicios_afectados,con_desvio,sin_ruta,acortados,km_extra_medio\n";
    kmTiempo << fixed << setprecision(1);
    kmTiempo << "red,pares,pares_ruta_distinta,pct_ruta_distinta,km_de_mas_medio,min_ahorrados_medio,"
                "max_min_ahorrados,ejemplo_origen,ejemplo_destino\n";

    vector<string> redes = {"alta_velocidad", "completa"};
    for (string nombre : redes) {
        Grafo g, gMin;                           // la misma red con peso = km y con peso = minutos
        vector<Tren> trenes;
        if (!g.leer("data/" + nombre + ".graph") || !gMin.leer("data/" + nombre + ".graph", true) ||
            !leerTrenes("data/" + nombre + ".trenes", trenes)) {
            cout << "Faltan los ficheros de data/" << nombre << "\n";
            return 1;
        }
        prepararTrenes(g, trenes);
        experimentoTiempos(nombre, g, tiempos);
        experimentoImpacto(nombre, g, trenes, impacto);
        experimentoKmTiempo(nombre, g, gMin, kmTiempo);
    }
    cout << "Listo: resultados/tiempos.csv, resultados/impacto.csv y resultados/km_vs_tiempo.csv\n";
    return 0;
}
