#pragma once
#include <vector>
#include <map>
#include <set>
#include <string>
#include <iostream>
#include <sstream>
#include <functional>
#include "Task.h"
#include "DataStructures.h"
#include "Utils.h"
#include "Sortings.h"
#include "Settings.h" 

using namespace std;

struct UndoAction { // одно отменяемое действие (стек истории)
    enum class Type { ADD, REMOVE, UPDATE };
    Type type = Type::ADD;
    int id = 0;
    Task oldValue; // REMOVE / UPDATE: старая версия задачи (сохранять тут)
};

enum class SortKey { PRIORITY, DEADLINE, DURATION }; // ключ сортировки задач

inline string sortKeyName(SortKey k) { // выхов сортировки
    switch (k) {
        case SortKey::PRIORITY: return "по приоритету";
        case SortKey::DEADLINE: return "по сроку";
        case SortKey::DURATION: return "по длительности";
    }
    return "?";
}

class TaskManager { // контейнер задач
public:
    vector<Task> tasks;
    map<int, size_t> idIndex;
    Stack<UndoAction> history;
    BinaryHeap<HeapEntry> heap;
    Settings settings;

    bool add(const Task& t, string& error) { // добавить задачу
        if (!validateTask(t, true, error)) return false;

        string dummy;
        if (!doAdd(t, dummy)) return false;

        UndoAction a;
        a.type = UndoAction::Type::ADD; // запись в историю
        a.id = t.id;
        a.oldValue = t;
        recordUndo(a);

        syncHeap();
        return true;
    }

    bool remove(int id, string& error) { // удалить задачу
        Task old;
        if (!findById(id, old)) {
            error = "задача с id=" + to_string(id) + " не найдена";
            return false;
        }

        string dummy;
        if (!doRemove(id, dummy)) return false;

        UndoAction a;
        a.type = UndoAction::Type::REMOVE; // запись в историю
        a.id = id;
        a.oldValue = old;
        recordUndo(a);

        syncHeap();
        return true;
    }

    bool update(int id, const Task& newValue, string& error) { // обновить задачу
        Task old;
        if (!findById(id, old)) {
            error = "задача с id=" + to_string(id) + " не найдена";
            return false;
        }

        Task nv = newValue;
        nv.id = id;   // id не меняем
        if (!validateTask(nv, false, error)) return false;

        string dummy;
        if (!doUpdate(id, nv, dummy)) return false;

        UndoAction a;
        a.type = UndoAction::Type::UPDATE; // запись в историю
        a.id = id;
        a.oldValue = old;
        recordUndo(a);

        syncHeap();
        return true;
    }

    bool undo(string& error) { // отменить последнее действие
        UndoAction act;
        if (!history.pop(act)) {
            error = "нечего отменять (история пуста)";
            return false;
        }

        bool ok = false;
        string dummy;
        if (act.type == UndoAction::Type::ADD) { // отменить добавление = удалить задачу
            ok = doRemove(act.id, dummy);
        }
        else if (act.type == UndoAction::Type::REMOVE) { // отменить удаление = вернуть задачу
            ok = doAdd(act.oldValue, dummy);
        }
        else if (act.type == UndoAction::Type::UPDATE) { // отменить изменение = вернуть старую версию
            ok = doUpdate(act.id, act.oldValue, dummy);
        }

        if (!ok) { // не удалось - вернуть действие обратно в историю для повторной попытки
            history.push(act);
            error = "не удалось отменить действие: " + dummy;
            return false;
        }

        syncHeap();
        return true;
    }

    bool findById(int id, Task& out) const { // поиск задачи по ид
        auto it = idIndex.find(id);
        if (it == idIndex.end()) return false;
        out = tasks[it->second];
        return true;
    }

    const Task* findByIdPtr(int id) const { // поиск задачи по ид, возврат указателя
        auto it = idIndex.find(id);
        if (it == idIndex.end()) return nullptr;
        return &tasks[it->second];
    }

