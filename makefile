CXX := g++
CPPFLAGS := -D_WIN32_WINNT=0x0601
CXXFLAGS := -std=c++17 -Wall -Wextra
LDLIBS := -ladvapi32 -ldxgi -luser32 -lsetupapi -lpdh
TARGET := core-check.exe
SOURCE := src/main.cpp $(wildcard src/scanning/*.cpp)
HEADERS := $(wildcard src/scanning/*.h)

.PHONY: all run

all: $(TARGET)

$(TARGET): $(SOURCE) $(HEADERS) makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCE) -o $(TARGET) $(LDLIBS)

run: $(TARGET)
	.\$(TARGET)

.PHONY: ui
ui: core-check-ui.exe

core-check-ui.exe: src/UI/main.cpp $(wildcard src/scanning/*.cpp) $(HEADERS) makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -mwindows $(filter %.cpp,$^) -o $@ $(LDLIBS) -lgdi32
