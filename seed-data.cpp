#include "seed-data.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <iostream>
#include <utility>
#include <vector>

#include <curl/curl.h>   // HTTP-Anfragen an Ollama (beim Linken: -lcurl)

namespace {

struct Projekt {
    std::string title, description, status, priority, due_date, assignee;
};

struct Aufgabe {
    std::string title, description, status, priority, due_date, assignee;
    std::vector<int> vorgaenger;   // Positionen (0-basiert) früherer Aufgaben im selben Projekt, von denen diese abhängt
};

// ---------- Kleiner JSON-Parser (für die Ollama-API und die Antwort des Modells) ----------

struct Json {
    enum Typ { NUL, BOOL, ZAHL, TEXT, LISTE, OBJEKT } typ = NUL;
    bool wahr = false;
    double zahl = 0;
    std::string text;
    std::vector<Json> liste;
    std::vector<std::pair<std::string, Json>> objekt;
};

// Hängt einen Unicode-Codepoint als UTF-8 an
void append_utf8(std::string& out, unsigned int cp) {
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

class JsonParser {
    public:
    explicit JsonParser(const std::string& text) : s(text) {}

    Json parse() {
        Json j = wert();
        leerraum();
        if (i != s.size()) fehler("unerwartete Zeichen am Ende");
        return j;
    }

    private:
    const std::string& s;
    size_t i = 0;

    [[noreturn]] void fehler(const std::string& was) {
        throw std::string("Ungültiges JSON (" + was + " bei Position " + std::to_string(i) + ")");
    }
    void leerraum() {
        while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) i++;
    }
    bool naechstes(char c) {
        leerraum();
        if (i < s.size() && s[i] == c) { i++; return true; }
        return false;
    }
    void erwarte(char c) {
        if (!naechstes(c)) fehler(std::string("'") + c + "' erwartet");
    }
    unsigned int hex4() {
        if (i + 4 > s.size()) fehler("unvollständiges \\u");
        unsigned int cp = std::stoul(s.substr(i, 4), nullptr, 16);
        i += 4;
        return cp;
    }

    std::string zeichenkette() {
        erwarte('"');
        std::string out;
        while (i < s.size()) {
            char c = s[i++];
            if (c == '"') return out;
            if (c != '\\') { out += c; continue; }
            if (i >= s.size()) break;
            char e = s[i++];
            switch (e) {
                case 'n': out += '\n'; break;
                case 't': out += '\t'; break;
                case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'u': {
                    unsigned int cp = hex4();
                    // Surrogatpaar (z.B. Emojis)
                    if (cp >= 0xD800 && cp <= 0xDBFF && i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                        i += 2;
                        unsigned int low = hex4();
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    }
                    append_utf8(out, cp);
                    break;
                }
                default: out += e; break;   // \" \\ \/
            }
        }
        fehler("Zeichenkette nicht abgeschlossen");
    }

    Json wert() {
        leerraum();
        if (i >= s.size()) fehler("Wert erwartet");
        Json j;
        char c = s[i];
        if (c == '{') {
            i++;
            j.typ = Json::OBJEKT;
            if (naechstes('}')) return j;
            do {
                leerraum();
                std::string schluessel = zeichenkette();
                erwarte(':');
                j.objekt.emplace_back(schluessel, wert());
            } while (naechstes(','));
            erwarte('}');
        } else if (c == '[') {
            i++;
            j.typ = Json::LISTE;
            if (naechstes(']')) return j;
            do {
                j.liste.push_back(wert());
            } while (naechstes(','));
            erwarte(']');
        } else if (c == '"') {
            j.typ = Json::TEXT;
            j.text = zeichenkette();
        } else if (s.compare(i, 4, "true") == 0) {
            i += 4; j.typ = Json::BOOL; j.wahr = true;
        } else if (s.compare(i, 5, "false") == 0) {
            i += 5; j.typ = Json::BOOL;
        } else if (s.compare(i, 4, "null") == 0) {
            i += 4;
        } else {
            size_t start = i;
            while (i < s.size() && (std::isdigit(static_cast<unsigned char>(s[i])) || std::string("+-.eE").find(s[i]) != std::string::npos)) i++;
            if (start == i) fehler("unbekannter Wert");
            j.typ = Json::ZAHL;
            j.zahl = std::stod(s.substr(start, i - start));
        }
        return j;
    }
};

std::string klein(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

// Sucht ein Feld in einem JSON-Objekt; mehrere mögliche Namen, Groß-/Kleinschreibung egal
const Json* feld(const Json& obj, std::initializer_list<const char*> namen) {
    if (obj.typ != Json::OBJEKT) return nullptr;
    for (const auto& [schluessel, wert] : obj.objekt) {
        for (const char* name : namen) {
            if (klein(schluessel) == name) return &wert;
        }
    }
    return nullptr;
}

// Text eines Feldes (Zahlen werden in Text umgewandelt), sonst ""
std::string text_von(const Json* j) {
    if (!j) return "";
    if (j->typ == Json::TEXT) return j->text;
    if (j->typ == Json::ZAHL) return std::to_string(static_cast<long long>(j->zahl));
    return "";
}

// Macht aus einem Text einen gültigen JSON-String-Inhalt
std::string json_escape(const std::string& text) {
    std::string out;
    for (unsigned char c : text) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

// ---------- HTTP-Anfrage an Ollama ----------

size_t schreibe_antwort(char* daten, size_t groesse, size_t anzahl, void* ziel) {
    static_cast<std::string*>(ziel)->append(daten, groesse * anzahl);
    return groesse * anzahl;
}

// Schickt einen Prompt an /api/generate und gibt den erzeugten Text zurück.
// "format":"json" zwingt das Modell, gültiges JSON zu antworten.
std::string frage_llm(const std::string& ollama_url, const std::string& modell, const std::string& prompt) {
    std::string body = "{\"model\":\"" + json_escape(modell) + "\","
                       "\"prompt\":\"" + json_escape(prompt) + "\","
                       "\"format\":\"json\","
                       "\"stream\":false,"
                       "\"think\":false,"                       // Qwen3 & Co.: kein langes "Nachdenken" (ältere Ollama-Versionen ignorieren das)
                       "\"options\":{\"temperature\":0.8,\"num_ctx\":8192}}";

    CURL* curl = curl_easy_init();
    if (!curl) throw std::string("curl konnte nicht initialisiert werden.");

    std::string antwort;
    std::string url = ollama_url + "/api/generate";
    struct curl_slist* header = curl_slist_append(nullptr, "Content-Type: application/json");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, header);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, schreibe_antwort);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &antwort);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 900L);          // auf der CPU kann ein Durchlauf Minuten dauern

    CURLcode ergebnis = curl_easy_perform(curl);
    long http_status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_status);
    curl_slist_free_all(header);
    curl_easy_cleanup(curl);

    if (ergebnis != CURLE_OK) {
        throw std::string("Ollama unter " + ollama_url + " nicht erreichbar: " + curl_easy_strerror(ergebnis)
                          + ". Läuft Ollama (z.B. die Ollama-App oder 'ollama serve')?");
    }

    Json j;
    try {
        j = JsonParser(antwort).parse();
    } catch (const std::string&) {
        throw std::string("Unerwartete Antwort von Ollama (HTTP " + std::to_string(http_status) + "): " + antwort.substr(0, 200));
    }
    if (const Json* fehler = feld(j, {"error"})) {
        throw std::string("Ollama meldet einen Fehler: " + text_von(fehler));
    }
    if (http_status != 200) {
        throw std::string("Ollama antwortet mit HTTP-Status " + std::to_string(http_status));
    }
    const Json* text = feld(j, {"response"});
    if (!text) {
        throw std::string("Unerwartete Antwort von Ollama (kein Feld 'response').");
    }
    return text->text;
}

