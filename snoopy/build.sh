#!/bin/sh
gcc -std=c99 -Wall -Wextra -pedantic -O2 -Isrc -Isrc/core -Isrc/ui -Isrc/plat \
    src/main.c src/core/*.c src/ui/*.c src/plat/*.c -o snoopy -lm && echo "built ./snoopy"
