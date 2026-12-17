# DoCashh - compilacion
#   make            -> version de PC para pruebas (build/docashh_pc)
#   make consola    -> binario aarch64 para la R36S (build/consola/docashh)
#   make demo       -> datos de demostracion (build/demo)
#   make capturas   -> regenera docs/capturas con el arnes de pruebas
#   make paquete    -> build/DoCashh.zip listo para copiar a /roms/ports
#   make tema       -> tema DoCashh para EmulationStation (build/tema/DoCashh)

CC      ?= cc
CFLAGS  ?= -O2 -Wall -Wno-unused-function -Wno-unused-variable -Wno-format-truncation -Wno-misleading-indentation -Wno-restrict
SDL_CF  := $(shell sdl2-config --cflags)
SDL_LD  := $(shell sdl2-config --libs) -lSDL2_image -lSDL2_ttf -lSDL2_mixer
LIBS    := -ldl -lm -lpthread

.PHONY: all pc consola demo capturas paquete tema arranque clean

all: pc

pc: build/docashh_pc

build/docashh_pc: src/docashh.c src/dr_mp3.h
	@mkdir -p build
	$(CC) $(CFLAGS) $(SDL_CF) -Isrc -o $@ src/docashh.c $(SDL_LD) $(LIBS)
	@ln -sfn ../assets build/assets

consola:
	./herramientas/compilar_aarch64.sh

demo:
	python3 pruebas/crear_demo.py build/demo

capturas: pc demo
	./pruebas/capturas.sh

tema:
	python3 herramientas/generar_tema_es.py

arranque: pc
	./herramientas/generar_arranque.sh

paquete: consola tema
	./herramientas/empaquetar.sh

clean:
	rm -rf build
