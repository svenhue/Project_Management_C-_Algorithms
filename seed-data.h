#pragma once

#include <string>

#include "project_data_adapter.h"

// Lässt das LLM in der Ollama-Instanz Testdaten erzeugen und schreibt sie über den Adapter
// in projects.csv und tasks.csv.
//   anzahl_projekte:       wie viele Projekte erzeugt werden (Standard 3)
//   aufgaben_pro_projekt:  Aufgaben je Projekt (Standard 10 -> 30 Aufgaben insgesamt)
//   ollama_url:            Basis-URL der Ollama-Instanz, z.B. "http://localhost:11434"
//   modell:                Name des Modells, z.B. "llama3:latest"
// Gibt eine Zusammenfassung zurück; wirft einen std::string, wenn etwas schiefgeht.
std::string seed_data(ProjectDataAdapter& adapter,
                      int anzahl_projekte = 3,
                      int aufgaben_pro_projekt = 10,
                      const std::string& ollama_url = "http://localhost:11434",
                      const std::string& modell = "llama3:latest");
