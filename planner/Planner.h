#pragma once
#include <vector>
#include <map>
#include <string>
#include <iostream>
#include <chrono>
#include <iomanip>
#include <cmath>
#include <cstddef>
#include <algorithm>
#include "Task.h" 

using namespace std;

struct PlanResult { // результаты планирования
    vector<int> ids;
    int totalDuration = 0;
    int budgetMin = 0;
    double totalValue = 0.0;
    size_t statesChecked = 0;
    double elapsedMs = 0.0;
    bool ok = true;
    string error;
};

// ВСПОМОГАТЕЛЬНЫЕ

namespace planner_detail {

inline bool depsDone(const Task& t, const map<int, const Task*>& byId) { // все зависимости задачи выполнены
    for (int dep : t.deps) {
        auto it = byId.find(dep);
        if (it == byId.end()) return false;
        if (it->second->status != Status::DONE) return false;
    }
    return true;
}

inline vector<const Task*> filterAvailable(const vector<Task>& tasks) { // отбор задач которые можно планировать
    map<int, const Task*> byId;
    for (const Task& t : tasks) byId[t.id] = &t;

    vector<const Task*> res;
    for (const Task& t : tasks) { // не-DONE и все deps DONE
        if (t.status == Status::DONE) continue;
        if (!depsDone(t, byId)) continue;
        res.push_back(&t);
    }
    return res;
}

inline int valueTimes10(const Task& t, const string& nowStr) { // ценность задачи добл -> целое
    return (int)llround(t.calcValue(nowStr) * 10.0);
}

} // namespace planner_detail

// ПОЛНЫЙ ПЕРЕБОР

// полный перебор подмножеств (для n ≤ 20)
inline PlanResult bruteForcePlan(const vector<Task>& tasks, int budgetMin, const string& nowStr) {
    using clk = chrono::steady_clock; // таймер
    auto t0 = clk::now();

    PlanResult r;
    r.budgetMin = budgetMin;

    if (budgetMin <= 0) { // проверка бюджета
        r.ok = false;
        r.error = "бюджет должен быть > 0 (получено " + to_string(budgetMin) + ")";
        return r;
    }

    vector<const Task*> active = planner_detail::filterAvailable(tasks);
    int n = (int)active.size(); // фильтр

    if (n > 20) { // ограничение
        r.ok = false;
        r.error = "полный перебор невозможен: " + to_string(n) + " активных задач > 20 (2^n подмножеств)";
        return r;
    }

    vector<int> dur(n), val10(n); // предвычисление времени и ценности 
    for (int i = 0; i < n; ++i) { // тип таблица готовых знач
        dur[i] = active[i]->durationMin;
        val10[i] = planner_detail::valueTimes10(*active[i], nowStr);
    }

    unsigned long long totalMasks = 1ULL << n; // маски
    int bestVal10 = 0;
    int bestDur = 0;
    unsigned long long bestMask = 0;

    for (unsigned long long mask = 0; mask < totalMasks; ++mask) { // перебор масок
        long long td = 0;
        int tv = 0;
        for (int i = 0; i < n; ++i)
            if (mask & (1ULL << i)) { td += dur[i]; tv += val10[i]; }

        if (td > budgetMin) continue; // время больше бюджета - пропуск подмножества

        if (tv > bestVal10 || (tv == bestVal10 && (int)td < bestDur)) {
            bestVal10 = tv;
            bestDur = (int)td;
            bestMask  = mask;
        }
    }

    for (int i = 0; i < n; ++i) // восстановление и заполнение результата
        if (bestMask & (1ULL << i)) r.ids.push_back(active[i]->id);

    r.totalDuration = bestDur;
    r.totalValue = bestVal10 / 10.0;
    r.statesChecked = (size_t)totalMasks;

    auto t1 = clk::now();
    r.elapsedMs = chrono::duration<double, milli>(t1 - t0).count(); // замер времени
    return r;
}

// ДИНМИЧЕСКОЕ ПРОГРАММИРОВАНИЕ