    void listAll(ostream& os = cout) const { // напечатать все задачи в порядке добавления
        if (tasks.empty()) { 
            os << "Задач нет.\n";
            return;
        }
        for (const Task& t : tasks) { // не отсортированный порядок
            printTask(t, os);
            os << "\n";
        }
    }

    vector<Task> byCategory(const string& cat) const { // фильтр по точному совпадению категории
        vector<Task> res;
        for (const Task& t : tasks)
            if (t.category == cat) res.push_back(t);
        return res;
    }

    vector<Task> byStatus(Status s) const { // фильтр по статусу
        vector<Task> res;
        for (const Task& t : tasks)
            if (t.status == s) res.push_back(t);
        return res;
    }

    void printTask(const Task& t, ostream& os = cout, bool showOverdueMarker = true) const {
        string now = nowStr(); // красивая печать одной задачи
        os << "[#" << t.id << "] " << t.name;
        if (showOverdueMarker && t.isOverdue(now)) os << "  [ПРОСРОЧЕНО]";
        os << "\n";
        os << "  Категория:   " << (t.category.empty() ? "(не задана)" : t.category) << "\n";
        os << "  Приоритет:   P1=" << t.priority << ", P2=" << t.calcUrgency(now)
           << ", итоговый=" << t.calcFinalPriority(now) << "\n";
        os << "  Длительность: " << t.durationMin << " мин\n";
        os << "  Дедлайн:     " << t.deadline << "\n";
        os << "  Статус:      " << statusToString(t.status) << "\n";
        os << "  Зависимости: ";
        if (t.deps.empty()) os << "(нет)";
        else {
            for (size_t i = 0; i < t.deps.size(); ++i) {
                if (i) os << ", ";
                os << t.deps[i];
            }
        }
        os << "\n";
        if (!t.description.empty())
            os << "  Описание:    " << t.description << "\n";
    }

    vector<Task> sortTasks(SortKey key) const { // возврат отсортиваронной копии 
        vector<Task> copy = tasks;
        string now = nowStr();

        if (key == SortKey::PRIORITY) { 
            if (settings.sortByFormulaPriority) {
                mergeSort(copy, [&](const Task& a, const Task& b) {
                    double pa = a.calcFinalPriority(now);
                    double pb = b.calcFinalPriority(now);
                    if (pa != pb) return pa > pb;
                    return a.id < b.id;
                });
            } else {
                mergeSort(copy, [](const Task& a, const Task& b) { // mergeSort (стабильная, O(n log n), много равных значений)
                    if (a.priority != b.priority) return a.priority > b.priority;
                    return a.id < b.id;
                });
            }
        }
        else if (key == SortKey::DEADLINE) { // quickSort (уникальные строки, cache-friendly)
            quickSort(copy, [](const Task& a, const Task& b) {
                if (a.deadline != b.deadline) return a.deadline < b.deadline;
                return a.id < b.id;
            });
        }
        else {
            mergeSort(copy, [](const Task& a, const Task& b) { // mergeSort (много равных значений)
                if (a.durationMin != b.durationMin) return a.durationMin < b.durationMin;
                return a.id < b.id;
            });
        }
        return copy;
    }

    bool topPriority(int& outId) const { // просмотр макс задачи в куче
        HeapEntry e;
        if (!heap.peek(e)) return false;
        outId = e.id;
        return true;
    }

    bool popTop(int& outId) { // извлеч макс задачу из кучи
        HeapEntry e;
        if (!heap.pop(e)) return false;
        outId = e.id;
        heapSuppressed.insert(e.id); // запомнить, чтобы можно было вернуть
        return true;
    }

    void rebuildPriorityHeap() { rebuildHeap(); } // перестроить кучу

    bool isInHeap(int id) const { // есть ли задача в куче по ид
        for (const HeapEntry& e : heap.rawData())
            if (e.id == id) return true;
        return false;
    }

