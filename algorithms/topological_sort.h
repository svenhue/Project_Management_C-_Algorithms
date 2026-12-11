#pragma once

#include <list>
#include <map>
#include <string>
#include <vector>

#include "../entities/project.h"
#include "../entities/task.h"

// Topologische Sortierung der Tasks eines Projekts per Tiefensuche (DFS):
// Bevor eine Aufgabe in das Ergebnis kommt, werden rekursiv alle ihre
// Vorgänger (depends_on) eingefügt. Jede Aufgabe steht also hinter allen
// Aufgaben, von denen sie abhängt.
//
// Beispiel: C hängt von A und B ab, B hängt von A ab  ->  A, B, C
class TopologicalSort {

    public:
    // Gibt die IDs der Tasks in einer gültigen Bearbeitungsreihenfolge zurück.
    // - Abhängigkeiten auf Tasks außerhalb des Projekts werden ignoriert.
    // - Wirft einen std::string, wenn die Abhängigkeiten einen Kreis bilden
    //   oder ein Task nicht zum Projekt gehört.
    static std::list<int> run(const Project& project, const std::list<Task>& tasks);

    private:
    // Zustand jedes Tasks während der Tiefensuche
    enum Zustand { UNBESUCHT, IN_BEARBEITUNG, FERTIG };

    // Fügt erst alle Vorgänger von <task> (rekursiv) und dann <task> selbst in <result> ein
    static void add_dependencies(std::list<int>& result, const std::list<Task>& tasks, const Task& task,
                                 std::map<int, Zustand>& zustand, std::vector<int>& pfad);

    // Sucht einen Task des Projekts anhand seiner ID (nullptr, wenn er nicht dazugehört)
    static const Task* finde_task(const std::list<Task>& tasks, int id);
};
