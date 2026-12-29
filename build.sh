#!/bin/sh
# Needs MinGW-w64 (x86_64-w64-mingw32-g++).
x86_64-w64-mingw32-g++ -std=c++17 -O2 -Wall -shared -static -s -o GTAVEnhanced.CutsceneFix.asi src/dllmain.cpp
