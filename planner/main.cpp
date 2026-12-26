#include <iostream>
#include <string>
#include <vector>
#include <sstream>
#include <cmath>
#include <windows.h> 

#include "Utils.h"
#include "Task.h"
#include "DataStructures.h"
#include "StringSearch.h"
#include "Settings.h"
#include "TaskManager.h"
#include "Planner.h"
#include "Sortings.h"

using namespace std;

// сборка:
// cd avtomat
// g++ main.cpp -I. -std=c++17 -o app.exe
// .\app.exe

const string AUTOSAVE_FILE = "tasks_autosave.txt";

// ВСПОМОГАТЕЛЬНОЕ

bool promptLine(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    trimTrailingCR(out);
    out = trim(out);
    return true;
}

bool promptNonEmpty(const string& prompt, string& out) {
    while (true) {
        if (!promptLine(prompt, out)) return false;
        if (!out.empty()) return true;
        cout << "Не может быть пустым.\n";
    }
}

bool promptPositiveInt(const string& prompt, int& out) {
    while (true) {
        string s;
        if (!promptLine(prompt, s)) return false;
        if (!parseToken(s, out) || out <= 0) {
            cout << "Ожидается целое > 0.\n";
            continue;
        }
        return true;
    }
}

bool promptInt(const string& prompt, int lo, int hi, int& out) {
    while (true) {
        string s;
        if (!promptLine(prompt, s)) return false;
        if (!parseToken(s, out) || out < lo || out > hi) {
            cout << "Ожидается целое в [" << lo << ".." << hi << "].\n";
            continue;
        }
        return true;
    }
}

bool promptDeadline(const string& prompt, string& out) {
    while (true) {
        if (!promptLine(prompt, out)) return false;
        string err;
        if (validateDeadline(out, err)) return true;
        cout << "Ошибка даты: " << err << "\n";
        cout << "Пример: 2026-12-31 18:30\n";
    }
}

bool promptStatus(const string& prompt, Status& out) {
    while (true) {
        string s;
        if (!promptLine(prompt, s)) return false;
        if (statusFromString(s, out)) return true;
        cout << "Ожидается NEW / IN_PROGRESS / DONE.\n";
    }
}

bool promptDeps(const string& prompt, vector<int>& out) {
    while (true) {
        string s;
        if (!promptLine(prompt, s)) return false;
        out.clear();
        if (s.empty()) return true;
        bool ok = true;
        for (const string& raw : splitBy(s, ',')) {
            string p = trim(raw);
            if (p.empty()) continue;
            int v;
            if (!parseToken(p, v) || v <= 0) {
                cout << "Неверный dep: '" << p << "' (ожидается целое > 0)\n";
                ok = false;
                break;
            }
            out.push_back(v);
        }
        if (ok) return true;
    }
}

// КОМАНДЫ 

void printHelp() {
    cout << "Команды:\n";
    cout << "  add       — добавить задачу\n";
    cout << "  remove    — удалить задачу по id\n";
    cout << "  update    — изменить задачу\n";
    cout << "  find      — найти задачу по id\n";
    cout << "  list      — список всех задач\n";
    cout << "  category  — задачи по категории\n";
    cout << "  status    — задачи по статусу\n";
    cout << "  sort      — сортировка (выбор ключа)\n";
    cout << "  search    — поиск по тексту (name + description)\n";
    cout << "  heap      — работа с кучей приоритетов\n";
    cout << "  undo      — отменить последнее действие\n";
    cout << "  save      — сохранить задачи в файл\n";
    cout << "  load      — загрузить задачи из файла\n";
    cout << "  plan      — план выполнения на N минут (ДП + перебор)\n";
    cout << "  settings  — настройки программы\n";
    cout << "  help      — эта справка\n";
    cout << "  exit      — выход (с автосохранением в '" << AUTOSAVE_FILE << "')\n";
}

