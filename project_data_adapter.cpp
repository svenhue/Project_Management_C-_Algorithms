#include "project_data_adapter.h"

#include "entities/pruefungen.h"

#include <algorithm>  // std::max
#include <cstdio>     // std::remove, std::rename
#include <fstream>    // Dateien lesen/schreiben
#include <set>

const std::vector<std::string> TASK_FELDER    = {"title", "description", "status", "priority", "due_date", "assignee", "project_id", "depends_on"};
const std::vector<std::string> PROJECT_FELDER = {"title", "description", "status", "priority", "due_date", "assignee"};

const std::string TASKS_HEADER    = "Id,Title,Description,Status,Priotity,DueDate,Assignee,ProjectId,DependsOn";
const std::string PROJECTS_HEADER = "Id,Title,Description,Status,Priotity,DueDate,Assignee";

// Spalte der Abhängigkeiten in tasks.csv (0 = Id)
static const size_t SPALTE_DEPENDS_ON = 8;

// ---------- Dateien anlegen ----------

int ProjectDataAdapter::create_tasks_csv_file() {
    if (datei_hat_zeilen("tasks.csv")) {
        // Vorhandene Daten behalten, nur eine veraltete Kopfzeile (z.B. ohne DependsOn) aktualisieren
        std::vector<std::string> zeilen = lese_zeilen("tasks.csv");
        if (zeilen[0].rfind("Id,", 0) == 0 && zeilen[0] != TASKS_HEADER) {
            zeilen[0] = TASKS_HEADER;
            schreibe_zeilen("tasks.csv", zeilen);
        }
        return 0;
    }
    std::ofstream datei("tasks.csv");
    datei << TASKS_HEADER << "\n";
    return 0;
}

int ProjectDataAdapter::create_projects_csv_file() {
    if (datei_hat_zeilen("projects.csv")) return 0; // vorhandene Daten nicht überschreiben
    std::ofstream datei("projects.csv");
    datei << PROJECTS_HEADER << "\n";
    return 0;
}

// Spalten für Status und Priorität (in beiden Dateien gleich, 0 = Id)
static const size_t SPALTE_STATUS = 3;
static const size_t SPALTE_PRIORITAET = 4;

int ProjectDataAdapter::stelle_alte_werte_um() {
    int geaendert = 0;
    for (const auto& [dateiname, spalten] : {std::pair<std::string, size_t>{"projects.csv", 7}, {"tasks.csv", 9}}) {
        std::vector<std::string> zeilen = lese_zeilen(dateiname);
        bool datei_geaendert = false;
        for (std::string& line : zeilen) {
            std::vector<std::string> teile = split(line, ',');
            if (teile.empty() || !ist_zahl(teile[0])) continue;   // Kopfzeile / Leerzeilen
            if (teile.size() < spalten) teile.resize(spalten);

            std::string status = pruefungen::status_umstellen(teile[SPALTE_STATUS]);
            std::string prioritaet = pruefungen::prioritaet_umstellen(teile[SPALTE_PRIORITAET]);
            if (status == teile[SPALTE_STATUS] && prioritaet == teile[SPALTE_PRIORITAET]) continue;

            teile[SPALTE_STATUS] = status;
            teile[SPALTE_PRIORITAET] = prioritaet;
            line = join(teile, ',');
            datei_geaendert = true;
            geaendert++;
        }
        if (datei_geaendert) schreibe_zeilen(dateiname, zeilen);
    }
    return geaendert;
}

// ---------- Tasks ----------

int ProjectDataAdapter::write_task_to_csv_file(Task& task) {
    // Was der Konstruktor nicht prüfen kann, weil dafür gespeicherte Daten nötig sind:
    if (!project_exists(std::to_string(task.get_project_id()))) {
        throw std::string("Projekt mit ID " + std::to_string(task.get_project_id()) + " existiert nicht.");
    }
    // Ein neuer Task kann keinen Zyklus bilden, daher reicht die Prüfung auf existierende IDs (task_id = 0)
    pruefe_abhaengigkeiten(0, join_ids(task.get_depends_on()));

    task.set_id(generate_id("tasks.csv"));
    std::ofstream datei("tasks.csv", std::ios::app);
    datei << task.to_csv_line() << "\n";
    return task.get_id();
}

int ProjectDataAdapter::edit_task_in_csv_file(int id, const std::vector<std::string>& aenderungen) {
    // Geänderte Abhängigkeiten prüfen und vereinheitlichen, bevor sie geschrieben werden
    std::vector<std::string> geprueft = aenderungen;
    for (std::string& aenderung : geprueft) {
        if (aenderung.rfind("depends_on=", 0) == 0) {
            aenderung = "depends_on=" + pruefe_abhaengigkeiten(id, aenderung.substr(11));
        }
    }
    update_row_in_csv_file("tasks.csv", id, TASK_FELDER, geprueft, "Task",
                           [](const std::string& zeile) { return Task::from_csv_line(zeile).to_csv_line(); });
    return 0;
}

