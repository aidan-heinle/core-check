CXX := g++
CPPFLAGS := -D_WIN32_WINNT=0x0601
CXXFLAGS := -std=c++17 -Wall -Wextra
LDLIBS := -ladvapi32 -ldxgi
TARGET := core-check.exe
SOURCE := src/main.cpp src/HardwareScanner.cpp src/HardwareWriter.cpp

.PHONY: all run

all: $(TARGET)

$(TARGET): $(SOURCE) src/HardwareScanner.h src/HardwareWriter.h makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCE) -o $(TARGET) $(LDLIBS)

run: $(TARGET)
	.\$(TARGET)
