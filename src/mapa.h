// Mapa interactivo (Leaflet): genera mapa.html y lo abre en el navegador.
#ifndef MAPA_H
#define MAPA_H

#include "grafo.h"

// Todo lo que se puede dibujar encima de la red (lo que este vacio no se dibuja)
struct DatosMapa {
    string titulo;
    vector<int> criticas;          // puntos de articulacion (rojo)
    int accidente = -1;            // estacion cortada (-1 si no hay accidente)
    vector<int> nuevasCriticas;    // puntos de articulacion que aparecen por culpa del accidente (naranja)
    vector<int> aisladas;          // estaciones fuera del componente conexo principal tras el corte (gris)
    vector<int> ruta;              // ruta normal (azul)
    vector<int> desvio;            // ruta nueva por culpa del accidente (verde)
};

// Dibuja la red de vias (forma real sacada de <red>_vias.geojson), todas las estaciones con su nombre
// y lo que venga en 'datos'. Cada cosa va en una capa que se puede encender y apagar.
void escribirMapa(const Grafo& red, string ficheroGeojson, const DatosMapa& datos);

#endif