    vector<int> heapCandidates() const { // список ид задач которые можно добавить в кучу
        vector<int> res;
        for (const Task& t : tasks) {
            if (t.status == Status::DONE) continue;
            if (!dependenciesSatisfied(t)) continue;
            if (isInHeap(t.id)) continue;
            res.push_back(t.id);
        }
        return res;
    }

    bool heapAdd(int id, string& error) { // добавить задачу по ид в кучу
        Task t;
        if (!findById(id, t)) {
            error = "задача с id=" + to_string(id) + " не найдена";
            return false;
        }
        if (t.status == Status::DONE) {
            error = "задача id=" + to_string(id) + " уже DONE";
            return false;
        }
        if (!dependenciesSatisfied(t)) {
            error = "не все зависимости задачи id=" + to_string(id) + " выполнены (нужны DONE)";
            return false;
        }
        if (isInHeap(id)) {
            error = "задача id=" + to_string(id) + " уже в куче";
            return false;
        }
        heapSuppressed.erase(id);
        syncHeap();
        if (!isInHeap(id)) {
            error = "не удалось добавить задачу id=" + to_string(id) + " в кучу";
            return false;
        }
        return true;
    }

    bool heapRemove(int id, string& error) { // убрать задачу по ид из кучи
        if (!isInHeap(id)) {
            error = "задача id=" + to_string(id) + " не в куче";
            return false;
        }
        heapSuppressed.insert(id);
        syncHeap();
        return true;
    }    

    void printByPriority(ostream& os = cout) const { // печать задач из кучи по убыванию приоритета
        if (heap.empty()) {
            os << "Куча пуста. Добавьте задачи через меню кучи "
               << "('Добавить задачу в кучу') или проверьте зависимости/статусы.\n";
            return;
        }

        BinaryHeap<HeapEntry> copy = heap;
        vector<Task> overdue, normal;
        string now = nowStr();
        HeapEntry e;
        while (copy.pop(e)) { // вытаскивание с копии по одной
            const Task* t = findByIdPtr(e.id);
            if (!t) continue;
            if (t->isOverdue(now)) overdue.push_back(*t);
            else                   normal.push_back(*t);
        }

        if (!overdue.empty()) {
            os << "=== ПРОСРОЧЕННЫЕ ЗАДАЧИ (" << overdue.size() << ") ===\n";
            for (const Task& t : overdue) {
                printTask(t, os, false);   // без маркера — тут избыточен
                os << "\n";
            }
        }
        if (!normal.empty()) {
            if (!overdue.empty()) os << "\n";
            os << "=== АКТУАЛЬНЫЕ ЗАДАЧИ (" << normal.size() << ") ===\n";
            for (const Task& t : normal) {
                printTask(t, os);
                os << "\n";
            }
        }
    }

    vector<int> findByText(const string& query) const { // поиск подстроки в имени + описании
        vector<int> res;
        if (query.empty()) return res;

        string q = query;
        toLowerUTF8(q); // без учета регистра

        for (const Task& t : tasks) {
            string hay = t.name + " " + t.description;
            toLowerUTF8(hay);

            vector<int> pos = searchByAlgo(hay, q, settings.stringAlgo);
            if (!pos.empty()) res.push_back(t.id);
        }
        return res;
    }