// ---------- Antwort des LLM auswerten ----------

std::string trim(const std::string& text) {
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t ende = text.find_last_not_of(" \t\r\n");
    return text.substr(start, ende - start + 1);
}

// Feldinhalt CSV-tauglich machen: Kommas und Zeilenumbrüche würden die Spalten verschieben
std::string bereinige(const std::string& text) {
    std::string out = trim(text);
    for (char& c : out) {
        if (c == ',') c = ';';
        if (c == '\n' || c == '\r') c = ' ';
    }
    return out;
}

std::string pruefe_status(const std::string& wert) {
    std::string s = klein(trim(wert));
    if (s == "offen" || s == "in_arbeit" || s == "erledigt") return s;
    if (s == "in arbeit") return "in_arbeit";
    return "offen";
}

std::string pruefe_prioritaet(const std::string& wert) {
    std::string p = klein(trim(wert));
    if (p == "niedrig" || p == "normal" || p == "hoch") return p;
    return "normal";
}

// Erwartet TT.MM.JJJJ; JJJJ.MM.TT bzw. JJJJ-MM-TT wird umgewandelt, alles andere bleibt leer
std::string pruefe_datum(const std::string& wert) {
    std::string d = trim(wert);
    if (d.size() != 10) return "";

    bool jahr_vorne = (d[4] == '.' || d[4] == '-') && d[4] == d[7];
    if (jahr_vorne) {
        d = d.substr(8, 2) + "." + d.substr(5, 2) + "." + d.substr(0, 4);
    }
    if (d[2] != '.' || d[5] != '.') return "";
    for (size_t i : {0, 1, 3, 4, 6, 7, 8, 9}) {
        if (!std::isdigit(static_cast<unsigned char>(d[i]))) return "";
    }
    return d;
}

