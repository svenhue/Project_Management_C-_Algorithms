#include <cstdlib>    // std::getenv, exit
#include <iostream>
#include <string>
#include <vector>

#include "project_data_adapter.h"   // Datenzugriff (tasks.csv / projects.csv)
#include "seed-data.h"              // Testdaten per LLM erzeugen
#include "algorithms/topological_sort.h"   // Bearbeitungsreihenfolge der Tasks

class ProjectManager: public ProjectDataAdapter {


    public:
        ProjectManager() {
            create_tasks_csv_file();
            create_projects_csv_file();

            int umgestellt = stelle_alte_werte_um();
            if (umgestellt > 0) {
                std::cout << umgestellt << " Zeile(n) auf die festen Werte für Status/Priorität umgestellt." << std::endl;
            }
        }

    public:
        std::string call_command(std::string command, std::vector<std::string> args) {

            try {
                if (command == "add_task") {
                    // add_task <title> <description> <status> <project_id> [priority] [due_date] [assignee] [depends_on]
                    // Fehlende Argumente werden leer übergeben: Ob Pflichtfelder fehlen, prüft der Konstruktor von Task.
                    auto arg = [&args](size_t i) { return (args.size() > i && args[i] != "-") ? args[i] : std::string(); };   // "-" = leer lassen

                    int project_id = arg(3).empty() ? 0 : parse_id(arg(3));
                    Task task(arg(0), arg(1), arg(2), project_id, arg(4), arg(5), arg(6), parse_id_liste(arg(7)));

                    int id = this->write_task_to_csv_file(task);
                    return "Task hinzugefügt: " + task.get_title() + " (ID " + std::to_string(id) + ")";
                }else if (command == "edit_task") {
                    // edit_task <id> feld=wert [feld=wert ...]
                    if (args.size() < 2) {
                        throw std::string("Zu wenige Argumente für den Befehl 'edit_task'. Erwartet: id feld=wert [feld=wert ...]");
                    }
                    int id = parse_id(args[0]);
                    std::vector<std::string> aenderungen(args.begin() + 1, args.end());

                    // Beim Verschieben in ein anderes Projekt prüfen, ob es existiert
                    for (const std::string& aenderung : aenderungen) {
                        if (aenderung.rfind("project_id=", 0) == 0) {
                            std::string neue_projekt_id = aenderung.substr(11);
                            if (!project_exists(neue_projekt_id)) {
                                throw std::string("Projekt mit ID " + neue_projekt_id + " existiert nicht.");
                            }
                        }
                    }

                    this->edit_task_in_csv_file(id, aenderungen);
                    return "Task bearbeitet: " + std::to_string(id);
                }else if (command == "delete_task") {
                    if (args.size() < 1) {
                        throw std::string("Zu wenige Argumente für den Befehl 'delete_task'. Erwartet: id");
                    }
                    int id = parse_id(args[0]);
                    int bereinigt = this->delete_task_from_csv_file(id);
                    std::string meldung = "Task gelöscht: " + std::to_string(id);
                    if (bereinigt > 0) {
                        meldung += " (als Abhängigkeit bei " + std::to_string(bereinigt) + " anderen Task(s) entfernt)";
                    }
                    return meldung;
                }else if (command == "add_dependency" || command == "remove_dependency") {
                    // add_dependency <task_id> <abhaengig_von_id>    -> Task <task_id> hängt von <abhaengig_von_id> ab
                    // remove_dependency <task_id> <abhaengig_von_id>
                    if (args.size() < 2) {
                        throw std::string("Zu wenige Argumente für den Befehl '" + command + "'. Erwartet: task_id abhaengig_von_id");
                    }
                    int id = parse_id(args[0]);
                    int abhaengig_von = parse_id(args[1]);
                    if (command == "add_dependency") {
                        this->add_task_dependency(id, abhaengig_von);
                        return "Task " + std::to_string(id) + " hängt jetzt von Task " + std::to_string(abhaengig_von) + " ab.";
                    }
                    this->remove_task_dependency(id, abhaengig_von);
                    return "Abhängigkeit entfernt: Task " + std::to_string(id) + " hängt nicht mehr von Task " + std::to_string(abhaengig_von) + " ab.";
                }else if (command == "show_dependencies") {
                    // show_dependencies <task_id>
                    if (args.size() < 1) {
                        throw std::string("Zu wenige Argumente für den Befehl 'show_dependencies'. Erwartet: task_id");
                    }
                    int id = parse_id(args[0]);
                    auto liste = [](const std::vector<int>& ids) {
                        if (ids.empty()) return std::string("keine");
                        std::string text;
                        for (size_t i = 0; i < ids.size(); i++) text += (i ? ", " : "") + std::to_string(ids[i]);
                        return text;
                    };
                    return "Task " + std::to_string(id) + " hängt ab von: " + liste(this->get_task_dependencies(id))
                         + "\nVon Task " + std::to_string(id) + " hängen ab: " + liste(this->get_dependent_tasks(id));
                }else if ( command == "add_project") {
                    // add_project <title> [description] [status] [priority] [due_date] [assignee]
                    // Fehlende Argumente werden leer übergeben: Pflichtfelder und Standardwerte regelt der Konstruktor von Project.
                    auto arg = [&args](size_t i) { return (args.size() > i && args[i] != "-") ? args[i] : std::string(); };   // "-" = leer lassen

                    Project project(arg(0), arg(1), arg(2), arg(3), arg(4), arg(5));

                    int id = this->write_project_to_csv_file(project);
                    return "Projekt hinzugefügt: " + project.get_title() + " (ID " + std::to_string(id) + ")";
                }else if ( command == "sort_project") {
                    // sort_project <id>  -> Tasks in einer Reihenfolge, in der alle Abhängigkeiten erfüllt sind
                    if (args.size() < 1) {
                        throw std::string("Zu wenige Argumente für den Befehl 'sort_project'. Erwartet: id");
                    }
                    ProjectWithTasks daten = this->get_project_with_tasks_by_id(parse_id(args[0]));
                    std::list<Task> tasks(daten.tasks.begin(), daten.tasks.end());
                    std::list<int> reihenfolge = TopologicalSort::run(daten.project, tasks);

                    std::string text = "Reihenfolge für Projekt " + std::to_string(daten.project.get_id()) + " ("
                                     + daten.project.get_title() + "):";
                    int schritt = 1;
                    for (int id : reihenfolge) {
                        for (const Task& t : tasks) {
                            if (t.get_id() != id) continue;
                            text += "\n  " + std::to_string(schritt++) + ". #" + std::to_string(id) + " " + t.get_title();
                            if (!t.get_depends_on().empty()) text += "  (nach " + join_ids(t.get_depends_on()) + ")";
                        }
                    }
                    return text;
                }else if ( command == "show_project") {
                    // show_project <id>  -> Projekt mit allen Tasks anzeigen
                    if (args.size() < 1) {
                        throw std::string("Zu wenige Argumente für den Befehl 'show_project'. Erwartet: id");
                    }
                    ProjectWithTasks daten = this->get_project_with_tasks_by_id(parse_id(args[0]));
                    const Project& p = daten.project;

                    std::string text = "Projekt " + std::to_string(p.get_id()) + ": " + p.get_title()
                                     + " [" + p.get_status() + ", " + p.get_priority() + "]";
                    if (!p.get_due_date().empty()) text += " fällig " + p.get_due_date();
                    if (!p.get_assignee().empty()) text += ", " + p.get_assignee();
                    text += "\n" + std::to_string(daten.tasks.size()) + " Task(s):";
                    for (const Task& t : daten.tasks) {
                        text += "\n  #" + std::to_string(t.get_id()) + " " + t.get_title()
                              + " [" + t.get_status() + ", " + t.get_priority() + "]";
                        if (!t.get_assignee().empty()) text += " " + t.get_assignee();
                        if (!t.get_depends_on().empty()) text += "  <- hängt ab von " + join_ids(t.get_depends_on());
                    }
                    return text;
                }else if ( command == "edit_project") {
                    // edit_project <id> feld=wert [feld=wert ...]
                    if (args.size() < 2) {
                        throw std::string("Zu wenige Argumente für den Befehl 'edit_project'. Erwartet: id feld=wert [feld=wert ...]");
                    }
                    int id = parse_id(args[0]);
                    this->edit_project_in_csv_file(id, std::vector<std::string>(args.begin() + 1, args.end()));
                    return "Projekt bearbeitet: " + std::to_string(id);
                }else if ( command == "delete_project") {
                    if (args.size() < 1) {
                        throw std::string("Zu wenige Argumente für den Befehl 'delete_project'. Erwartet: id");
                    }
                    int id = parse_id(args[0]);
                    this->delete_project_from_csv_file(id);
                    return "Projekt gelöscht: " + std::to_string(id);
                }else if ( command == "seed_data") {
                    // seed_data [modell]  -> 3 Projekte mit je 10 Aufgaben per LLM erzeugen
                    // Die Ollama-Adresse kommt aus der Umgebungsvariable OLLAMA_URL (Standard: http://localhost:11434)
                    std::string modell = (args.size() > 0) ? args[0] : "llama3:latest";
                    const char* url = std::getenv("OLLAMA_URL");
                    return seed_data(*this, 3, 10, url ? url : "http://localhost:11434", modell);
                }else if ( command == "exit") {
                    std::cout << "Programm wird beendet." << std::endl;
                    exit(0);
                }

                return "Unbekannter Befehl";
            } catch (std::string error) {
                return "Fehler: " + error;
            }
        }

