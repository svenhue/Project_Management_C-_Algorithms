#pragma once

#include <string>

// Ein Projekt, wie es in projects.csv gespeichert wird:
// Id,Title,Description,Status,Priotity,DueDate,Assignee
class Project {

    public:
    // Pflicht:  title
    // Optional: description, status (Standard "offen"), priority (Standard "normal"),
    //           due_date (TT.MM.JJJJ), assignee
    // id = 0 bedeutet: noch nicht gespeichert (die ID vergibt der Data-Adapter).
    // Wirft einen std::string, wenn ein Wert ungültig ist.
    explicit Project(const std::string& title,
                     const std::string& description = "",
                     const std::string& status = "",
                     const std::string& priority = "",
                     const std::string& due_date = "",
                     const std::string& assignee = "",
                     int id = 0);

    // Baut ein Projekt aus einer Zeile von projects.csv (wirft bei ungültigen Daten)
    static Project from_csv_line(const std::string& zeile);

    // Eine Zeile für projects.csv (inklusive Id)
    std::string to_csv_line() const;

    int get_id() const { return id; }
    const std::string& get_title() const { return title; }
    const std::string& get_description() const { return description; }
    const std::string& get_status() const { return status; }
    const std::string& get_priority() const { return priority; }
    const std::string& get_due_date() const { return due_date; }
    const std::string& get_assignee() const { return assignee; }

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
};
