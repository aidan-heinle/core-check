CXX := g++
CPPFLAGS := -D_WIN32_WINNT=0x0601
CXXFLAGS := -std=c++17 -Wall -Wextra
LDLIBS := -ladvapi32 -ldxgi -luser32 -lsetupapi -lpdh
TARGET := core-check.exe
SOURCE := src/main.cpp src/HardwareScanner.cpp src/HardwareWriter.cpp src/RamScanner.cpp src/MonitorScanner.cpp src/DiskScanner.cpp

.PHONY: all run

all: $(TARGET)

$(TARGET): $(SOURCE) src/HardwareScanner.h src/HardwareWriter.h src/RamScanner.h src/MonitorScanner.h src/DiskScanner.h makefile
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(SOURCE) -o $(TARGET) $(LDLIBS)

run: $(TARGET)
	.\$(TARGET)
