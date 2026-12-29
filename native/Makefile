# After Ash native — plain g++ (no cmake on this box). C++20, GLES3.
# Per-TU object caching + -MMD -MP header deps; safe with make -j$(nproc).
CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc
LDFLAGS  ?= -lEGL -lGLESv2 -lm -lpthread

SRCS := \
  src/platform/headless_gl.cpp \
  src/assets/procedural_textures.cpp \
  src/render/geometry.cpp \
  src/render/renderer.cpp \
  src/render/foliage.cpp \
  src/render/gtao.cpp \
  src/render/ibl.cpp \
  src/render/postfx.cpp \
  src/scene/fractal_tree.cpp \
  src/scene/environment.cpp \
  src/scene/ridge.cpp \
  src/scene/footprints.cpp \
  src/scene/snowmask.cpp \
  src/scene/figure.cpp \
  src/game/world.cpp \
  src/main.cpp

TARGET := afterash

OBJDIR := obj
OBJS   := $(patsubst src/%.cpp,$(OBJDIR)/%.o,$(SRCS))
DEPS   := $(OBJS:.o=.d)

.PHONY: all clean shot

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

$(OBJDIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -MF $(@:.o=.d) -c $< -o $@

shot: $(TARGET)
	mkdir -p ../shots-out
	./$(TARGET) shot ../shots-out/shot.png 6 768 432

clean:
	rm -f $(TARGET)
	rm -rf $(OBJDIR)

-include $(DEPS)
