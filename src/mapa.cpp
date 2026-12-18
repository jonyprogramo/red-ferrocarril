// Mapa interactivo con Leaflet, igual que en el ejemplo de clase (aed-grafos-ejemplo).
#include "mapa.h"

#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

// Texto para JavaScript entre comillas dobles: hay que escapar las comillas y las contrabarras
string textoJS(string s) {
    string r;
    for (char c : s) {
        if (c == '"' || c == '\\') r += '\\';
        r += c;
    }
    return r;
}

// Escribe una lista de estaciones como array de JavaScript: [3, 17, 25]
string listaJS(const vector<int>& nodos) {
    string s = "[";
    for (int i = 0; i < (int)nodos.size(); i++) s += (i > 0 ? ", " : "") + to_string(nodos[i]);
    return s + "]";
}

void escribirMapa(const Grafo& red, string ficheroGeojson, const DatosMapa& datos) {
    // Dos ficheros: la via fisica tal cual (fondo del mapa) y la forma de cada tramo entre estaciones (rutas)
    string ficheroVias = ficheroGeojson.substr(0, ficheroGeojson.size() - 8) + "_vias.geojson";
    ifstream geoVias(ficheroVias), geoTramos(ficheroGeojson);
    if (!geoVias || !geoTramos) {
        cout << "No encuentro " << ficheroVias << " o " << ficheroGeojson << ", no puedo dibujar el mapa\n";
        return;
    }
    stringstream vias, tramos;
    vias << geoVias.rdbuf();                     // los .geojson enteros se meten tal cual en la pagina
    tramos << geoTramos.rdbuf();

    ofstream html("mapa.html");
    html << setprecision(8);
    html << "<!doctype html>\n<html lang='es'>\n<head>\n<meta charset='utf-8'>\n<title>Red ferroviaria</title>\n"
            "<link rel='stylesheet' href='https://unpkg.com/leaflet@1.9.4/dist/leaflet.css'>\n"
            "<script src='https://unpkg.com/leaflet@1.9.4/dist/leaflet.js'></script>\n"
            "<style>html, body, #mapa { height: 100%; margin: 0; }\n"
            ".titulo { background: white; padding: 6px 10px; font: bold 15px sans-serif; }</style>\n"
            "</head>\n<body>\n<div id='mapa'></div>\n<script>\n";

    // Datos que calcula el C++
    html << "const vias = " << vias.str() << ";\n";
    html << "const tramos = " << tramos.str() << ";\n";
    html << "const estaciones = [";              // [lat, lon, "nombre"] de cada estacion (la posicion es su id)
    for (int v = 0; v < red.numNodos(); v++)
        html << "[" << red.estacion(v).lat << ", " << red.estacion(v).lon << ", \"" << textoJS(red.estacion(v).nombre) << "\"], ";
    html << "];\n";
    html << "const titulo = \"" << textoJS(datos.titulo) << "\";\n";
    html << "const criticas = " << listaJS(datos.criticas) << ";\n";
    html << "const accidente = " << datos.accidente << ";\n";
    html << "const nuevasCriticas = " << listaJS(datos.nuevasCriticas) << ";\n";
    html << "const aisladas = " << listaJS(datos.aisladas) << ";\n";
    html << "const ruta = " << listaJS(datos.ruta) << ";\n";
    html << "const desvio = " << listaJS(datos.desvio) << ";\n";

    // Dibujo (JavaScript + Leaflet)
    html << R"(
const mapa = L.map('mapa', { zoomSnap: 0.25 }).setView([40.4, -3.7], 6);   // centrado en Espana
L.tileLayer('https://server.arcgisonline.com/ArcGIS/rest/services/World_Street_Map/MapServer/tile/{z}/{y}/{x}',
            { maxZoom: 19, attribution: 'Tiles &copy; Esri' }).addTo(mapa);

// Vias (cada trozo de via real una vez): alta velocidad en morado, convencional en gris
const red = L.geoJSON(vias, { style: f => ({ color: f.properties.av ? '#8e44ad' : '#7f8c8d', weight: 2 }) }).addTo(mapa);

// Forma real de cada tramo entre estaciones (u, v), para dibujar las rutas siguiendo las vias
const forma = {};
for (const f of tramos.features) {
  const puntos = f.geometry.coordinates.map(p => [p[1], p[0]]);   // geojson va en [lon, lat]
  forma[f.properties.u + '-' + f.properties.v] = puntos;
  forma[f.properties.v + '-' + f.properties.u] = puntos.slice().reverse();
}
function linea(lista, color, grosor) {
  let puntos = [];
  for (let i = 0; i + 1 < lista.length; i++) puntos = puntos.concat(forma[lista[i] + '-' + lista[i + 1]]);
  return L.polyline(puntos, { color: color, weight: grosor, opacity: 0.8 });
}
function punto(v, color, radio) {
  const e = estaciones[v];
  return L.circleMarker([e[0], e[1]], { radius: radio, color: color, weight: 2, fillColor: color, fillOpacity: 0.9 })
    .bindTooltip(e[2]);
}
function muestra(color) { return '<span style="color:' + color + '">&#9679;</span> '; }

// Cada cosa en su capa (se pueden encender y apagar en el cuadro de arriba a la derecha)
const capas = {};
const todas = L.layerGroup();
for (let v = 0; v < estaciones.length; v++)
  L.circleMarker([estaciones[v][0], estaciones[v][1]], { radius: 3, color: '#333', weight: 1, fillColor: 'white', fillOpacity: 1 })
    .bindTooltip(estaciones[v][2]).addTo(todas);
capas['&#9675; Estaciones (pasa el raton para ver el nombre)'] = todas.addTo(mapa);

function capa(nombre, lista, color, radio) {
  if (lista.length == 0) return;
  const grupo = L.layerGroup();
  for (const v of lista) punto(v, color, radio).addTo(grupo);
  capas[muestra(color) + nombre + ' (' + lista.length + ')'] = grupo.addTo(mapa);
}
capa('Puntos de articulacion', criticas, 'red', 5);
capa('Nuevos puntos de articulacion por el accidente', nuevasCriticas, 'orange', 6);
capa('Estaciones aisladas (fuera del componente conexo principal)', aisladas, '#555', 6);

let zona = red.getBounds();                          // zoom: toda la red...
if (ruta.length > 0) {
  const l = linea(ruta, 'blue', 6).addTo(mapa);
  capas['<span style="color:blue">&#9644;</span> Ruta normal'] = l;
  zona = l.getBounds();                              // ...o la ruta
}
if (desvio.length > 0) {
  const l = linea(desvio, 'green', 4).addTo(mapa);
  capas['<span style="color:green">&#9644;</span> Desvio'] = l;
  zona.extend(l.getBounds());
}
if (accidente >= 0) {
  const a = L.circleMarker([estaciones[accidente][0], estaciones[accidente][1]],
                           { radius: 12, color: 'black', weight: 3, fillColor: 'red', fillOpacity: 1 })
    .addTo(mapa).bindPopup('ACCIDENTE: ' + estaciones[accidente][2]).openPopup();
  capas[muestra('red') + 'Accidente'] = a;
  if (ruta.length == 0) {                            // sin ruta: acercarse al accidente y a lo aislado
    zona = L.latLngBounds([[estaciones[accidente][0], estaciones[accidente][1]]]);
    for (const v of aisladas.concat(nuevasCriticas)) zona.extend([estaciones[v][0], estaciones[v][1]]);
  }
}
L.control.layers(null, capas, { collapsed: false }).addTo(mapa);

const cuadro = L.control({ position: 'bottomleft' });
cuadro.onAdd = () => {
  const div = L.DomUtil.create('div', 'titulo');
  div.innerHTML = titulo + '<br><small style="font-weight:normal"><span style="color:#8e44ad">&#9644;</span> Alta velocidad '
                + '<span style="color:#7f8c8d">&#9644;</span> Convencional</small>';
  return div;
};
cuadro.addTo(mapa);
mapa.fitBounds(zona, { padding: [40, 40], maxZoom: 9 });
</script>
</body>
</html>
)";
    html.close();
    cout << "\nMapa guardado en mapa.html\n";

    // Abrirlo en el navegador (igual que el ejemplo de clase): en Mac con 'open', en WSL el de Windows,
    // en Linux el predeterminado
#if defined(__APPLE__)
    string abrir = "open ";
#else
    string abrir = getenv("WSL_DISTRO_NAME") ? "explorer.exe " : "xdg-open ";
#endif
    if (system((abrir + "mapa.html >/dev/null 2>&1 &").c_str()) != 0) cout << "Abrelo a mano en el navegador.\n";
}
