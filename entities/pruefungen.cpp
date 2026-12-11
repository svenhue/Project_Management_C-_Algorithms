#include "pruefungen.h"

#include <cctype>

namespace pruefungen {

std::string trim(const std::string& text) {
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t ende = text.find_last_not_of(" \t\r\n");
    return text.substr(start, ende - start + 1);
}

// Kommas und Zeilenumbrüche würden die CSV-Spalten bzw. -Zeilen zerstören
static void kein_csv_sonderzeichen(const std::string& name, const std::string& wert) {
    if (wert.find_first_of(",\n\r") != std::string::npos) {
        throw std::string("Feld '" + name + "' darf keine Kommas oder Zeilenumbrüche enthalten: '" + wert + "'");
    }
}

std::string pflichtfeld(const std::string& name, const std::string& wert) {
    std::string w = trim(wert);
    if (w.empty()) {
        throw std::string("Pflichtfeld '" + name + "' fehlt.");
    }
    kein_csv_sonderzeichen(name, w);
    return w;
}

std::string optionalfeld(const std::string& name, const std::string& wert, const std::string& standardwert) {
    std::string w = trim(wert);
    if (w.empty()) return standardwert;
    kein_csv_sonderzeichen(name, w);
    return w;
}

std::string datum(const std::string& name, const std::string& wert) {
    std::string d = trim(wert);
    if (d.empty()) return "";

    bool format_ok = d.size() == 10 && d[2] == '.' && d[5] == '.';
    for (size_t i : {0, 1, 3, 4, 6, 7, 8, 9}) {
        if (!format_ok) break;
        if (!std::isdigit(static_cast<unsigned char>(d[i]))) format_ok = false;
    }
    if (format_ok) {
        int tag = std::stoi(d.substr(0, 2));
        int monat = std::stoi(d.substr(3, 2));
        format_ok = tag >= 1 && tag <= 31 && monat >= 1 && monat <= 12;
    }
    if (!format_ok) {
        throw std::string("Feld '" + name + "' muss ein Datum im Format TT.MM.JJJJ sein: '" + d + "'");
    }
    return d;
}

}  // namespace pruefungen

namespace pruefungen {

const std::vector<std::string> STATUS_WERTE     = {"offen", "in_arbeit", "erledigt"};
const std::vector<std::string> PRIORITAET_WERTE = {"niedrig", "normal", "hoch"};

// "In Arbeit" / "in-arbeit" / " IN_ARBEIT " -> "in_arbeit"
static std::string vereinheitlichen(const std::string& wert) {
    std::string w = trim(wert);
    for (char& c : w) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (c == ' ' || c == '-') c = '_';
    }
    return w;
}

static bool erlaubt(const std::vector<std::string>& werte, const std::string& wert) {
    for (const std::string& w : werte) {
        if (w == wert) return true;
    }
    return false;
}

static std::string liste(const std::vector<std::string>& werte) {
    std::string text;
    for (size_t i = 0; i < werte.size(); i++) text += (i ? ", " : "") + werte[i];
    return text;
}

std::string status(const std::string& wert, const std::string& standardwert) {
    std::string w = vereinheitlichen(wert);
    if (w.empty()) {
        if (standardwert.empty()) throw std::string("Pflichtfeld 'status' fehlt.");
        return standardwert;
    }
    if (!erlaubt(STATUS_WERTE, w)) {
        throw std::string("Feld 'status' muss einer dieser Werte sein: " + liste(STATUS_WERTE) + " (war: '" + trim(wert) + "')");
    }
    return w;
}

std::string prioritaet(const std::string& wert) {
    std::string w = vereinheitlichen(wert);
    if (w.empty()) return "normal";
    if (!erlaubt(PRIORITAET_WERTE, w)) {
        throw std::string("Feld 'priority' muss einer dieser Werte sein: " + liste(PRIORITAET_WERTE) + " (war: '" + trim(wert) + "')");
    }
    return w;
}

// Gemeinsame Umstellung: gültig -> bleibt, 0/1/2 -> Wert an dieser Stelle der Liste, sonst Standardwert
static std::string umstellen(const std::vector<std::string>& werte, const std::string& alt, const std::string& standardwert) {
    std::string w = vereinheitlichen(alt);
    if (erlaubt(werte, w)) return w;
    if (w == "0" || w == "1" || w == "2") return werte[w[0] - '0'];
    return standardwert;
}

std::string status_umstellen(const std::string& alt) {
    return umstellen(STATUS_WERTE, alt, "offen");
}

std::string prioritaet_umstellen(const std::string& alt) {
    return umstellen(PRIORITAET_WERTE, alt, "normal");
}

}  // namespace pruefungen
