CXX = g++
# Same as bunmei: -O3, -w (no warnings) and -fpermissive.  GLM headers as in keigaiwakusei; GLFW from Homebrew; OpenGL core from the macOS framework (no GLEW).
# GLUT is linked only for its stroke font data (font/DrawFonts.cpp reads glutStrokeRoman; no GLUT call is made).
# Sound as in bunmei: STK headers from ../stk/include, libstk installed in /usr/local/lib, CoreAudio.
CXXFLAGS = -O3 -std=c++17 -w -Wall -fpermissive -MMD -MP -I/Users/rramele/work/glm/ -I/opt/homebrew/include -Isrc -I../stk/include -I../boost
LDFLAGS = -L/opt/homebrew/lib -lglfw -framework OpenGL -framework GLUT -framework Cocoa -framework IOKit -lstk -lpthread -framework CoreAudio -framework CoreMIDI -framework CoreFoundation
TARGET = bunmei

# Three builds, as in bunmei:
#   make                      the game:       engine + graphics/sound + gamekernel.cpp + bunmei.cpp
#   make testcase TC=001      one testcase:   engine + graphics/sound + bunmei.cpp + tests/tester.cpp + tests/testcase_TC.cpp
#   make simulate             headless:       engine + gamekernel.cpp + simulate.cpp (no OpenGL, GLFW or STK)
# SCS is the engine: it must never include graphics or sound, or the simulator stops linking.
SCS = src/mapgen.cpp src/engine.cpp src/City.cpp $(shell ls src/buildings/*.cpp) src/dee.cpp src/technologies.cpp src/savegame.cpp src/mapio.cpp src/md5.cpp src/commandorder.cpp src/messages.cpp src/diplomacy.cpp src/government.cpp src/governmentrules.cpp src/religion.cpp src/automation.cpp src/faturita.cpp src/opus5_5.cpp src/tiles.cpp src/commandline.cpp src/profiling.cpp src/math/yamathutil.cpp src/math/vec3f.cpp $(shell ls src/units/*.cpp)
GFX = src/maprenderer.cpp src/cityscreenui.cpp src/commerceui.cpp src/marketui.cpp src/infoui.cpp src/tileinfoui.cpp src/improvements.cpp src/usercontrols.cpp src/hud.cpp src/dialog.cpp src/font/DrawFonts.cpp src/intro.cpp src/shaderutils.cpp src/openglutils.cpp src/sounds/soundtexture.cpp src/sounds/sounds.cpp

SRC = $(SCS) $(GFX) src/gamekernel.cpp src/bunmei.cpp
OBJ = $(SRC:.cpp=.o)

TCSRCS = $(SCS) $(GFX) src/bunmei.cpp src/tests/tester.cpp src/tests/testcase.cpp src/tests/testcase_$(TC).cpp
TCOBJS = $(TCSRCS:.cpp=.o)

SSM = $(SCS) src/gamekernel.cpp src/simulate.cpp
OSSM = $(SSM:.cpp=.o)

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) -o $(TARGET) $(OBJ) $(LDFLAGS)

# @NOTE: As in bunmei, touch the testcase .cpp when only TC= changes, or make may relink a stale binary.
testcase: $(TCOBJS)
	@echo "Building test cases"
	$(CXX) -o $@ $^ $(LDFLAGS)

simulate: $(OSSM)
	@echo "Building simulation"
	$(CXX) -o $@ $^

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

DEPS = $(OBJ:.o=.d) $(TCOBJS:.o=.d) $(OSSM:.o=.d)
-include $(DEPS)

# Same as bunmei's clean.  @NOTE: Also removes the simulator's objects (bunmei's misses simulate.o)
#   and empties tmp/ (disposable by convention).  Mira never runs it (no rm): faturita does.
clean:
	rm -f $(TARGET)
	rm -f $(OBJ)
	rm -f $(TCOBJS)
	rm -f $(OSSM)
	rm -f testcase
	rm -f simulate
	rm -f $(DEPS)
	rm -f src/tests/testcase_*.d src/tests/testcase_*.o
	rm -fr tmp/*
