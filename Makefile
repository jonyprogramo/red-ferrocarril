CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -pedantic -O2
NUCLEO := src/grafo.cpp src/recorridos.cpp src/caminos.cpp src/trenes.cpp src/mapa.cpp
CABECERAS := $(wildcard src/*.h)

# Python del entorno virtual .venv si existe; si no, el del sistema
PYTHON := $(if $(wildcard .venv/bin/python3),.venv/bin/python3,python3)

.PHONY: all datos experimentos graficas clean

all: ferrocarril experimentos_bin

# Programa principal: interfaz por comandos (./ferrocarril --ayuda)
ferrocarril: src/main.cpp $(NUCLEO) $(CABECERAS)
	$(CXX) $(CXXFLAGS) src/main.cpp $(NUCLEO) -o ferrocarril

# Programa de experimentos (genera los CSV de resultados/)
experimentos_bin: src/experimentos.cpp $(NUCLEO) $(CABECERAS)
	$(CXX) $(CXXFLAGS) src/experimentos.cpp $(NUCLEO) -o experimentos

# Construye data/*.graph, *.trenes y *.geojson a partir de data/raw/ (CNIG + Renfe)
# y despues deja la red solo con estaciones (quita los nudos de vias)
datos:
	$(PYTHON) scripts/preparar_red.py
	$(PYTHON) scripts/solo_estaciones.py

experimentos: experimentos_bin
	mkdir -p resultados
	./experimentos

# Las 2 graficas de la memoria a partir de los CSV
graficas:
	$(PYTHON) scripts/graficas.py

clean:
	rm -f ferrocarril experimentos
