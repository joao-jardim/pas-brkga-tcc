CXX = clang++
CXXFLAGS = -std=c++17 -O3 -Wall -Wextra -Iinclude
SRC_DIR = src
INC_DIR = include
BUILD_DIR = build
BIN_DIR = bin

SRCS = $(wildcard $(SRC_DIR)/*.cpp) \
       $(wildcard $(SRC_DIR)/problem/*.cpp) \
       $(wildcard $(SRC_DIR)/decoder/*.cpp) \
       $(wildcard $(SRC_DIR)/localsearch/*.cpp)

OBJS = $(patsubst $(SRC_DIR)/%.cpp, $(BUILD_DIR)/%.o, $(SRCS))
TARGET = $(BIN_DIR)/pas_solver

all: $(TARGET)

$(TARGET): $(OBJS) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $@

$(BUILD_DIR)/%.o: $(SRC_DIR)/%.cpp | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

clean:
	rm -rf $(BUILD_DIR) $(BIN_DIR)

run: all
	./$(TARGET)
	python3 export_matriz.py

run-full: all
	./$(TARGET) Instancias/instance.json

.PHONY: all clean run run-full

# Ferramenta para avaliar uma alocação pronta (ex.: a alocação manual) com a mesma função de custo
avaliar: $(filter-out $(BUILD_DIR)/main.o, $(OBJS)) | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) tools/avaliar_alocacao.cpp $^ -o $(BIN_DIR)/avaliar_alocacao

.PHONY: avaliar