    bool load(const string& filename, string& error) { // закгрузка задач из файла
        error.clear();

        ifstream fin(filename);
        if (!fin.is_open()) {
            error = "не удалось открыть файл '" + filename + "'";
            return false;
        }

        vector<string> lines;
        string line;
        while (getline(fin, line)) { // чтение строк
            trimTrailingCR(line);
            lines.push_back(line);
        }
        if (fin.bad()) {
            error = "ошибка чтения файла '" + filename + "'";
            return false;
        }

        if (!lines.empty() && lines[0].size() >= 3 && // удаление ненужных символвов в начале
            (unsigned char)lines[0][0] == 0xEF &&
            (unsigned char)lines[0][1] == 0xBB &&
            (unsigned char)lines[0][2] == 0xBF) {
            lines[0].erase(0, 3);
        }

        vector<vector<string>> blocks;
        vector<string> cur;
        for (const string& l : lines) { // разбить на блоки
            if (trim(l).empty()) {
                if (!cur.empty()) { blocks.push_back(cur); cur.clear(); }
            } else {
                cur.push_back(l);
            }
        }
        if (!cur.empty()) blocks.push_back(cur);

        vector<vector<string>> taskBlocks; // отбросить блоки коментариев
        for (auto& bl : blocks) { 
            bool onlyComments = true;
            for (const string& l : bl) {
                string t = trim(l);
                if (!t.empty() && t[0] != '#') { onlyComments = false; break; }
            }
            if (!onlyComments) taskBlocks.push_back(bl);
        }
        blocks = std::move(taskBlocks);

        {
            vector<vector<string>> taskBlocks; // отбросить блоки коментариев
            for (auto& bl : blocks) {
                bool onlyComments = true;
                for (const string& l : bl) {
                    string t = trim(l);
                    if (!t.empty() && t[0] != '#') { onlyComments = false; break; }
                }
                if (!onlyComments) taskBlocks.push_back(bl);
            }
            blocks = std::move(taskBlocks);
        }

        tasks.clear(); // очистить состония 
        idIndex.clear();
        history.clear();
        heap.clear();

        struct Candidate { // пропущенные блоки
            int blockIndex;
            Task task;
            vector<string> raw;
        };
        vector<Candidate> cand;
        int skipped = 0;

        for (size_t bi = 0; bi < blocks.size(); ++bi) { // парсинг блоков
            string perr;
            auto opt = Task::fromBlockLines(blocks[bi], perr);
            if (!opt) {
                ++skipped;
                cout << "Пропущен блок #" << (bi + 1) << ": " << perr << "\n";
                cout << "  Содержимое блока:\n";
                for (const string& l : blocks[bi]) cout << "    " << l << "\n";
                continue;
            }
            cand.push_back({(int)(bi + 1), *opt, blocks[bi]});
        }

        {
            map<int, bool> seen;
            vector<Candidate> filtered;
            for (auto& c : cand) { // парсинг блоков дубликатов
                if (seen.count(c.task.id)) {
                    ++skipped;
                    cout << "Пропущен блок #" << c.blockIndex
                         << ": id=" << c.task.id << " уже встречался выше\n";
                    cout << "  Содержимое блока:\n";
                    for (const string& l : c.raw) cout << "    " << l << "\n";
                    continue;
                }
                seen[c.task.id] = true;
                filtered.push_back(c);
            }
            cand = std::move(filtered);
        }

        bool changed = true;
        while (changed) { // самозависимость + несуществующие зависимости
            changed = false;
            map<int, bool> byId;
            for (const auto& c : cand) byId[c.task.id] = true;

            vector<Candidate> filtered;
            for (auto& c : cand) {
                bool bad = false;
                string reason;
                for (int d : c.task.deps) {
                    if (d == c.task.id) {
                        bad = true;
                        reason = "зависимость от самой себя";
                        break;
                    }
                    if (!byId.count(d)) {
                        bad = true;
                        reason = "dep id=" + to_string(d) + " не существует";
                        break;
                    }
                }
                if (bad) {
                    ++skipped;
                    cout << "Пропущен блок #" << c.blockIndex << ": " << reason << "\n";
                    cout << "  Содержимое блока:\n";
                    for (const string& l : c.raw) cout << "    " << l << "\n";
                    changed = true;
                } else {
                    filtered.push_back(c);
                }
            }
            cand = std::move(filtered);
        }

        {
            vector<Task> candTasks; // циклы зависимости
            candTasks.reserve(cand.size());
            for (const auto& c : cand) candTasks.push_back(c.task);

            vector<Candidate> filtered;
            for (auto& c : cand) {
                string cerr;
                if (hasCycleIn(c.task.id, c.task.deps, candTasks, cerr)) {
                    ++skipped;
                    cout << "Пропущен блок #" << c.blockIndex
                         << ": " << cerr << "\n";
                    cout << "  Содержимое блока:\n";
                    for (const string& l : c.raw) cout << "    " << l << "\n";
                    continue;
                }
                filtered.push_back(c);
            }
            cand = std::move(filtered);
        }

        for (auto& c : cand) { // загрузить оставшиеся 
            tasks.push_back(c.task);
            idIndex[c.task.id] = tasks.size() - 1;
        }

        rebuildHeap(); // построение кучи из доступных данных

        cout << "Загружено задач: " << tasks.size();
        if (skipped > 0) cout << " (пропущено блоков: " << skipped << ")";
        cout << "\n";
        return true;
    }