// Holt alle Zahlen aus einem Text: "2;5" / "2, 5" / "Aufgabe 2 und 5" -> {2, 5}; "-" -> {}
std::vector<int> zahlen_in(const std::string& text) {
    std::vector<int> zahlen;
    std::string aktuell;
    for (char c : text + " ") {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            aktuell += c;
        } else if (!aktuell.empty()) {
            if (aktuell.size() <= 4) zahlen.push_back(std::stoi(aktuell));
            aktuell.clear();
        }
    }
    return zahlen;
}

// "abhaengig_von" darf eine Liste [1,3], eine Liste ["1","3"], eine Zahl oder ein Text "1;3" sein
std::vector<int> verweise_von(const Json* j) {
    std::vector<int> nummern;
    if (!j) return nummern;
    if (j->typ == Json::LISTE) {
        for (const Json& e : j->liste) {
            for (int n : zahlen_in(text_von(&e))) nummern.push_back(n);
        }
    } else {
        nummern = zahlen_in(text_von(j));
    }
    return nummern;
}

// Liest Projekt und Aufgaben aus der JSON-Antwort. Gibt false (und einen Grund) zurück, wenn sie nicht brauchbar ist.
bool lese_antwort(const std::string& roh_text, int aufgaben_pro_projekt, Projekt& projekt,
                  std::vector<Aufgabe>& aufgaben, std::string& grund) {
    aufgaben.clear();

    // Nur den JSON-Teil nehmen (falls ein Modell doch Text davor/dahinter schreibt)
    size_t start = roh_text.find('{');
    size_t ende = roh_text.rfind('}');
    if (start == std::string::npos || ende == std::string::npos || ende < start) {
        grund = "keine JSON-Antwort";
        return false;
    }

    Json wurzel;
    try {
        wurzel = JsonParser(roh_text.substr(start, ende - start + 1)).parse();
    } catch (const std::string& f) {
        grund = f;
        return false;
    }

    const Json* p = feld(wurzel, {"projekt", "project"});
    const Json* liste = feld(wurzel, {"aufgaben", "tasks"});
    if (!p || p->typ != Json::OBJEKT) { grund = "Feld 'projekt' fehlt"; return false; }
    if (!liste || liste->typ != Json::LISTE) { grund = "Feld 'aufgaben' fehlt"; return false; }

    projekt = {bereinige(text_von(feld(*p, {"titel", "title"}))),
               bereinige(text_von(feld(*p, {"beschreibung", "description"}))),
               pruefe_status(text_von(feld(*p, {"status"}))),
               pruefe_prioritaet(text_von(feld(*p, {"prioritaet", "priorität", "priority"}))),
               pruefe_datum(text_von(feld(*p, {"faellig", "fällig", "faelligkeitsdatum", "due_date"}))),
               bereinige(text_von(feld(*p, {"verantwortlich", "assignee"})))};
    if (projekt.title.empty()) { grund = "Projekt ohne Titel"; return false; }

    std::vector<int> nummern;                      // vom LLM vergebene Nummer je Aufgabe
    std::vector<std::vector<int>> verweise;        // vom LLM genannte Nummern der Vorgänger
    for (const Json& a : liste->liste) {
        if ((int)aufgaben.size() >= aufgaben_pro_projekt) break;   // zu viele -> Rest ignorieren
        std::string title = bereinige(text_von(feld(a, {"titel", "title"})));
        if (title.empty()) continue;

        aufgaben.push_back({title,
                            bereinige(text_von(feld(a, {"beschreibung", "description"}))),
                            pruefe_status(text_von(feld(a, {"status"}))),
                            pruefe_prioritaet(text_von(feld(a, {"prioritaet", "priorität", "priority"}))),
                            pruefe_datum(text_von(feld(a, {"faellig", "fällig", "faelligkeitsdatum", "due_date"}))),
                            bereinige(text_von(feld(a, {"verantwortlich", "assignee"}))),
                            {}});
        std::vector<int> nr = zahlen_in(text_von(feld(a, {"nr", "nummer", "id"})));
        nummern.push_back(nr.empty() ? (int)aufgaben.size() : nr[0]);   // fehlt die Nummer: Position
        verweise.push_back(verweise_von(feld(a, {"abhaengig_von", "abhängig_von", "depends_on"})));
    }
    if ((int)aufgaben.size() != aufgaben_pro_projekt) {
        grund = std::to_string(aufgaben.size()) + " statt " + std::to_string(aufgaben_pro_projekt) + " Aufgaben";
        return false;
    }

    // Genannte Nummern in Positionen umrechnen. Erlaubt sind nur Verweise auf FRÜHERE Aufgaben:
    // so kann kein Kreis entstehen. Ungültige Verweise werden einfach weggelassen.
    for (size_t i = 0; i < aufgaben.size(); i++) {
        for (int nr : verweise[i]) {
            for (size_t j = 0; j < i; j++) {
                if (nummern[j] == nr) {
                    if (std::find(aufgaben[i].vorgaenger.begin(), aufgaben[i].vorgaenger.end(), (int)j) == aufgaben[i].vorgaenger.end()) {
                        aufgaben[i].vorgaenger.push_back((int)j);
                    }
                    break;
                }
            }
        }
    }

    // Fehlt eine Beschreibung (Pflichtfeld bei Tasks), den Titel verwenden statt neu zu fragen
    for (Aufgabe& a : aufgaben) {
        if (a.description.empty()) a.description = a.title;
    }

    // Probehalber über die Konstruktoren prüfen, damit später kein halbes Projekt gespeichert wird
    // (die echte Projekt-ID gibt es erst nach dem Speichern, daher hier 1 als Platzhalter)
    try {
        Project(projekt.title, projekt.description, projekt.status, projekt.priority, projekt.due_date, projekt.assignee);
        for (const Aufgabe& a : aufgaben) {
            Task(a.title, a.description, a.status, 1, a.priority, a.due_date, a.assignee);
        }
    } catch (const std::string& f) {
        grund = f;
        return false;
    }
    return true;
}

