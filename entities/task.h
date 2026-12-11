#pragma once

#include <string>
#include <vector>

// Eine Aufgabe, wie sie in tasks.csv gespeichert wird:
// Id,Title,Description,Status,Priotity,DueDate,Assignee,ProjectId,DependsOn
class Task {

    public:
    // Pflicht:  title, description, status, project_id (> 0)
    // Optional: priority (Standard "normal"), due_date (TT.MM.JJJJ), assignee,
    //           depends_on (IDs der Aufgaben, von denen diese abhängt)
    // id = 0 bedeutet: noch nicht gespeichert (die ID vergibt der Data-Adapter).
    // Wirft einen std::string, wenn ein Wert ungültig ist.
    // Ob das Projekt und die Abhängigkeiten wirklich existieren, prüft der Data-Adapter,
    // weil dafür die gespeicherten Daten nötig sind.
    Task(const std::string& title,
         const std::string& description,
         const std::string& status,
         int project_id,
         const std::string& priority = "",
         const std::string& due_date = "",
         const std::string& assignee = "",
         const std::vector<int>& depends_on = {},
         int id = 0);

    // Baut eine Aufgabe aus einer Zeile von tasks.csv (wirft bei ungültigen Daten)
    static Task from_csv_line(const std::string& zeile);

    // Eine Zeile für tasks.csv (inklusive Id)
    std::string to_csv_line() const;

    int get_id() const { return id; }
    const std::string& get_title() const { return title; }
    const std::string& get_description() const { return description; }
    const std::string& get_status() const { return status; }
    const std::string& get_priority() const { return priority; }
    const std::string& get_due_date() const { return due_date; }
    const std::string& get_assignee() const { return assignee; }
    int get_project_id() const { return project_id; }
    const std::vector<int>& get_depends_on() const { return depends_on; }

    // Wird vom Data-Adapter nach dem Speichern gesetzt
    void set_id(int neue_id);

    private:
    int id;
    std::string title;
    std::string description;
    std::string status;
    std::string priority;
    std::string due_date;
    std::string assignee;
    int project_id;
    std::vector<int> depends_on;   // sortiert, ohne Duplikate

    void pruefe_abhaengigkeiten() const;
};