void cmdAdd(TaskManager& tm) {
    Task t;
    while (true) {
        if (!promptPositiveInt("id: ", t.id)) return;
        if (!tm.idIndex.count(t.id)) break;
        cout << "id=" << t.id << " уже занят.\n";
    }
    if (!promptNonEmpty("name: ", t.name)) return;
    if (!promptLine("description (Enter — пусто): ", t.description)) return;
    if (!promptLine("category (Enter — пусто): ", t.category)) return;
    if (!promptInt("priority (0..10): ", 0, 10, t.priority)) return;
    if (!promptPositiveInt("duration (мин): ", t.durationMin)) return;
    if (!promptDeadline("deadline (YYYY-MM-DD HH:MM): ", t.deadline)) return;
    if (!promptStatus("status (NEW/IN_PROGRESS/DONE): ", t.status)) return;
    while (true) {
        if (!promptDeps("deps через запятую (Enter — пусто): ", t.deps)) return;
        bool ok = true;
        for (int d : t.deps) {
            if (d == t.id) { cout << "Нельзя зависеть от самой себя.\n"; ok = false; break; }
            if (!tm.idIndex.count(d)) { cout << "Задача id=" << d << " не существует.\n"; ok = false; break; }
        }
        if (ok) break;
    }

    string err;
    if (!tm.add(t, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
    cout << "Задача добавлена.\n";
}

void cmdRemove(TaskManager& tm) {
    int id;
    if (!promptPositiveInt("id для удаления: ", id)) return;
    string err;
    if (!tm.remove(id, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
    cout << "Задача с id=" << id << " удалена.\n";
}

void cmdUpdate(TaskManager& tm) {
    int id;
    if (!promptPositiveInt("id задачи для изменения: ", id)) return;
    Task cur;
    if (!tm.findById(id, cur)) {
        cout << "Задача с id=" << id << " не найдена.\n";
        return;
    }
    tm.printTask(cur);
    cout << "\nВведите новые значения (Enter — оставить как есть).\n";

    Task nv = cur;
    string s;

    cout << "name [" << cur.name << "]: ";
    if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
    if (!s.empty()) nv.name = s;

    cout << "description [" << cur.description << "]: ";
    if (!getline(cin, s)) return; trimTrailingCR(s);
    if (!s.empty()) nv.description = s;

    cout << "category [" << cur.category << "]: ";
    if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
    if (!s.empty()) nv.category = s;

    while (true) {
        cout << "priority [" << cur.priority << "] (Enter — оставить): ";
        if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
        if (s.empty()) break;
        int v;
        if (parseToken(s, v) && v >= 0 && v <= 10) { nv.priority = v; break; }
        cout << "Ошибка: ожидается целое 0..10.\n";
    }

    while (true) {
        cout << "duration [" << cur.durationMin << "] (Enter — оставить): ";
        if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
        if (s.empty()) break;
        int v;
        if (parseToken(s, v) && v > 0) { nv.durationMin = v; break; }
        cout << "Ошибка: ожидается целое > 0.\n";
    }

    while (true) {
        cout << "deadline [" << cur.deadline << "] (Enter — оставить): ";
        if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
        if (s.empty()) break;
        string derr;
        if (validateDeadline(s, derr)) { nv.deadline = s; break; }
        cout << "Ошибка даты: " << derr << "\n";
        cout << "Пример: 2026-12-31 18:30\n";
    }

    while (true) {
        cout << "status [" << statusToString(cur.status) << "] (Enter — оставить): ";
        if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
        if (s.empty()) break;
        Status st;
        if (statusFromString(s, st)) { nv.status = st; break; }
        cout << "Ошибка: ожидается NEW / IN_PROGRESS / DONE.\n";
    }

    {
        cout << "deps [";
        if (cur.deps.empty()) cout << "(нет)";
        else for (size_t i = 0; i < cur.deps.size(); ++i) { if (i) cout << ","; cout << cur.deps[i]; }
        cout << "] (Enter — оставить, '-' — очистить): ";
        if (!getline(cin, s)) return; trimTrailingCR(s); s = trim(s);
        if (s == "-") {
            nv.deps.clear();
        } else if (!s.empty()) {
            bool ok = true;
            vector<int> newDeps;
            for (const string& raw : splitBy(s, ',')) {
                string p = trim(raw);
                if (p.empty()) continue;
                int v;
                if (!parseToken(p, v) || v <= 0) {
                    cout << "Ошибка dep: '" << p << "'\n";
                    ok = false; break;
                }
                newDeps.push_back(v);
            }
            if (ok) nv.deps = newDeps;
            else return;
        }
    }

    string err;
    if (!tm.update(id, nv, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
    cout << "Задача обновлена.\n";
}

void cmdFind(TaskManager& tm) {
    int id;
    if (!promptPositiveInt("id: ", id)) return;
    Task t;
    if (!tm.findById(id, t)) {
        cout << "Задача с id=" << id << " не найдена.\n";
        return;
    }
    tm.printTask(t);
}

void cmdCategory(TaskManager& tm) {
    string cat;
    if (!promptNonEmpty("категория: ", cat)) return;
    auto res = tm.byCategory(cat);
    if (res.empty()) { cout << "Задач в категории '" << cat << "' нет.\n"; return; }
    cout << "Задач в категории '" << cat << "': " << res.size() << "\n\n";
    for (const Task& t : res) { tm.printTask(t); cout << "\n"; }
}

void cmdStatus(TaskManager& tm) {
    int c = chooseFromMenu("Статус:", {
        "NEW (новая)",
        "IN_PROGRESS (выполняется)",
        "DONE (завершена)"
    });
    if (!c) return;
    Status s = (c == 1) ? Status::NEW : (c == 2) ? Status::IN_PROGRESS : Status::DONE;

    auto res = tm.byStatus(s);
    if (res.empty()) { cout << "Задач с этим статусом нет.\n"; return; }
    cout << "Задач со статусом " << statusToString(s) << ": " << res.size() << "\n\n";
    for (const Task& t : res) { tm.printTask(t); cout << "\n"; }
}

void cmdSort(TaskManager& tm) {
    int c = chooseFromMenu("Ключ сортировки:", {
        "по приоритету",
        "по сроку",
        "по длительности"
    });
    if (!c) return;
    SortKey key = (c == 1) ? SortKey::PRIORITY
                : (c == 2) ? SortKey::DEADLINE
                :            SortKey::DURATION;

    auto res = tm.sortTasks(key);
    if (res.empty()) { cout << "Задач нет.\n"; return; }
    cout << "Задачи " << sortKeyName(key) << ":\n\n";
    for (const Task& t : res) { tm.printTask(t); cout << "\n"; }
}

void cmdSearch(TaskManager& tm) {
    string q;
    if (!promptNonEmpty("подстрока для поиска: ", q)) return;
    if (q.size() > MAX_PATTERN_SIZE) {
        cout << "Слишком длинная строка поиска (" << q.size()
             << "). Максимум: " << MAX_PATTERN_SIZE << ".\n";
        return;
    }
    auto ids = tm.findByText(q);
    if (ids.empty()) {
        cout << "Ничего не найдено (алгоритм: "
             << stringAlgoName(tm.settings.stringAlgo) << ").\n";
        return;
    }
    cout << "Найдено задач: " << ids.size()
         << " (алгоритм: " << stringAlgoName(tm.settings.stringAlgo) << ")\n\n";
    for (int id : ids) {
        const Task* t = tm.findByIdPtr(id);
        if (t) { tm.printTask(*t); cout << "\n"; }
    }
}

void cmdHeapAdd(TaskManager& tm) {
    auto cand = tm.heapCandidates();
    if (cand.empty()) {
        cout << "Нет доступных задач для добавления в кучу "
             << "(все доступные уже в куче, либо задачи DONE или заблокированы зависимостями).\n";
        return;
    }
    cout << "Задачи, которые можно добавить в кучу:\n";
    string now = nowTime();
    for (int id : cand) {
        const Task* t = tm.findByIdPtr(id);
        if (!t) continue;
        cout << "  [#" << t->id << "] " << t->name
             << " | P1=" << t->priority
             << " | итог=" << t->calcFinalPriority(now)
             << " | " << t->durationMin << " мин\n";
    }
    int id;
    if (!promptPositiveInt("id задачи для добавления: ", id)) return;
    string err;
    if (!tm.heapAdd(id, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
    cout << "Задача добавлена в кучу.\n";
}

void cmdHeapRemove(TaskManager& tm) {
    int id;
    if (!promptPositiveInt("id задачи для удаления из кучи: ", id)) return;
    const Task* tp = tm.findByIdPtr(id);
    if (!tp) { cout << "Задача не найдена.\n"; return; }
    if (!tm.isInHeap(id)) { cout << "Задача id=" << id << " не в куче.\n"; return; }

    cout << "Выбрана задача:\n";
    tm.printTask(*tp);
    cout << "\n";

    int c = chooseFromMenu("Что сделать с задачей?", {
        "Только убрать из кучи (задача остаётся в списке, статус не меняется)",
        "Убрать из кучи и пометить как DONE (выполнена)",
        "Удалить задачу из списка задач полностью"
    });
    if (!c) return;

    string err;
    if (c == 1) {
        if (!tm.heapRemove(id, err)) { cout << "Ошибка: " << err << "\n"; return; }
        cout << "Задача убрана из кучи.\n";
    } else if (c == 2) {
        Task t = *tp;
        t.status = Status::DONE;
        if (!tm.update(id, t, err)) { cout << "Ошибка: " << err << "\n"; return; }
        cout << "Задача помечена как DONE и убрана из кучи.\n";
        cout << "Зависимые задачи (если их deps теперь DONE) стали доступны.\n";
    } else {
        if (!tm.remove(id, err)) { cout << "Ошибка: " << err << "\n"; return; }
        cout << "Задача удалена из списка задач.\n";
    }
}

void cmdHeapChangePriority(TaskManager& tm) {
    int id;
    if (!promptPositiveInt("id задачи: ", id)) return;
    Task t;
    if (!tm.findById(id, t)) { cout << "Задача не найдена.\n"; return; }

    string now = nowTime();
    cout << "Текущая задача:\n";
    tm.printTask(t);
    cout << "\nТекущий P1=" << t.priority
         << ", P2=" << t.calcUrgency(now)
         << ", итоговый=" << t.calcFinalPriority(now) << "\n";

    int newP;
    if (!promptInt("Новый P1 (0..10): ", 0, 10, newP)) return;

    Task nv = t;
    nv.priority = newP;
    string err;
    if (!tm.update(id, nv, err)) { cout << "Ошибка: " << err << "\n"; return; }
    cout << "Приоритет задачи изменён.\n";
    if (tm.isInHeap(id))
        cout << "Ключ в куче обновлён.\n";
    else
        cout << "Задача не в куче — ключ обновится при добавлении в кучу.\n";
}

void cmdHeap(TaskManager& tm) {
    while (true) {
        int c = chooseFromMenu("Куча приоритетов:", {
            "Показать в порядке приоритета",
            "Следующая задача (top, не извлекая)",
            "Извлечь следующую (pop)",
            "Добавить задачу в кучу",
            "Удалить задачу из кучи (с выбором)",
            "Изменить приоритет задачи",
            "Назад"
        });
        if (!c || c == 7) return;

        if (c == 1) {
            tm.printByPriority();
        } else if (c == 2) {
            int id;
            if (!tm.topPriority(id)) {
                cout << "Куча пуста.\n";
            } else {
                const Task* t = tm.findByIdPtr(id);
                if (t) { cout << "Следующая задача:\n"; tm.printTask(*t); }
            }
        } else if (c == 3) {
            int id;
            if (!tm.popTop(id)) {
                cout << "Куча пуста.\n";
            } else {
                const Task* t = tm.findByIdPtr(id);
                if (t) {
                    cout << "Извлечена задача:\n";
                    tm.printTask(*t);
                    cout << "\n(извлечена из кучи; чтобы вернуть — 'Добавить задачу в кучу')\n";
                }
            }
        } else if (c == 4) {
            cmdHeapAdd(tm);
        } else if (c == 5) {
            cmdHeapRemove(tm);
        } else if (c == 6) {
            cmdHeapChangePriority(tm);
        }
    }
}

void cmdUndo(TaskManager& tm) {
    string err;
    if (!tm.undo(err)) {
        cout << "Отмена: " << err << "\n";
        return;
    }
    cout << "Последнее действие отменено.\n";
}

void cmdSave(TaskManager& tm) {
    string filename;
    if (!promptNonEmpty("файл для сохранения: ", filename)) return;
    string err;
    if (!tm.save(filename, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
    cout << "Сохранено задач: " << tm.tasks.size() << " → " << filename << "\n";
}

void cmdLoad(TaskManager& tm) {
    string filename;
    if (!promptNonEmpty("файл для загрузки: ", filename)) return;
    if (!tm.tasks.empty()) {
        cout << "Текущий список (" << tm.tasks.size()
             << " задач) будет заменён. Продолжить? (y/n): ";
        string ans;
        if (!getline(cin, ans)) return;
        trimTrailingCR(ans); ans = trim(ans);
        if (ans.empty() || (ans[0] != 'y' && ans[0] != 'Y')) {
            cout << "Загрузка отменена.\n";
            return;
        }
    }
    string err;
    if (!tm.load(filename, err)) {
        cout << "Ошибка: " << err << "\n";
        return;
    }
}

void cmdPlan(TaskManager& tm) {
    int budget;
    if (!promptPositiveInt("Бюджет (минут): ", budget)) return;

    string now = nowTime();

    // вызов ДП
    PlanResult dp = planDP(tm.tasks, budget, now);
    printPlanSummary(dp, "ДП", cout);

    // перебор - если активных =< 20
    int activeCount = 0;
    for (const Task& t : tm.tasks) {
        if (t.status == Status::DONE) continue;
        bool ok = true;
        for (int dep : t.deps) {
            const Task* dt = tm.findByIdPtr(dep);
            if (!dt || dt->status != Status::DONE) { ok = false; break; }
        }
        if (ok) ++activeCount;
    }

    if (activeCount <= 20) {
        cout << "\n";
        PlanResult bf = bruteForcePlan(tm.tasks, budget, now);
        printPlanSummary(bf, "полный перебор", cout);
        if (dp.ok && bf.ok) {
            cout << "\n";
            if (fabs(dp.totalValue - bf.totalValue) > 1e-9)
                cout << "[!] ВНИМАНИЕ: результаты ДП и перебора разошлись! "
                     << "ДП=" << dp.totalValue << ", BF=" << bf.totalValue << "\n";
            else
                cout << "(ДП и перебор совпали: суммарная ценность "
                     << dp.totalValue << ")\n";
        }
    } else {
        cout << "\n(активных задач " << activeCount << " > 20 — перебор не запускался)\n";
    }

    if (dp.ok && !dp.ids.empty()) {
        cout << "\nЗадачи в плане (из ДП):\n";
        for (int id : dp.ids) {
            const Task* t = tm.findByIdPtr(id);
            if (t) { tm.printTask(*t); cout << "\n"; }
        }
        cout << "\n";
    } else if (dp.ok) {
        cout << "\nНи одна задача не вошла в план.\n";
    }
}

// MAIN 

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "Программа управления задачами и планирования.\n";
    cout << "Команда 'help' — список команд, 'exit' — выход.\n\n";

    TaskManager tm;

    cout << "Изменить настройки? (y/n): ";
    string ans;
    if (!getline(cin, ans)) return 0;
    trimTrailingCR(ans);
    ans = trim(ans);
    if (ans == "exit") { cout << "Выход.\n"; return 0; }
    if (!ans.empty() && (ans[0] == 'y' || ans[0] == 'Y')) {
        configureSettings(tm.settings);
        printSettings(tm.settings);
    } else {
        cout << "Используются настройки по умолчанию:\n";
        printSettings(tm.settings);
    }

    while (true) {
        cout << "\n> ";
        string line;
        if (!getline(cin, line)) {
            cout << "\n";
            break;
        }
        trimTrailingCR(line);
        string cmd = trim(line);
        if (cmd.empty()) continue;

        if (cmd == "exit") {
            string err;
            if (!tm.save(AUTOSAVE_FILE, err))
                cout << "Автосохранение не удалось: " << err << "\n";
            else
                cout << "Задачи автосохранены в '" << AUTOSAVE_FILE << "'.\n";
            cout << "Выход.\n";
            break;
        }
        else if (cmd == "help") printHelp();
        else if (cmd == "add") cmdAdd(tm);
        else if (cmd == "remove") cmdRemove(tm);
        else if (cmd == "update") cmdUpdate(tm);
        else if (cmd == "find") cmdFind(tm);
        else if (cmd == "list") tm.listAll();
        else if (cmd == "category") cmdCategory(tm);
        else if (cmd == "status") cmdStatus(tm);
        else if (cmd == "sort") cmdSort(tm);
        else if (cmd == "search") cmdSearch(tm);
        else if (cmd == "heap") cmdHeap(tm);
        else if (cmd == "undo") cmdUndo(tm);
        else if (cmd == "save") cmdSave(tm);
        else if (cmd == "load") cmdLoad(tm);
        else if (cmd == "plan") cmdPlan(tm);
        else if (cmd == "settings") configureSettings(tm.settings);
        else cout << "Неизвестная команда: '" << cmd << "'. Введите 'help'.\n";
    }
    return 0;
}