    bool save(const string& filename, string& error) const { // сохранить в файл в формате
        error.clear();

        ofstream fout(filename);
        if (!fout.is_open()) {
            error = "не удалось открыть файл '" + filename + "' для записи";
            return false;
        }

        fout << "# version 1\n";
        fout << "# Одна задача — один блок, блоки разделены пустой строкой\n\n";

        for (size_t i = 0; i < tasks.size(); ++i) {
            vector<string> bl = tasks[i].toBlockLines();
            for (const string& l : bl) fout << l << "\n";
            if (i + 1 < tasks.size()) fout << "\n";
        }

        if (!fout.good()) {
            error = "ошибка записи в '" + filename + "'";
            return false;
        }
        return true;
    }

private:

    static const size_t MAX_HISTORY = 100; // ограничение глубины истории

    set<int> heapSuppressed; // задачи, вручную убранные из кучи

    static string nowStr() { return nowTime(); } // обертка, не завис от объекта

    void rebuildIdIndex() { // пересобрать idIndex по текущем задачам
        idIndex.clear();
        for (size_t i = 0; i < tasks.size(); ++i)
            idIndex[tasks[i].id] = i;
    }

    vector<int> findDependents(int id) const { // возврат ид всех задач зависящих от ид
        vector<int> res;
        for (const Task& t : tasks) {
            if (t.id == id) continue;
            for (int d : t.deps)
                if (d == id) { res.push_back(t.id); break; }
        }
        return res;
    }

    bool validateTask(const Task& t, bool checkIdUnique, string& error) const { // проверки корректности
        if (t.id <= 0) {
            error = "id должен быть > 0";
            return false;
        }
        if (checkIdUnique && idIndex.count(t.id)) {
            error = "задача с id=" + to_string(t.id) + " уже существует";
            return false;
        }
        if (t.name.empty()) {
            error = "name не может быть пустым";
            return false;
        }
        if (t.priority < PRIORITY_MIN || t.priority > PRIORITY_MAX) {
            error = "priority вне [0..10]: " + to_string(t.priority);
            return false;
        }
        if (t.durationMin <= 0) {
            error = "duration должен быть > 0";
            return false;
        }
        if (!isValidDeadline(t.deadline)) {
            error = "некорректный deadline: '" + t.deadline + "' (ожидается YYYY-MM-DD HH:MM)";
            return false;
        }
        for (int dep : t.deps) {
            if (dep <= 0) {
                error = "dep должен быть > 0: " + to_string(dep);
                return false;
            }
            if (dep == t.id) {
                error = "задача не может зависеть от самой себя (id=" + to_string(dep) + ")";
                return false;
            }
            if (!idIndex.count(dep)) {
                error = "dep не существует: id=" + to_string(dep);
                return false;
            }
        }
        if (hasCycleIn(t.id, t.deps, tasks, error)) return false;
        return true;
    }

