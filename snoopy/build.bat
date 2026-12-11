@echo off
gcc -std=c99 -Wall -O2 -Isrc -Isrc\core -Isrc\ui -Isrc\plat src\main.c src\core\*.c src\ui\*.c src\plat\*.c -o snoopy.exe -lws2_32 && echo built snoopy.exe