int ProjectDataAdapter::delete_task_from_csv_file(int id) {
    delete_row_from_csv_file("tasks.csv", id, "Task");

    // Den gelöschten Task aus den Abhängigkeiten aller anderen Tasks entfernen
    std::vector<std::string> zeilen = lese_zeilen("tasks.csv");
    int bereinigt = 0;
    for (std::string& line : zeilen) {
        std::vector<std::string> teile = split(line, ',');
        if (teile.size() <= SPALTE_DEPENDS_ON || !ist_zahl(teile[0])) continue;

        std::vector<int> deps = parse_id_liste(teile[SPALTE_DEPENDS_ON]);
        auto neu_ende = std::remove(deps.begin(), deps.end(), id);
        if (neu_ende == deps.end()) continue;
        deps.erase(neu_ende, deps.end());
        teile[SPALTE_DEPENDS_ON] = join_ids(deps);
        line = join(teile, ',');
        bereinigt++;
    }
    if (bereinigt > 0) schreibe_zeilen("tasks.csv", zeilen);
    return bereinigt;
}

// ---------- Abhängigkeiten ----------

int ProjectDataAdapter::add_task_dependency(int id, int abhaengig_von) {
    std::vector<int> deps = get_task_dependencies(id);
    if (std::find(deps.begin(), deps.end(), abhaengig_von) != deps.end()) {
        throw std::string("Task " + std::to_string(id) + " hängt bereits von Task " + std::to_string(abhaengig_von) + " ab.");
    }
    deps.push_back(abhaengig_von);
    edit_task_in_csv_file(id, {"depends_on=" + join_ids(deps)});   // prüft Existenz und Zyklen
    return 0;
}

int ProjectDataAdapter::remove_task_dependency(int id, int abhaengig_von) {
    std::vector<int> deps = get_task_dependencies(id);
    auto pos = std::find(deps.begin(), deps.end(), abhaengig_von);
    if (pos == deps.end()) {
        throw std::string("Task " + std::to_string(id) + " hängt nicht von Task " + std::to_string(abhaengig_von) + " ab.");
    }
    deps.erase(pos);
    edit_task_in_csv_file(id, {"depends_on=" + join_ids(deps)});
    return 0;
}

std::vector<int> ProjectDataAdapter::get_task_dependencies(int id) {
    std::map<int, std::vector<int>> graph = lese_abhaengigkeiten();
    if (graph.count(id) == 0) {
        throw std::string("Task mit ID " + std::to_string(id) + " nicht gefunden.");
    }
    return graph[id];
}

std::vector<int> ProjectDataAdapter::get_dependent_tasks(int id) {
    std::map<int, std::vector<int>> graph = lese_abhaengigkeiten();
    if (graph.count(id) == 0) {
        throw std::string("Task mit ID " + std::to_string(id) + " nicht gefunden.");
    }
    std::vector<int> abhaengige;
    for (const auto& [task, deps] : graph) {
        if (std::find(deps.begin(), deps.end(), id) != deps.end()) abhaengige.push_back(task);
    }
    return abhaengige;
}

std::map<int, std::vector<int>> ProjectDataAdapter::lese_abhaengigkeiten() {
    std::map<int, std::vector<int>> graph;
    for (const std::string& line : lese_zeilen("tasks.csv")) {
        std::vector<std::string> teile = split(line, ',');
        if (teile.empty() || !ist_zahl(teile[0])) continue;   // Kopfzeile / Leerzeilen
        int id = std::stoi(teile[0]);
        graph[id] = (teile.size() > SPALTE_DEPENDS_ON) ? parse_id_liste(teile[SPALTE_DEPENDS_ON]) : std::vector<int>{};
    }
    return graph;
}

