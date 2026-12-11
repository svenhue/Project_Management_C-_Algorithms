#include "project.h"

#include "pruefungen.h"
#include "../utils.h"

Project::Project(const std::string& title, const std::string& description, const std::string& status,
                 const std::string& priority, const std::string& due_date, const std::string& assignee, int id)
    : id(0),
      title(pruefungen::pflichtfeld("title", title)),
      description(pruefungen::optionalfeld("description", description)),
      status(pruefungen::status(status, "offen")),
      priority(pruefungen::prioritaet(priority)),
      due_date(pruefungen::datum("due_date", due_date)),
      assignee(pruefungen::optionalfeld("assignee", assignee)) {
    if (id < 0) throw std::string("Ungültige Projekt-ID: " + std::to_string(id));
    this->id = id;
}

Project Project::from_csv_line(const std::string& zeile) {
    std::vector<std::string> teile = split(zeile, ',');
    teile.resize(7);   // leere Felder am Zeilenende auffüllen
    return Project(teile[1], teile[2], teile[3], teile[4], teile[5], teile[6], parse_id(teile[0]));
}

std::string Project::to_csv_line() const {
    return join({std::to_string(id), title, description, status, priority, due_date, assignee}, ',');
}

void Project::set_id(int neue_id) {
    if (neue_id <= 0) throw std::string("Ungültige Projekt-ID: " + std::to_string(neue_id));
    id = neue_id;
}