std::string baue_prompt(int aufgaben_pro_projekt, const std::vector<std::string>& bisherige_titel) {
    std::string bisher = bisherige_titel.empty() ? "keine" : join(bisherige_titel, ';');
    std::string n = std::to_string(aufgaben_pro_projekt);
    return
        "Erzeuge Testdaten für eine Projektverwaltung auf Deutsch: genau 1 realistisches Softwareprojekt mit genau " + n + " Aufgaben.\n"
        "Das Projekt muss einen anderen Titel und ein anderes Thema haben als diese Projekte: " + bisher + "\n"
        "Antworte nur mit JSON in genau dieser Struktur:\n"
        "{\"projekt\": {\"titel\": \"...\", \"beschreibung\": \"...\", \"status\": \"offen\", \"prioritaet\": \"hoch\", "
        "\"faellig\": \"TT.MM.JJJJ\", \"verantwortlich\": \"Vorname\"},\n"
        " \"aufgaben\": [{\"nr\": 1, \"titel\": \"...\", \"beschreibung\": \"...\", \"status\": \"offen\", \"prioritaet\": \"normal\", "
        "\"faellig\": \"TT.MM.JJJJ\", \"verantwortlich\": \"Vorname\", \"abhaengig_von\": []}]}\n"
        "Regeln:\n"
        "- \"aufgaben\" enthält genau " + n + " Einträge mit nr 1 bis " + n + ".\n"
        "- status ist offen, in_arbeit oder erledigt. prioritaet ist niedrig, normal oder hoch.\n"
        "- faellig ist ein Datum im Format TT.MM.JJJJ im Jahr 2027. verantwortlich ist ein Vorname. beschreibung ist ein kurzer Satz.\n"
        "- abhaengig_von ist eine Liste mit den nr der Aufgaben, die vorher erledigt sein müssen, z.B. [1, 3], oder [] wenn keine.\n"
        "- Eine Aufgabe darf nur von Aufgaben mit kleinerer nr abhängen. Mehrere Aufgaben sollen Abhängigkeiten haben, manche von mehr als einer Aufgabe.";
}

}  // namespace

