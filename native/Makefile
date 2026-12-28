# After Ash native — plain g++ (no cmake on this box). C++20, GLES3.
CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc
LDFLAGS  ?= -lEGL -lGLESv2 -lm -lpthread

SRCS := \
  src/platform/headless_gl.cpp \
  src/assets/procedural_textures.cpp \
  src/render/geometry.cpp \
  src/render/renderer.cpp \
  src/scene/environment.cpp \
  src/scene/ridge.cpp \
  src/scene/footprints.cpp \
  src/scene/snowmask.cpp \
  src/scene/figure.cpp \
  src/game/world.cpp \
  src/main.cpp

TARGET := afterash

.PHONY: all clean shot

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CXX) $(CXXFLAGS) $(SRCS) -o $@ $(LDFLAGS)

shot: $(TARGET)
	mkdir -p ../shots-out
	./$(TARGET) shot ../shots-out/shot.png 6 360 720

clean:
	rm -f $(TARGET)
