all: build run

build:
	g++ src/main.cpp src/glad.c -Iinclude -lglfw -o raybox

run:
	./raybox
