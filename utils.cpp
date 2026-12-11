#include "utils.h"

#include <sstream>

std::vector<std::string> split(const std::string& text, char trenner) {
    std::vector<std::string> teile;
    std::stringstream ss(text);
    std::string teil;
    while (std::getline(ss, teil, trenner)) {
        teile.push_back(teil);
    }
    return teile;
}

std::string join(const std::vector<std::string>& teile, char trenner) {
    std::string text;
    for (size_t i = 0; i < teile.size(); i++) {
        if (i > 0) text += trenner;
        text += teile[i];
    }
    return text;
}

bool ist_zahl(const std::string& text) {
    if (text.empty()) return false;
    for (char c : text) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

int parse_id(const std::string& text) {
    if (!ist_zahl(text)) {
        throw std::string("Ungültige ID: '" + text + "'. Erwartet wird eine Zahl.");
    }
    return std::stoi(text);
}

std::vector<int> parse_id_liste(const std::string& text) {
    std::vector<int> ids;
    for (const std::string& teil : split(text, ABHAENGIGKEIT_TRENNER)) {
        size_t start = teil.find_first_not_of(' ');
        if (start == std::string::npos) continue;               // leere Einträge überspringen
        size_t ende = teil.find_last_not_of(' ');
        ids.push_back(parse_id(teil.substr(start, ende - start + 1)));
    }
    return ids;
}

std::string join_ids(const std::vector<int>& ids) {
    std::vector<std::string> teile;
    for (int id : ids) teile.push_back(std::to_string(id));
    return join(teile, ABHAENGIGKEIT_TRENNER);
}