// ДП задачо о рюкзаке 
inline PlanResult planDP(const vector<Task>& tasks, int budgetMin, const string& nowStr) {
    using clk = chrono::steady_clock; // таймер
    auto t0 = clk::now();

    PlanResult r; // бюджет времнеи
    r.budgetMin = budgetMin;

    if (budgetMin <= 0) { 
        r.ok = false;
        r.error = "бюджет должен быть > 0 (получено " + to_string(budgetMin) + ")";
        return r;
    }

    vector<const Task*> active = planner_detail::filterAvailable(tasks); // фильтры DONE и зависимиости
    int n = (int)active.size(); 

    long long cells = (long long)(n + 1) * ((long long)budgetMin + 1); // защита от огромной таблицы
    const long long MAX_DP_CELLS = 5'000'000;
    if (cells > MAX_DP_CELLS) {
        r.ok = false;
        r.error = "таблица ДП слишком велика: (n+1)*(T+1) = " + to_string(cells) + " > " + to_string(MAX_DP_CELLS);
        return r;
    }

    vector<int> dur(n), val10(n); // предвычисление
    for (int i = 0; i < n; ++i) { 
        dur[i] = active[i]->durationMin; // длительность
        val10[i] = planner_detail::valueTimes10(*active[i], nowStr); // ценность
    }

    struct Cell { int val10; int dur; }; // содержимое ячейки таблицы ДП (ценность, время)

    auto better = [](const Cell& a, const Cell& b) { // а лучше б 
        if (a.val10 != b.val10) return a.val10 > b.val10;
        return a.dur < b.dur;
    };

    vector<vector<Cell>> dp(n + 1, vector<Cell>(budgetMin + 1, {0, 0})); // таблица ДП

    for (int i = 1; i <= n; ++i) { // заполнение таблицы
        int w = dur[i - 1];
        int v = val10[i - 1];
        for (int t = 0; t <= budgetMin; ++t) { // реккурентное соотношение
            Cell notTake = dp[i - 1][t]; // не брать i-ую задачу
            Cell take = notTake;
            if (t >= w) { // берем i-ую если лезет, берем лучшую до нее при остатке бюджета
                take.val10 = dp[i - 1][t - w].val10 + v;
                take.dur = dp[i - 1][t - w].dur + w;
            }
            if (t >= w && better(take, notTake)) dp[i][t] = take; // выбираем это
            else dp[i][t] = notTake; // если notTake - задача не берется
        }
    }

    vector<int> chosen; // восстановление оптимального набора
    int t = budgetMin;
    for (int i = n; i >= 1; --i) { // проход с конца 
        if (dp[i][t].val10 != dp[i - 1][t].val10 || dp[i][t].dur != dp[i - 1][t].dur) {
            chosen.push_back(active[i - 1]->id);
            t -= dur[i - 1];
        } // dp[i][t] отличается от dp[i-1][t] - задача i-ая взята, добавить ее ид, уменьш оставшийся бюджет
    }
    reverse(chosen.begin(), chosen.end()); // для порядка по возрастанию индекса

    r.ids = chosen; // заполненеи результата список ид
    r.totalDuration = dp[n][budgetMin].dur; // время сумм
    r.totalValue = dp[n][budgetMin].val10 / 10.0; // ценность
    r.statesChecked = (size_t)cells; // рассмотренных ячеек

    auto t1 = clk::now();
    r.elapsedMs = chrono::duration<double, milli>(t1 - t0).count();
    return r;
}

// ПЕЧАТЬ СВОДКИ

inline void printPlanSummary(const PlanResult& r,const string& algoLabel, ostream& os = cout) {
    if (!r.ok) { // обработка отказа
        os << "Планирование не выполнено: " << r.error << "\n";
        return;
    }

    ostream::fmtflags oldFlags = os.flags(); // восстановление флагов для след раза
    streamsize oldPrec  = os.precision();

    os << "=== ПЛАН (" << algoLabel << ") ===\n";
    os << "Бюджет:                " << r.budgetMin << " мин\n";
    os << "Выбрано задач:         " << r.ids.size() << "\n";
    os << "Суммарное время:       " << r.totalDuration << " мин\n";
    os << "Суммарная ценность:    " << fixed << setprecision(2) << r.totalValue << "\n";
    os << "Рассмотрено состояний: " << r.statesChecked << "\n";
    os << "Время выполнения:      " << setprecision(3) << r.elapsedMs << " мс\n";

    os.flags(oldFlags);
    os.precision(oldPrec);
}