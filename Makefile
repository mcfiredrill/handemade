CC = clang
CFLAGS = $(SDL_CFLAGS)

SDL_CFLAGS = $(shell sdl2-config --cflags)
# LIBS = $(shell sdl2-config --libs) -lX11
LIBS = $(shell sdl2-config --libs) -lm

all: handemade

handemade: main.o
	$(CC) -o $@ $^ ${LIBS}

main.o: src/main.c
	$(CC) $(CFLAGS) -c $< -o $@

.PHONY: all clean

clean:
	@echo "clean ..."
	@rm -f *.o handemade
