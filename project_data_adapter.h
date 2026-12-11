#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "entities/project.h"
#include "entities/task.h"
#include "utils.h"

// Feldnamen für edit_task / edit_project, in der Reihenfolge der CSV-Spalten (ohne Id)
extern const std::vector<std::string> TASK_FELDER;
extern const std::vector<std::string> PROJECT_FELDER;

// Kopfzeilen der CSV-Dateien
extern const std::string TASKS_HEADER;
extern const std::string PROJECTS_HEADER;

// Rückgabe von get_project_with_tasks_by_id
struct ProjectWithTasks {
    Project project;
    std::vector<Task> tasks;
};

// ---------- Datenzugriff auf tasks.csv und projects.csv ----------

class ProjectDataAdapter {

    public:
    int create_tasks_csv_file();
    int create_projects_csv_file();

    // Stellt Status und Priorität alter Zeilen auf die festen Werte um
    // (z.B. 0/1/2 -> offen/in_arbeit/erledigt bzw. niedrig/normal/hoch).
    // Gibt zurück, wie viele Zeilen geändert wurden.
    int stelle_alte_werte_um();

    // Tasks
    // Speichert einen neuen Task, setzt dessen ID und gibt sie zurück.
    // Prüft zusätzlich, ob das Projekt und alle Abhängigkeiten existieren.
    int write_task_to_csv_file(Task& task);
    // aenderungen: Liste von "feld=wert", z.B. {"status=done", "assignee=Max", "depends_on=3;5"}
    int edit_task_in_csv_file(int id, const std::vector<std::string>& aenderungen);
    // Gibt zurück, bei wie vielen anderen Tasks der gelöschte Task als Abhängigkeit entfernt wurde
    int delete_task_from_csv_file(int id);

    // Abhängigkeiten zwischen Tasks
    int add_task_dependency(int id, int abhaengig_von);
    int remove_task_dependency(int id, int abhaengig_von);
    std::vector<int> get_task_dependencies(int id);          // von welchen Tasks hängt <id> ab?
    std::vector<int> get_dependent_tasks(int id);            // welche Tasks hängen von <id> ab?

    // Projekte
    // Speichert ein neues Projekt, setzt dessen ID und gibt sie zurück.
    int write_project_to_csv_file(Project& project);
    // aenderungen: Liste von "feld=wert", z.B. {"status=done", "title=Neu"}
    int edit_project_in_csv_file(int id, const std::vector<std::string>& aenderungen);
    int delete_project_from_csv_file(int id);
    bool project_exists(const std::string& id);

    // Liest ein Projekt und alle zugehörigen Tasks (in der Reihenfolge aus tasks.csv).
    // Wirft einen std::string, wenn es das Projekt nicht gibt.
    ProjectWithTasks get_project_with_tasks_by_id(int id);

    private:
    bool datei_hat_zeilen(const std::string& dateiname);
    std::vector<std::string> lese_zeilen(const std::string& dateiname);
    void schreibe_zeilen(const std::string& dateiname, const std::vector<std::string>& zeilen);
    int generate_id(const std::string& dateiname);
    void delete_row_from_csv_file(const std::string& dateiname, int id, const std::string& name);
    // validiere: bekommt die geänderte CSV-Zeile, wirft wenn sie ungültig ist und gibt sie vereinheitlicht zurück
    void update_row_in_csv_file(const std::string& dateiname, int id, const std::vector<std::string>& felder,
                                const std::vector<std::string>& aenderungen, const std::string& name,
                                const std::function<std::string(const std::string&)>& validiere);
    int count_tasks_of_project(const std::string& project_id);

    // Abhängigkeiten
    std::map<int, std::vector<int>> lese_abhaengigkeiten();   // Task-ID -> IDs, von denen er abhängt
    std::string pruefe_abhaengigkeiten(int task_id, const std::string& wert);
};
