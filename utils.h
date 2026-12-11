#pragma once

#include <string>
#include <vector>

// Allgemeine Hilfsfunktionen, die von Entities, Adapter und Seed genutzt werden.

// Trennzeichen für mehrere Abhängigkeiten in einer CSV-Zelle, z.B. "3;5;8"
// (ein Komma geht nicht, weil es schon die Spalten trennt)
const char ABHAENGIGKEIT_TRENNER = ';';

// Zerlegt einen Text an einem Trennzeichen: "1,Max,25" -> {"1","Max","25"}
std::vector<std::string> split(const std::string& text, char trenner);

// Fügt Teile wieder zu einer Zeile zusammen: {"1","Max","25"} -> "1,Max,25"
std::string join(const std::vector<std::string>& teile, char trenner);

// Prüft, ob ein Text nur aus Ziffern besteht
bool ist_zahl(const std::string& text);

// Wandelt eine ID aus der Eingabe in eine Zahl um (wirft einen std::string bei Fehlern)
int parse_id(const std::string& text);

// Wandelt "3;5" in {3, 5} um (wirft einen std::string bei ungültigen IDs)
std::vector<int> parse_id_liste(const std::string& text);

// Fügt IDs wieder zu "3;5" zusammen
std::string join_ids(const std::vector<int>& ids);