// ---------- Öffentliche Funktion ----------

std::string seed_data(ProjectDataAdapter& adapter, int anzahl_projekte, int aufgaben_pro_projekt,
                      const std::string& ollama_url, const std::string& modell) {
    const int max_versuche = 3;

    adapter.create_projects_csv_file();
    adapter.create_tasks_csv_file();

    curl_global_init(CURL_GLOBAL_DEFAULT);
    std::vector<std::string> titel;
    int aufgaben_gesamt = 0;

    try {
        for (int i = 1; i <= anzahl_projekte; i++) {
            Projekt projekt;
            std::vector<Aufgabe> aufgaben;
            bool ok = false;

            for (int versuch = 1; versuch <= max_versuche && !ok; versuch++) {
                std::cout << "Projekt " << i << "/" << anzahl_projekte << ": frage " << modell
                          << " (Versuch " << versuch << ") ..." << std::endl;
                std::string text = frage_llm(ollama_url, modell, baue_prompt(aufgaben_pro_projekt, titel));
                std::string grund;
                ok = lese_antwort(text, aufgaben_pro_projekt, projekt, aufgaben, grund);

                // Gleicher Titel wie ein schon erzeugtes Projekt -> nochmal fragen
                if (ok && std::find(titel.begin(), titel.end(), projekt.title) != titel.end()) {
                    ok = false;
                    grund = "Projekttitel \"" + projekt.title + "\" gibt es schon";
                }
                if (!ok) {
                    std::cout << "  Antwort unbrauchbar (" << grund << "), neuer Versuch." << std::endl;
                }
            }
            if (!ok) {
                throw std::string("Das LLM hat nach " + std::to_string(max_versuche) + " Versuchen keine brauchbaren Daten für Projekt "
                                  + std::to_string(i) + " geliefert. Bereits eingefügt: " + std::to_string(i - 1) + " Projekt(e).");
            }

            // Erst schreiben, wenn das ganze Projekt gültig ist
            Project project(projekt.title, projekt.description, projekt.status, projekt.priority,
                            projekt.due_date, projekt.assignee);
            int projekt_id = adapter.write_project_to_csv_file(project);

            // Aufgaben in Reihenfolge schreiben; Vorgänger sind immer schon geschrieben,
            // daher können ihre Positionen direkt in echte Task-IDs übersetzt werden.
            std::vector<int> task_ids;
            int abhaengigkeiten = 0;
            for (const Aufgabe& a : aufgaben) {
                std::vector<int> depends_on;
                for (int pos : a.vorgaenger) depends_on.push_back(task_ids[pos]);
                abhaengigkeiten += (int)depends_on.size();

                Task task(a.title, a.description, a.status, projekt_id, a.priority, a.due_date, a.assignee, depends_on);
                task_ids.push_back(adapter.write_task_to_csv_file(task));
            }
            aufgaben_gesamt += (int)aufgaben.size();
            titel.push_back(projekt.title);
            std::cout << "  Eingefügt: Projekt " << projekt_id << " \"" << projekt.title << "\" mit "
                      << aufgaben.size() << " Aufgaben und " << abhaengigkeiten << " Abhängigkeiten." << std::endl;
        }
    } catch (...) {
        curl_global_cleanup();
        throw;
    }

    curl_global_cleanup();
    return "Seed abgeschlossen: " + std::to_string(titel.size()) + " Projekte und "
           + std::to_string(aufgaben_gesamt) + " Aufgaben eingefügt.";
}
