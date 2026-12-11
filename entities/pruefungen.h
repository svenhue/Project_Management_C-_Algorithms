#pragma once

#include <string>
#include <vector>

// Gemeinsame Prüfungen für die Konstruktoren von Project und Task.
// Bei Fehlern wird ein std::string geworfen (wie im restlichen Programm).
namespace pruefungen {

// Entfernt Leerzeichen am Anfang und Ende
std::string trim(const std::string& text);

// Pflichtfeld: darf nicht leer sein. Gibt den getrimmten Wert zurück.
std::string pflichtfeld(const std::string& name, const std::string& wert);

// Optionales Feld: leer ist erlaubt, sonst wie ein Pflichtfeld. Leer -> standardwert.
std::string optionalfeld(const std::string& name, const std::string& wert, const std::string& standardwert = "");

// Datum: leer oder TT.MM.JJJJ mit gültigem Tag (1-31) und Monat (1-12)
std::string datum(const std::string& name, const std::string& wert);

// Erlaubte Werte
extern const std::vector<std::string> STATUS_WERTE;      // offen, in_arbeit, erledigt
extern const std::vector<std::string> PRIORITAET_WERTE;  // niedrig, normal, hoch

// Status prüfen: muss einer der STATUS_WERTE sein (Groß-/Kleinschreibung egal, "in arbeit" geht auch).
// Leer -> standardwert; ist der standardwert leer, ist der Status ein Pflichtfeld.
std::string status(const std::string& wert, const std::string& standardwert);

// Priorität prüfen: muss einer der PRIORITAET_WERTE sein. Leer -> "normal".
std::string prioritaet(const std::string& wert);

// Für alte Daten: wandelt frühere Werte um statt zu werfen.
// 0/1/2 -> offen/in_arbeit/erledigt bzw. niedrig/normal/hoch, Unbekanntes -> offen bzw. normal
std::string status_umstellen(const std::string& alt);
std::string prioritaet_umstellen(const std::string& alt);

}  // namespace pruefungen
