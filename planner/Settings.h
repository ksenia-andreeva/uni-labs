#pragma once
#include "StringSearch.h"
#include "Utils.h"

struct Settings {
    StringAlgo stringAlgo = StringAlgo::KMP;
    bool sortByFormulaPriority = true; 
};

inline void printSettings(const Settings& s, ostream& os = cout) { // текцщ настройки в консоль
    os << "=== Текущие настройки ===\n";
    os << "  Поиск по тексту (алгоритм): " << stringAlgoName(s.stringAlgo) << "\n";
    os << "  Сортировка по приоритету:   "
       << (s.sortByFormulaPriority ? "по формуле (P_final)" : "по P1 (пользовательский)")
       << "\n";
}

inline bool configureSettings(Settings& s) { // меню изменения настроек
    while (true) {
        int choice = chooseFromMenu("Настройки — что изменить?", {
            "Алгоритм поиска по тексту",
            "Сортировка по приоритету (формула / P1)",
            "Показать текущие настройки",
            "Назад"
        });
        if (!choice || choice == 4) return true;

        if (choice == 1) {
            int a = chooseFromMenu("Алгоритм поиска по тексту:", {
                "Наивный",
                "Кнут-Моррис-Пратт",
                "Бор (простой)"
            });
            if (a == 1) s.stringAlgo = StringAlgo::NAIVE;
            else if (a == 2) s.stringAlgo = StringAlgo::KMP;
            else if (a == 3) s.stringAlgo = StringAlgo::TRIE;
        }
        else if (choice == 2) {
            int p = chooseFromMenu("Сортировка по приоритету:", {
                "По формуле (P_final = 0.5*P1 + 0.3*P2)",
                "По пользовательскому P1"
            });
            if (p == 1) s.sortByFormulaPriority = true;
            else if (p == 2) s.sortByFormulaPriority = false;
        }
        else if (choice == 3) {
            printSettings(s);
        }
    }
}