// Prüft eine Abhängigkeitsliste für Task <task_id> (0 = neuer Task) und gibt sie
// sortiert und ohne Duplikate zurück, z.B. " 5;3;5" -> "3;5".
// Fehler: unbekannte Task-ID, Abhängigkeit von sich selbst, Zyklus (A -> B -> A).
std::string ProjectDataAdapter::pruefe_abhaengigkeiten(int task_id, const std::string& wert) {
    std::vector<int> ids = parse_id_liste(wert);
    std::set<int> eindeutig(ids.begin(), ids.end());
    if (eindeutig.empty()) return "";

    std::map<int, std::vector<int>> graph = lese_abhaengigkeiten();

    for (int dep : eindeutig) {
        if (dep == task_id) {
            throw std::string("Task " + std::to_string(task_id) + " kann nicht von sich selbst abhängen.");
        }
        if (graph.count(dep) == 0) {
            throw std::string("Abhängigkeit ungültig: Task mit ID " + std::to_string(dep) + " existiert nicht.");
        }
    }

    // Zyklusprüfung: Wenn task_id von einer der neuen Abhängigkeiten aus erreichbar ist,
    // würde ein Kreis entstehen (dep hängt direkt oder indirekt schon von task_id ab).
    if (task_id > 0) {
        for (int dep : eindeutig) {
            std::vector<int> stapel = {dep};
            std::set<int> besucht;
            while (!stapel.empty()) {
                int aktuell = stapel.back();
                stapel.pop_back();
                if (aktuell == task_id) {
                    throw std::string("Zirkuläre Abhängigkeit: Task " + std::to_string(dep) + " hängt bereits (direkt oder indirekt) von Task "
                                      + std::to_string(task_id) + " ab.");
                }
                if (!besucht.insert(aktuell).second) continue;
                for (int naechster : graph[aktuell]) stapel.push_back(naechster);
            }
        }
    }

    return join_ids(std::vector<int>(eindeutig.begin(), eindeutig.end()));
}

// ---------- Projekte ----------

int ProjectDataAdapter::write_project_to_csv_file(Project& project) {
    project.set_id(generate_id("projects.csv"));
    std::ofstream datei("projects.csv", std::ios::app);
    datei << project.to_csv_line() << "\n";
    return project.get_id();
}

int ProjectDataAdapter::edit_project_in_csv_file(int id, const std::vector<std::string>& aenderungen) {
    update_row_in_csv_file("projects.csv", id, PROJECT_FELDER, aenderungen, "Projekt",
                           [](const std::string& zeile) { return Project::from_csv_line(zeile).to_csv_line(); });
    return 0;
}

int ProjectDataAdapter::delete_project_from_csv_file(int id) {
    int anzahl_tasks = count_tasks_of_project(std::to_string(id));
    if (anzahl_tasks > 0) {
        throw std::string("Projekt " + std::to_string(id) + " hat noch " + std::to_string(anzahl_tasks)
                          + " Task(s). Bitte diese zuerst löschen oder einem anderen Projekt zuordnen.");
    }
    delete_row_from_csv_file("projects.csv", id, "Projekt");
    return 0;
}

bool ProjectDataAdapter::project_exists(const std::string& id) {
    for (const std::string& line : lese_zeilen("projects.csv")) {
        std::vector<std::string> teile = split(line, ',');
        if (!teile.empty() && teile[0] == id) return true;
    }
    return false;
}

ProjectWithTasks ProjectDataAdapter::get_project_with_tasks_by_id(int id) {
    std::string id_text = std::to_string(id);

    // Projekt suchen und als Klasse instanziieren
    const std::string* projekt_zeile = nullptr;
    std::vector<std::string> projekt_zeilen = lese_zeilen("projects.csv");
    for (const std::string& line : projekt_zeilen) {
        std::vector<std::string> teile = split(line, ',');
        if (!teile.empty() && teile[0] == id_text) {
            projekt_zeile = &line;
            break;
        }
    }
    if (!projekt_zeile) {
        throw std::string("Projekt mit ID " + id_text + " nicht gefunden.");
    }
    ProjectWithTasks ergebnis{Project::from_csv_line(*projekt_zeile), {}};

    // Alle Tasks dieses Projekts instanziieren
    for (const std::string& line : lese_zeilen("tasks.csv")) {
        std::vector<std::string> teile = split(line, ',');
        if (teile.size() > 7 && ist_zahl(teile[0]) && teile[7] == id_text) {
            ergebnis.tasks.push_back(Task::from_csv_line(line));
        }
    }
    return ergebnis;
}

// ---------- Private Hilfsfunktionen ----------

// true, wenn die Datei existiert und mindestens eine nicht-leere Zeile enthält.
// Fehlt die Datei oder ist sie leer, darf sie (mit Kopfzeile) neu erstellt werden.
bool ProjectDataAdapter::datei_hat_zeilen(const std::string& dateiname) {
    std::ifstream datei(dateiname);
    if (!datei.is_open()) return false;   // Datei existiert nicht
    std::string line;
    while (std::getline(datei, line)) {
        if (!line.empty()) return true;
    }
    return false;                         // Datei ist leer
}

