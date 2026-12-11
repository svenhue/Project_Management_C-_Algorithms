#include "topological_sort.h"

std::list<int> TopologicalSort::run(const Project& project, const std::list<Task>& tasks) {
    std::list<int> result;

    // Alle Tasks starten als UNBESUCHT; dabei prüfen, dass sie zum Projekt gehören
    std::map<int, Zustand> zustand;
    for (const Task& task : tasks) {
        if (task.get_project_id() != project.get_id()) {
            throw std::string("Task " + std::to_string(task.get_id()) + " gehört nicht zu Projekt "
                              + std::to_string(project.get_id()) + ".");
        }
        zustand[task.get_id()] = UNBESUCHT;
    }

    // Von jedem noch nicht besuchten Task aus die Tiefensuche starten.
    // Tasks, die schon als Vorgänger eines anderen eingefügt wurden, werden übersprungen.
    for (const Task& task : tasks) {
        if (zustand[task.get_id()] == UNBESUCHT) {
            std::vector<int> pfad;
            add_dependencies(result, tasks, task, zustand, pfad);
        }
    }
    return result;
}

void TopologicalSort::add_dependencies(std::list<int>& result, const std::list<Task>& tasks, const Task& task,
                                       std::map<int, Zustand>& zustand, std::vector<int>& pfad) {
    int id = task.get_id();

    if (zustand[id] == FERTIG) return;   // schon im Ergebnis -> nicht doppelt einfügen

    if (zustand[id] == IN_BEARBEITUNG) {
        // Wir sind wieder bei einem Task gelandet, dessen Vorgänger gerade noch abgearbeitet werden:
        // Die Abhängigkeiten bilden einen Kreis. Den Kreis aus dem aktuellen Pfad heraussuchen.
        std::string kreis;
        bool im_kreis = false;
        for (int p : pfad) {
            if (p == id) im_kreis = true;
            if (im_kreis) kreis += std::to_string(p) + " -> ";
        }
        throw std::string("Keine Reihenfolge möglich: Die Abhängigkeiten bilden einen Kreis (" + kreis + std::to_string(id) + ").");
    }

    zustand[id] = IN_BEARBEITUNG;
    pfad.push_back(id);

    // Erst alle Vorgänger einfügen ...
    for (int dependency : task.get_depends_on()) {
        const Task* vorgaenger = finde_task(tasks, dependency);
        if (vorgaenger) {   // Vorgänger aus anderen Projekten werden ignoriert
            add_dependencies(result, tasks, *vorgaenger, zustand, pfad);
        }
    }

    // ... dann den Task selbst
    pfad.pop_back();
    zustand[id] = FERTIG;
    result.push_back(id);
}

const Task* TopologicalSort::finde_task(const std::list<Task>& tasks, int id) {
    for (const Task& t : tasks) {
        if (t.get_id() == id) return &t;
    }
    return nullptr;
}
