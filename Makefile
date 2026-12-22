CXXFLAGS ?= -O3
CXXFLAGS += -std=c++17 -Wall -Wextra
CPPFLAGS += -Iinclude -MMD -MP

SOLVER := bin/pas_solver
OBJECTS := $(patsubst src/%.cpp,build/%.o,$(wildcard src/*.cpp src/*/*.cpp))

.PHONY: all run clean

all: $(SOLVER)

$(SOLVER): $(OBJECTS)
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) $^ -o $@

build/%.o: src/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

# Resolve a instância padrão e gera a grade em HTML.
run: all
	./$(SOLVER)
	python3 scripts/grade.py html saida/grade_horarios.csv

clean:
	rm -rf build bin

-include $(OBJECTS:.o=.d)