    bool doAdd(const Task& t, string& error) { // добавление без валидации (для add)
        if (idIndex.count(t.id)) {
            error = "id=" + to_string(t.id) + " уже занят";
            return false;
        }
        tasks.push_back(t);
        idIndex[t.id] = tasks.size() - 1;
        return true;
    }

    bool doRemove(int id, string& error) { // удаление без ваидации (для remove и undo)
        auto it = idIndex.find(id);
        if (it == idIndex.end()) {
            error = "задача с id=" + to_string(id) + " не найдена";
            return false;
        }
        vector<int> depsOn = findDependents(id);
        if (!depsOn.empty()) {
            error = "на задачу id=" + to_string(id) + " ссылаются: ";
            for (size_t i = 0; i < depsOn.size(); ++i) {
                if (i) error += ", ";
                error += "id=" + to_string(depsOn[i]);
            }
            error += ". Сначала уберите эти зависимости (update).";
            return false;
        }
        tasks.erase(tasks.begin() + it->second);
        rebuildIdIndex();
        return true;
    }

    bool doUpdate(int id, const Task& newValue, string& error) { // изменение без валидации (для update и undo)
        auto it = idIndex.find(id);
        if (it == idIndex.end()) {
            error = "задача с id=" + to_string(id) + " не найдена";
            return false;
        }
        tasks[it->second] = newValue;
        return true;
    }

    void recordUndo(const UndoAction& a) { // пуш действия в стек истории
        if (history.size() >= MAX_HISTORY) { // стек полон - выброс самого старого
            history.dropOldest();
        }
        history.push(a);
    }

    void rebuildHeap() { // пересбор кучи с учетом фильтров
        heapSuppressed.clear();
        syncHeap();
    }

    void syncHeap() { // не DONE, deps выполнены, не в heapSuppressed
        string now = nowStr();
        vector<HeapEntry> entries;
        entries.reserve(tasks.size());
        for (const Task& t : tasks) {
            if (t.status == Status::DONE) continue;
            if (!dependenciesSatisfied(t)) continue;
            if (heapSuppressed.count(t.id)) continue;
            entries.push_back({effectivePriority(t, now), t.id});
        }
        heap.buildFrom(entries);
    }

    bool dependenciesSatisfied(const Task& t) const { // все deps задачи имеют status == DONE
        for (int dep : t.deps) {
            auto it = idIndex.find(dep);
            if (it == idIndex.end()) return false; // dep не существует
            const Task& dt = tasks[it->second];
            if (dt.status != Status::DONE) return false; // dep не выполнен
        }
        return true;
    }

    double effectivePriority(const Task& t, const string& now) const { // ключ для кучи
        return t.calcFinalPriority(now);
    }

    static bool hasCycleIn(int taskId, const vector<int>& newDeps,
                           const vector<Task>& allTasks, string& error) { // DFS-проверка цикла в зависимостях
        map<int, const vector<int>*> depsById;
        for (const Task& t : allTasks) depsById[t.id] = &t.deps;

        map<int, bool> visiting; // в стеке рекурсии (серые)
        map<int, bool> visited; // уже проверены (чёрные)

        function<bool(int, bool)> dfs = [&](int cur, bool isRoot) -> bool {
            if (visited[cur]) return false;
            if (visiting[cur]) {
                error = "цикл в зависимостях (повторный вход в id=" + to_string(cur) + ")";
                return true;
            }
            visiting[cur] = true;

            vector<int> deps;
            if (isRoot) {
                deps = newDeps;
            } else {
                auto it = depsById.find(cur);
                if (it != depsById.end()) deps = *(it->second);
            }

            for (int d : deps) {
                if (d == taskId) {
                    error = "цикл в зависимостях: id=" + to_string(taskId) + " -> ... -> id=" + to_string(d);
                    return true;
                }
                if (dfs(d, false)) return true;
            }

            visiting[cur] = false;
            visited[cur] = true;
            return false;
        };

        return dfs(taskId, true);
    }
};