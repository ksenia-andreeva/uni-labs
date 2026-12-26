#pragma once
#include "Utils.h"
#include <optional>

// СТАТУСЫ 

enum class Status { NEW, IN_PROGRESS, DONE };

inline string statusToString(Status s) {
    if (s == Status::NEW) return "NEW";
    if (s == Status::IN_PROGRESS) return "IN_PROGRESS";
    return "DONE";
} 

inline bool statusFromString(const string& sIn, Status& out) {
    string s = sIn;
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (s == "NEW")         { out = Status::NEW;         return true; }
    if (s == "IN_PROGRESS") { out = Status::IN_PROGRESS; return true; }
    if (s == "DONE")        { out = Status::DONE;        return true; }
    return false;
}

// ОДНА ЗАДАЧА

struct Task {
    int id = 0;
    string name; // имя задачи
    string description; // описание
    string category; // категория
    int priority = 0; // P1 пользовательский от 0 до 10
    int durationMin = 0; // продолжительность, минуты
    string deadline; // "YYYY-MM-DD HH:MM"
    Status status = Status::NEW; // статус
    vector<int> deps; // id задач, от которых зависит выполнение

    double calcUrgency(const string& nowStr) const { // P2 — срочность от 0 до 10
        double daysLeft = daysUntil(nowStr, deadline);
        double durationDays = durationMin / 1440.0; 
        double slack = daysLeft - durationDays; // до дедлайна дней

        if (slack <  0) return 10; // просрочено 
        if (slack <= 1) return 9; // почти все
        if (slack <= 3) return 8; 
        if (slack <= 5) return 7; // скоро сдача
        if (slack <= 7) return 6;
        if (slack <= 10) return 5; // норм
        if (slack <= 14) return 4;
        if (slack <= 18) return 3; // успеется
        if (slack <= 24) return 2; 
        if (slack <= 30) return 1; // потом
        return 0;
    }

    double calcFinalPriority(const string& nowStr) const { // расчет приоритета P = 0.5*P1 + 0.3*P2
        return 0.5 * priority + 0.3 * calcUrgency(nowStr); // диапазон выйдет  от 0 до 8
    }

    double calcValue(const string& nowStr) const { // ценность задачи для "задачи рюкзака" из ДП
        return calcFinalPriority(nowStr); // обертка для понтяности 
    }

    bool isOverdue(const string& nowStr) const { // просроченный дедлайн
        return daysUntil(nowStr, deadline) < 0;
    }

    // Сериализация в блок формата A (key=value, по строке на поле)
    vector<string> toBlockLines() const { // 
        vector<string> lines;
        lines.push_back("id=" + to_string(id));
        lines.push_back("name=" + name);
        lines.push_back("description=" + description);
        lines.push_back("category=" + category);
        lines.push_back("priority=" + to_string(priority));
        lines.push_back("duration=" + to_string(durationMin));
        lines.push_back("deadline=" + deadline);
        lines.push_back("status=" + statusToString(status));

        string d;
        for (size_t i = 0; i < deps.size(); ++i) {
            if (i) d += ",";
            d += to_string(deps[i]);
        }
        lines.push_back("deps=" + d);
        return lines;
    }

    static optional<Task> fromBlockLines(const vector<string>& lines, string& error) {
        Task t; // нобязательные: description, category, deps
        bool hasId = false, hasName = false, hasPriority = false; // обязательные
        bool hasDuration = false, hasDeadline = false, hasStatus = false; // обязательные

        for (const string& raw : lines) { // парсинг блока строк, пустые строки внутри пропускаются
            string line = trim(raw);
            if (line.empty()) continue;
            if (line[0] == '#') continue; // комментарии пропускать (если есть)

            size_t eq = line.find('=');
            if (eq == string::npos) {
                error = "строка без '=': '" + line + "'";
                return nullopt; }
            string key = trim(line.substr(0, eq));
            string val = trim(line.substr(eq + 1));

            if (key == "id") {
                int v;
                if (!parseToken(val, v) || v <= 0) {
                    error = "некорректный id: '" + val + "'";
                    return nullopt; }
                t.id = v; hasId = true;
            }
            else if (key == "name") {
                t.name = val; hasName = true; }
            else if (key == "description") {
                t.description = val; }
            else if (key == "category") {
                t.category = val; }
            else if (key == "priority") {
                int v;
                if (!parseToken(val, v)) {
                    error = "некорректный priority: '" + val + "'";
                    return nullopt;}
                if (v < PRIORITY_MIN || v > PRIORITY_MAX) {
                    error = "priority вне [0..10]: " + to_string(v);
                    return nullopt;}
                t.priority = v; hasPriority = true;}
            else if (key == "duration") {
                int v;
                if (!parseToken(val, v) || v <= 0) {
                    error = "некорректный duration: '" + val + "'";
                    return nullopt;}
                t.durationMin = v; hasDuration = true;}
            else if (key == "deadline") {
                string derr;
                if (!validateDeadline(val, derr)) {
                    error = "некорректный deadline '" + val + "': " + derr;
                    return nullopt;}
                t.deadline = val; hasDeadline = true;}
            else if (key == "status") {
                Status s;
                if (!statusFromString(val, s)) {
                    error = "некорректный status: '" + val + "' (NEW / IN_PROGRESS / DONE)";
                    return nullopt;}
                t.status = s; hasStatus = true;}
            else if (key == "deps") {
                t.deps.clear();
                if (!val.empty()) {
                    for (const string& raw : splitBy(val, ',')) {
                        string p = trim(raw);
                        if (p.empty()) continue;
                        int v;
                        if (!parseToken(p, v) || v <= 0) {
                            error = "некорректный dep: '" + p + "'";
                            return nullopt;
                        }
                        t.deps.push_back(v);
                    }
                }
            }
            else {continue;} // неизвестное поле - скип
        }

        if (!hasId) { error = "нет поля id"; return nullopt; }
        if (!hasName) { error = "нет поля name"; return nullopt; }
        if (!hasPriority) { error = "нет поля priority"; return nullopt; }
        if (!hasDuration) { error = "нет поля duration"; return nullopt; }
        if (!hasDeadline) { error = "нет поля deadline"; return nullopt; }
        if (!hasStatus) { error = "нет поля status"; return nullopt; }
        if (t.name.empty()) { error = "name не может быть пустым"; return nullopt;}
 
        return t;
    }
};