        bool is_valid_command(std::string command) {
            return (command == "add_task" || command == "edit_task" || command == "delete_task" || command == "add_project" || command == "edit_project" || command == "delete_project" || command == "add_dependency" || command == "remove_dependency" || command == "show_dependencies" || command == "show_project" || command == "sort_project" || command == "seed_data" || command == "exit");
        }

};

class Program{

    public:
        Program(){
            std::string eingabe;

            ProjectManager manager;

            while(true){
                try{
                    std::cout << "> ";
                    if (!std::getline(std::cin, eingabe)) break;   // Eingabe beendet (z.B. Ctrl+D)

                    auto teile = split(eingabe, ' ');
                    if (teile.empty()) continue;                   // leere Zeile ignorieren

                    std::string befehl = teile[0];

                    if (!manager.is_valid_command(befehl)) {
                        std::cout << "Unbekannter Befehl: " << befehl << std::endl;
                        continue;                                  // Schleife von vorne beginnen
                    }else {
                        std::string result = manager.call_command(befehl, std::vector<std::string>(teile.begin() + 1, teile.end()));
                        std::cout << result << std::endl;
                    }
                } catch (std::string error) {
                    std::cout << "Fehler: " << error << std::endl;
                }
            }
        }
};

int main() {
    Program program;

}