std::vector<std::string> ProjectDataAdapter::lese_zeilen(const std::string& dateiname) {
    std::ifstream datei(dateiname);
    std::vector<std::string> zeilen;
    std::string line;
    while (std::getline(datei, line)) {
        zeilen.push_back(line);
    }
    return zeilen;
}

// Schreibt alle Zeilen in eine temporäre Datei und ersetzt dann das Original
void ProjectDataAdapter::schreibe_zeilen(const std::string& dateiname, const std::vector<std::string>& zeilen) {
    std::string temp_name = "temp_" + dateiname;
    {
        std::ofstream temp_datei(temp_name);
        for (const std::string& zeile : zeilen) {
            temp_datei << zeile << "\n";
        }
    }
    std::remove(dateiname.c_str());
    std::rename(temp_name.c_str(), dateiname.c_str());
}

// Nächste freie ID = größte vorhandene ID + 1 (bleibt auch nach dem Löschen eindeutig)
int ProjectDataAdapter::generate_id(const std::string& dateiname) {
    int max_id = 0;
    for (const std::string& line : lese_zeilen(dateiname)) {
        std::vector<std::string> teile = split(line, ',');
        if (!teile.empty() && ist_zahl(teile[0])) {
            max_id = std::max(max_id, std::stoi(teile[0]));
        }
    }
    return max_id + 1;
}

void ProjectDataAdapter::delete_row_from_csv_file(const std::string& dateiname, int id, const std::string& name) {
    std::vector<std::string> zeilen = lese_zeilen(dateiname);
    std::vector<std::string> neue_zeilen;
    bool found = false;

    for (const std::string& line : zeilen) {
        std::vector<std::string> teile = split(line, ',');
        if (!teile.empty() && teile[0] == std::to_string(id)) {
            found = true;
        } else {
            neue_zeilen.push_back(line);
        }
    }

    if (!found) {
        throw std::string(name + " mit ID " + std::to_string(id) + " nicht gefunden.");
    }
    schreibe_zeilen(dateiname, neue_zeilen);
}

void ProjectDataAdapter::update_row_in_csv_file(const std::string& dateiname, int id, const std::vector<std::string>& felder,
                                                const std::vector<std::string>& aenderungen, const std::string& name,
                                                const std::function<std::string(const std::string&)>& validiere) {
    if (aenderungen.empty()) {
        throw std::string("Keine Änderungen angegeben. Format: feld=wert (Felder: " + join(felder, ',') + ")");
    }

    // Änderungen zuerst prüfen: (Spaltenindex, neuer Wert)
    std::vector<std::pair<size_t, std::string>> neue_werte;
    for (const std::string& aenderung : aenderungen) {
        size_t pos = aenderung.find('=');
        if (pos == std::string::npos) {
            throw std::string("Ungültige Änderung '" + aenderung + "'. Format: feld=wert");
        }
        std::string feld = aenderung.substr(0, pos);
        std::string wert = aenderung.substr(pos + 1);

        if (wert.find(',') != std::string::npos) {
            throw std::string("Werte dürfen keine Kommas enthalten: '" + wert + "'");
        }

        size_t spalte = 0;
        for (size_t i = 0; i < felder.size(); i++) {
            if (felder[i] == feld) spalte = i + 1;   // +1, weil Spalte 0 die Id ist
        }
        if (spalte == 0) {
            throw std::string("Unbekanntes Feld '" + feld + "'. Erlaubt: " + join(felder, ','));
        }
        neue_werte.push_back({spalte, wert});
    }

    // Zeile suchen und ändern
    std::vector<std::string> zeilen = lese_zeilen(dateiname);
    bool found = false;
    for (std::string& line : zeilen) {
        std::vector<std::string> teile = split(line, ',');
        if (teile.empty() || teile[0] != std::to_string(id)) continue;

        teile.resize(felder.size() + 1);  // leere Felder am Zeilenende auffüllen
        for (const auto& [spalte, wert] : neue_werte) {
            teile[spalte] = wert;
        }
        line = join(teile, ',');
        line = validiere(line);   // gleiche Regeln wie beim Anlegen (Konstruktor der Entity), Werte vereinheitlicht
        found = true;
    }

    if (!found) {
        throw std::string(name + " mit ID " + std::to_string(id) + " nicht gefunden.");
    }
    schreibe_zeilen(dateiname, zeilen);
}

int ProjectDataAdapter::count_tasks_of_project(const std::string& project_id) {
    int anzahl = 0;
    for (const std::string& line : lese_zeilen("tasks.csv")) {
        std::vector<std::string> teile = split(line, ',');
        if (teile.size() > 7 && ist_zahl(teile[0]) && teile[7] == project_id) anzahl++;
    }
    return anzahl;
}
