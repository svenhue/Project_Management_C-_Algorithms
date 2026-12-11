#include "task.h"

#include <algorithm>

#include "pruefungen.h"
#include "../utils.h"

Task::Task(const std::string& title, const std::string& description, const std::string& status, int project_id,
           const std::string& priority, const std::string& due_date, const std::string& assignee,
           const std::vector<int>& depends_on, int id)
    : id(0),
      title(pruefungen::pflichtfeld("title", title)),
      description(pruefungen::pflichtfeld("description", description)),
      status(pruefungen::status(status, "")),   // Pflichtfeld
      priority(pruefungen::prioritaet(priority)),
      due_date(pruefungen::datum("due_date", due_date)),
      assignee(pruefungen::optionalfeld("assignee", assignee)),
      project_id(project_id),
      depends_on(depends_on) {
    if (project_id <= 0) {
        throw std::string("Pflichtfeld 'project_id' fehlt oder ist ungültig.");
    }
    if (id < 0) throw std::string("Ungültige Task-ID: " + std::to_string(id));
    this->id = id;

    // Abhängigkeiten vereinheitlichen: sortiert und ohne Duplikate
    std::sort(this->depends_on.begin(), this->depends_on.end());
    this->depends_on.erase(std::unique(this->depends_on.begin(), this->depends_on.end()), this->depends_on.end());
    pruefe_abhaengigkeiten();
}

void Task::pruefe_abhaengigkeiten() const {
    for (int dep : depends_on) {
        if (dep <= 0) throw std::string("Ungültige Abhängigkeit: " + std::to_string(dep));
        if (id > 0 && dep == id) {
            throw std::string("Task " + std::to_string(id) + " kann nicht von sich selbst abhängen.");
        }
    }
}

Task Task::from_csv_line(const std::string& zeile) {
    std::vector<std::string> teile = split(zeile, ',');
    teile.resize(9);   // leere Felder am Zeilenende auffüllen
    if (!ist_zahl(teile[7])) {
        throw std::string("Task " + teile[0] + " hat keine gültige Projekt-ID.");
    }
    return Task(teile[1], teile[2], teile[3], std::stoi(teile[7]), teile[4], teile[5], teile[6],
                parse_id_liste(teile[8]), parse_id(teile[0]));
}

std::string Task::to_csv_line() const {
    return join({std::to_string(id), title, description, status, priority, due_date, assignee,
                 std::to_string(project_id), join_ids(depends_on)}, ',');
}

void Task::set_id(int neue_id) {
    if (neue_id <= 0) throw std::string("Ungültige Task-ID: " + std::to_string(neue_id));
    id = neue_id;
    pruefe_abhaengigkeiten();
}
