# ALONE IN THE HOUSE
# Build with MinGW-w64 (e.g. MSYS2):  make

CXX      = g++
WINDRES  = windres
CXXFLAGS = -std=c++11 -O2 -fno-exceptions -fno-rtti -Wall -Wno-unused-function -Isrc
LDFLAGS  = -mwindows -static -static-libgcc -static-libstdc++ -s
LIBS     = -lgdi32 -lwinmm

SRC = src/e32std.cpp src/f32file.cpp src/image.cpp src/render.cpp src/level.cpp \
      src/audio.cpp src/script.cpp src/game.cpp src/main.cpp src/platform_win32.cpp
HDR = $(wildcard src/*.h)

AloneInTheHouse.exe: $(SRC) $(HDR) res/aith.rc res/aith.ico
	$(WINDRES) res/aith.rc -O coff -o aith_res.o
	$(CXX) $(CXXFLAGS) $(SRC) aith_res.o -o $@ $(LDFLAGS) $(LIBS)
	rm -f aith_res.o

clean:
	rm -f AloneInTheHouse.exe aith_res.o

.PHONY: clean
