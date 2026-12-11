# Bauen:      make
# Starten:    make run      (oder ./main)
# Aufräumen:  make clean

CXX      = clang++
CXXFLAGS = -std=c++20 -Wall -Wextra
LDLIBS   = -lcurl

QUELLEN  = main.cpp utils.cpp project_data_adapter.cpp seed-data.cpp \
           entities/pruefungen.cpp entities/project.cpp entities/task.cpp \
           algorithms/topological_sort.cpp
HEADER   = utils.h project_data_adapter.h seed-data.h \
           entities/pruefungen.h entities/project.h entities/task.h \
           algorithms/topological_sort.h

main: $(QUELLEN) $(HEADER)
	$(CXX) $(CXXFLAGS) $(QUELLEN) -o main $(LDLIBS)

run: main
	./main

clean:
	rm -f main

.PHONY: run clean
