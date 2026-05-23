# Makefile — Newton Parallel (MacBook M1)
# Prasyarat OpenMP: brew install libomp

CXX      ?= clang++
TARGET   := newton_parallel
SRC      := newton_parallel.cpp

HOMEBREW_PREFIX := $(shell brew --prefix 2>/dev/null || echo /opt/homebrew)
LIBOMP_PREFIX   := $(shell brew --prefix libomp 2>/dev/null || echo $(HOMEBREW_PREFIX)/opt/libomp)

CXXFLAGS := -std=c++17 -O3 -Wall -Wextra -Xpreprocessor -fopenmp
LDFLAGS  := -L$(LIBOMP_PREFIX)/lib -lomp
INCLUDES := -I$(LIBOMP_PREFIX)/include

.PHONY: all clean run plot venv

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SRC) $(LDFLAGS) -o $(TARGET)

run: $(TARGET)
	./$(TARGET)

venv:
	python3 -m venv .venv
	.venv/bin/pip install matplotlib

plot:
	@test -d .venv || $(MAKE) venv
	.venv/bin/python plot_benchmark.py

clean:
	rm -f $(TARGET) hasil_benchmark.csv output_polinom_newton.txt
	rm -f grafik_waktu.png grafik_speedup.png grafik_efisiensi.png grafik_komparasi.png
