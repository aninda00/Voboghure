CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean

all: pothik

pothik: main.c map.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c map.h runes.h
	$(CC) $(CFLAGS) -o $@ main.c map.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c

clean:
	rm -f pothik
