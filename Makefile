CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean test

all: voboghure

voboghure: main.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c map.h save.h runes.h
	$(CC) $(CFLAGS) -o $@ main.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c

test: tests/test_ulto tests/test_save tests/test_exploration
	./tests/test_ulto
	./tests/test_save
	./tests/test_exploration

tests/test_ulto: tests/test_ulto.c main.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c map.h save.h runes.h
	$(CC) $(CFLAGS) -o $@ tests/test_ulto.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c

tests/test_save: tests/test_save.c map.c save.c map.h save.h
	$(CC) $(CFLAGS) -o $@ tests/test_save.c map.c save.c

tests/test_exploration: tests/test_exploration.c main.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c map.h save.h runes.h
	$(CC) $(CFLAGS) -o $@ tests/test_exploration.c map.c save.c runes.c rune_mirror.c rune_echo.c rune_tide.c rune_weigh.c

clean:
	rm -f voboghure tests/test_ulto tests/test_save tests/test_exploration
