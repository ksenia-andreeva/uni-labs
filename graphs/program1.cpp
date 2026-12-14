#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <string>
#include <vector>
#include <chrono>
#include <string_view>
#include <optional>
#include <stdexcept>
#include <queue>
#include <map>
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <iomanip>

using namespace std;

// Реализовать консольное приложение со следующими параметрами: 
// 	[обязательный параметр] имя входного файла; 
// 	имя выходного задаётся после ключа -o. Если данный ключ не указан, пишется в файл по умолчанию (ans.txt).

// Часть 1.
// Входной файл: граф, являющийся транспортной сетью. 
// Граф задаётся либо матрицей смежности, либо списком смежности — выбрать в зависимости от варианта (в зависимости от чётности номера по списку – нечётный / чётный).
// Необходимо найти максимальный поток в сети, реализовав соответствующую версию алгоритма Форда-Фалкерсона.
// Выходной файл: текстовый файл, в котором указывается:
// 	источник и сток;
// 	суммарная величина потока;
// 	список рёбер, величина потока на каждом ребре и пропускная способность для каждого ребра.

// Часть 2.
// Входной файл: карта, заданную в виде двумерной матрицы, представляющая собой строки со значениями «высот», разделёнными пробелами. Высота 0 означает, что прохода нет.
// После обязательного ключа -a через пробел указываются координаты точки начала пути. После ключа -b – координаты точки конца пути.
// По варианту (в зависимости от чётности номера по списку) реализовать следующие алгоритмы:
// 1.	Дейкстры и A* (с эвристикой Чебышева); 
// 2.	A* (с Евклидовой и Манхэттенской эвристиками).
// Выходной файл: представляет собой текстовый файл, в котором для каждого из двух алгоритмов указывается:
// 	длина найденного пути,
// 	вершины, составляющие путь,
// 	процент просмотренных вершин от общего числа вершин в графе,
// 	время выполнения алгоритма.

// Часть 3.
// Входной файл: граф, заданный в виде матрицы смежности или списка рёбер.
// Проверить, является ли граф двудольным, и для двудольного графа найти максимальное паросочетание.
// Выходной файл: текстовый файл, в котором указано:
// 	является ли граф двудольным;
// 	число паросочетаний (для двудольного графа);
// 	размер максимального паросочетания (для двудольного графа);
// 	ребра, входящие в паросочетание (для двудольного графа).


struct Edge { // вспомогательный тип - ребро 
    string from;
    string to;
    int weight;
};

namespace common { // общие типы и утилиты
    struct Point { // координаты
        int row = 0;
        int col = 0;

        bool operator>(const Point& other) const { // оператор сравнения больше
            if (row != other.row) return row > other.row; // сравн строка
            return col > other.col; // столбец
        }
        bool operator<(const Point& other) const { // оператор сравнения меньше
            if (row != other.row) return row < other.row;
            return col < other.col;
        }
    };

    class Timer { // засекание времени выполнения функции вывод в миллисекундах
    public:
        Timer() : start_(chrono::steady_clock::now()) {} // монотонные часы

        double ms() const {
            auto now = chrono::steady_clock::now();
            auto dur = now - start_;
            return chrono::duration<double, milli>(dur).count();
        }

    private:
        chrono::steady_clock::time_point start_;
    };

    ifstream openIn(const string& path) { // открытие входного файла
        ifstream f(path);
        if (!f) throw runtime_error("Cannot open input file: " + path);
        return f;
    }

    ofstream openOut(const string& path) { // создание выходного файла
        ofstream f(path);
        if (!f) throw runtime_error("Cannot open output file: " + path);
        return f;
    }
}

namespace part1 {
    class FlowNetwork { // транспортная сеть 
    public:
        int n;
        vector<vector<int>> capacity; // пропускная способность трубы [u][v]
        vector<vector<int>> flow; // текущий поток по ребру
        
        int source = -1, sink = -1; // индексы вершин стока и истока

        bool loadMatrix(const string& path) { // нахождение стока и истока (да, нет)
            ifstream in = common::openIn(path); 
            in >> n;
            
            capacity.assign(n, vector<int>(n, 0)); // заполнение нулями
            flow.assign(n, vector<int>(n, 0));
            
            for (int i = 0; i < n; ++i) { // чтение матрицы смежностей
                for (int j = 0; j < n; ++j) {
                    in >> capacity[i][j]; // заполненеи пропускных способностей
                }
            }

            source = -1;
            sink = -1;

            for (int i = 0; i < n; ++i) { // поиск стока и истока
                int outDegree = 0;
                int inDegree = 0;
                for (int j = 0; j < n; ++j) {
                    if (capacity[i][j] > 0) outDegree++; // есть ребро из i в j
                    if (capacity[j][i] > 0) inDegree++;  // есть ребро из j в i
                }

                if (inDegree == 0 && outDegree > 0 && source == -1) { // исток если входящих нет, исходящие есть
                    source = i;
                }
                if (outDegree == 0 && inDegree > 0 && sink == -1) { // сток если исходящих нет, входящие есть
                    sink = i;
                }
            }

            if (source != -1 && sink != -1) { // если нашлись оба - true
                return true;
            } else {
                return false;
            }
        }

        int dfs(int u, int t, int pushed, vector<bool>& visited) { // поиск увеличивающего пути DFS
            if (u == t) return pushed; // вернуть макс объем по уже пройденному пути 
            visited[u] = true; // где уже были

            for (int v = 0; v < n; ++v) { 
                int residual = capacity[u][v] - flow[u][v]; // остаточная пропускная способность
                if (!visited[v] && residual > 0) {
                    int delta = dfs(v, t, min(pushed, residual), visited); // есть ли свободный путь от вершины до стока
                    if (delta > 0) {
                        flow[u][v] += delta; // вперед
                        flow[v][u] -= delta; // назад (ребро отмены действия)
                        return delta;
                    }
                }
            }
            return 0;
        }

        int maxFlow() { // алгоритм Форда-Фалкерсона
            if (source == -1 || sink == -1) return 0; // если нет истока или стока, поток 0

            int totalFlow = 0;
            while (true) { // пока есть пути
                vector<bool> visited(n, false);
                int pushed = dfs(source, sink, numeric_limits<int>::max(), visited); // нахождение макс потока
                if (pushed == 0) break; 
                totalFlow += pushed; // +бутылочное горлышко
            }
            return totalFlow;
        }
    };

    void run(const string& input, const string& output) { //запуск кода
        FlowNetwork net;

        ofstream out = common::openOut(output); // создание файла
        out << "Maximum Flow Analysis. \n";

        if (!net.loadMatrix(input)) { // если нет стока или истока - прервать
            out << "Error: Could not identify Source and/or Sink.\n";
            out << "Max flow: 0\n";
            return; 
        }

        out << "Source: " << net.source << "\n"; // исток
        out << "Sink: " << net.sink << "\n"; // сток

        int max_flow = net.maxFlow(); // максимальный поток 
        out << "Max flow: " << max_flow << "\n";

        if (max_flow == 0) { // если макс поток 0
            out << "Note: No paths found between Source and Sink.\n";} 
        out << "Edges (flow/capacity):\n"; // вывести ребра, величину потока на них и пропускную способность ребер
        for (int u = 0; u < net.n; ++u) {
            for (int v = 0; v < net.n; ++v) {
                if (net.capacity[u][v] > 0) {
                    out << u << " -> " << v 
                        << " : " << net.flow[u][v] << " / " << net.capacity[u][v] << "\n";
                }
            }
        }
        
    }
}

namespace part2 {
    class Grid { // класс для хранения карты
    public:
        int rows = 0; // ряды
        int cols = 0; // столбцы
        vector<vector<int>> heights;

        void load(const string& path) { // загрузка карты из файла
            ifstream in = common::openIn(path);
            string line;
            while (getline(in, line)) { // считывание построчно
                if (line.empty()) continue;
                stringstream ss(line);
                vector<int> row; // один ряд
                int h;
                while (ss >> h) row.push_back(h);
                if (!row.empty()) heights.push_back(row); // карта
            }
            rows = heights.size();
            if (rows > 0) cols = heights[0].size();
        }

        bool isValid(int r, int c) const { // проверка можно ли идти на клетку
            return r >= 0 && r < rows && c >= 0 && c < cols && heights[r][c] != 0;
        } // если 0 или конец карты - нет ходу
        
        int countPassable() const { // подсчет вершин в графе (клеток с не 0)
            int count = 0;
            for (int i = 0; i < rows; ++i)
                for (int j = 0; j < cols; ++j)
                    if (heights[i][j] != 0) count++;
            return count;
        }
    };

    struct Result { // структура для хранения результатов
        int length = -1; // если -1 значит путь не найден
        vector<common::Point> path; 
        int visited = 0; 
        double timeMs = 0;
    };

    // массивы направлений
    const int dr[] = {-1, -1, -1, 0, 0, 1, 1, 1}; // на сколько нужно изменить строку
    const int dc[] = {-1, 0, 1, -1, 1, -1, 0, 1}; // на сколько нужно изменить столбец

// (-1, -1)  (-1, 0)  (-1, 1) типа так это выглядит
// ( 0, -1)  ( 0, 0)  ( 0, 1) в координатах
// ( 1, -1)  ( 1, 0)  ( 1, 1)

    int chebyshev(common::Point a, common::Point b) { // эвристика Чебышева
        return max(abs(a.row - b.row), abs(a.col - b.col));
    }

    // восстановление пути по запомненным предкам
    vector<common::Point> reconstructPath(const vector<vector<common::Point>>& prev, common::Point start, common::Point end) {
        vector<common::Point> path;
        common::Point curr = end;
        while (curr.row != start.row || curr.col != start.col) { // от финиша к старту
            path.push_back(curr); 
            curr = prev[curr.row][curr.col]; 
        }
        path.push_back(start);
        reverse(path.begin(), path.end()); // развернуть 
        return path;
    }

    // АЛГОРИТМ ДЕЙКСТРЫ
    Result dijkstra(const Grid& grid, common::Point start, common::Point end) {
        common::Timer timer; // засекание времени работы функции
        Result res;
        
        // dist минимальное расстояние до клетки
        vector<vector<int>> dist(grid.rows, vector<int>(grid.cols, 1e9));
        // prev предыдущая клетка (откуда пришли)
        vector<vector<common::Point>> prev(grid.rows, vector<common::Point>(grid.cols));
        
        // очередь с приоритетом: {расстояние, координата}
        priority_queue<pair<int, common::Point>, vector<pair<int, common::Point>>, greater<>> pq;
        
        dist[start.row][start.col] = 0; // расстоние от старта до старта = 0
        // dist[start.row][start.col] = grid.heights[start.row][start.col]; // учитывая вес старта
        pq.push({0, start}); // добавление стартовой точки в очередь
        
        while (!pq.empty()) { // проход по очереди 
            auto [d, u] = pq.top(); // достать элемент (расстоение, корды) с наименьшим расстоянием
            pq.pop(); // удаление элемента из очереди
            
            if (d > dist[u.row][u.col]) continue; // устаревшая запись
            res.visited++;
            
            if (u.row == end.row && u.col == end.col) break; // если дошли до цели
            
            for (int i = 0; i < 8; ++i) { // проверка соседей
                int nr = u.row + dr[i];
                int nc = u.col + dc[i];
                if (!grid.isValid(nr, nc)) continue; // если нельзя пойти туда - пропуск
                
                int stepCost = grid.heights[nr][nc]; // стоимость шага - высота клетки
                // int stepCost = 1 + abs(grid.heights[u.row][u.col] - grid.heights[nr][nc]); // стоимость шага - разница высот
                // int stepCost = 1; // стоимость шага - 1 (для невзвешенного графа)

                int newDist = d + stepCost; 
                if (newDist < dist[nr][nc]) { // если путь до соседа короче через эту клетку, обновление
                    dist[nr][nc] = newDist;
                    prev[nr][nc] = u;
                    pq.push({newDist, {nr, nc}}); // в очередь его
                }
            }
        }
        
        res.timeMs = timer.ms(); // конец выполнения алгоритма
        if (dist[end.row][end.col] != 1e9) { // если добрались до финиша
            res.length = dist[end.row][end.col]; // длина пути
            res.path = reconstructPath(prev, start, end); // маршрут
        }
        return res; 
    }

    // АЛГОРИТМ A* (эвристика Чебышева)
    Result astar(const Grid& grid, common::Point start, common::Point end) {
        common::Timer timer; 
        Result res;
        
        vector<vector<int>> dist(grid.rows, vector<int>(grid.cols, 1e9));
        vector<vector<common::Point>> prev(grid.rows, vector<common::Point>(grid.cols));
        
        // очередь {f = g + h (полная оценка пути), g (пройденное от старта расстояние), координата}
        priority_queue<tuple<int, int, common::Point>, vector<tuple<int, int, common::Point>>, greater<>> pq;
        
        dist[start.row][start.col] = 0;
        // dist[start.row][start.col] = grid.heights[start.row][start.col]; // учитывая вес старта
        pq.push({chebyshev(start, end), 0, start});
        
        while (!pq.empty()) { // проход по очереди
            auto [f, g, u] = pq.top();
            pq.pop();
            
            if (g > dist[u.row][u.col]) continue; // проверка на устаревшесть
            res.visited++;
            
            if (u.row == end.row && u.col == end.col) break; // конец ли
            
            for (int i = 0; i < 8; ++i) { // проход по соседям
                int nr = u.row + dr[i];
                int nc = u.col + dc[i];
                if (!grid.isValid(nr, nc)) continue;
                
                int stepCost = grid.heights[nr][nc]; // стоимость шага - высота клетки
                // int stepCost = 1 + abs(grid.heights[u.row][u.col] - grid.heights[nr][nc]); // стоимость шага - разница высот
                // int stepCost = 1; // стоимость шага - 1 (для невзвешенного графа)

                int newG = g + stepCost; 
                if (newG < dist[nr][nc]) {
                    dist[nr][nc] = newG;
                    prev[nr][nc] = u;
                    int h = chebyshev({nr, nc}, end); // оценка оставшегося пути (от соседа до конца)
                    pq.push({newG + h, newG, {nr, nc}});
                }
            }
        }
        
        res.timeMs = timer.ms();
        if (dist[end.row][end.col] != 1e9) {
            res.length = dist[end.row][end.col];
            res.path = reconstructPath(prev, start, end);
        }
        return res;
    }

    // вспомогательная функция для записи результата в файл
    void writeResult(ofstream& out, const string& name, const Result& res, const Grid& grid) {
        out << name << ":\n";
        if (res.length == -1) {
            out << "Path not found.\n";
        } else {
            out << "Path length: " << res.length << "\n";
            out << "Path: ";
            for (size_t i = 0; i < res.path.size(); ++i) {
                out << "(" << res.path[i].row << "," << res.path[i].col << ")";
                if (i + 1 < res.path.size()) out << " -> ";
            }
            out << "\n";
        }
        
        int total = grid.countPassable();
        double percent = total > 0 ? (res.visited * 100.0 / total) : 0.0;
        out << "Visited vertices: " << res.visited << " (" << fixed << setprecision(2) << percent << "%)\n";
        out << "Time: " << res.timeMs << " ms\n\n";
    }

    void run(const string& input, const string& output, common::Point a, common::Point b) {
        Grid grid;
        grid.load(input);

        // проверка что старт и финиш существуют и проходимы
        if (!grid.isValid(a.row, a.col)) throw runtime_error("Start point is invalid or impassable");
        if (!grid.isValid(b.row, b.col)) throw runtime_error("End point is invalid or impassable");

        Result d_res = dijkstra(grid, a, b);
        Result a_res = astar(grid, a, b);

        ofstream out = common::openOut(output);
        writeResult(out, "Dijkstra", d_res, grid);
        writeResult(out, "A* (Chebyshev)", a_res, grid);
    }
}

namespace part3 {
    class BipartiteGraph { // класс графа
    public:
        map<string, int> nameToId; // имя вершины -> её ид
        vector<string> idToName; // ид -> имя вершины
        vector<vector<int>> adj; // список смежностей 

        int getId(const string& name) { // возврат ид вершины
            if (nameToId.count(name)) return nameToId[name];
            int id = idToName.size(); // если нет ид - создание
            nameToId[name] = id;
            idToName.push_back(name);
            adj.emplace_back();
            return id;
        }

        void addEdge(int u, int v) { // создание ребра
            adj[u].push_back(v);
            adj[v].push_back(u); // граф неориентированный
        }

        bool isBipartite(vector<int>& color) { // проверка двудольности, BFS раскраска
            int n = idToName.size();
            color.assign(n, -1); // если в ид вершины -1 - не покрашено
            
            for (int i = 0; i < n; ++i) {
                if (color[i] != -1) continue; // покрашена - пропуск
                
                color[i] = 0; // покраска
                queue<int> q;
                q.push(i); // добавление в очередь 
                
                while (!q.empty()) { // если очередь не пуста
                    int u = q.front();
                    q.pop(); // берем вершину из очереди
                    
                    for (int v : adj[u]) { // проходимся по соседям вершины
                        if (color[v] == -1) { // если не покрашена
                            color[v] = 1 - color[u]; // красим в противоположный цвет
                            q.push(v);} // кидаем в очередь обработки
                        else if (color[v] == color[u]) { 
                            return false;} // нашли ребро между вершинами одного цвета
                    }
                }
            }
            return true;
        }

        // функция Куна для поиска увеличивающего пути - есть он или нет для v 
        bool tryKuhn(int v, const vector<int>& color, vector<int>& match, vector<bool>& used) {
            if (used[v]) return false; // если уже пытались найти пару для v в этом проходе
            used[v] = true; // защита от бесконечной рекурсии
            
            for (int to : adj[v]) { // проход по соседям вешины
                if (match[to] == -1 || tryKuhn(match[to], color, match, used)) {
                    match[to] = v; // если веришна to свободна или ее текущая пара может найти себе др пару
                    match[v] = to; // перепривязка
                    return true; 
                }
            }
            return false; 
        }

        int maxMatching(const vector<int>& color, vector<int>& match) { // поиск макс паросочетания
            int n = idToName.size();
            match.assign(n, -1); // если -1 вершина свободна
            int matchingSize = 0;
            
            for (int v = 0; v < n; ++v) {
                if (color[v] == 0) { // берутся вершины только из левой доли - одного цвета
                    vector<bool> used(n, false);
                    if (tryKuhn(v, color, match, used)) { // если увеличивающий путь есть 
                        matchingSize++; // (есть пара для вершины)
                    }
                }
            }
            return matchingSize;
        }
    };

    void run(const string& input, const string& output) { // чтение файла и вывод
        ifstream in = common::openIn(input);
        BipartiteGraph g;

        string firstLine; 
        if (!getline(in, firstLine)) throw runtime_error("Empty file");

        stringstream ss(firstLine);
        vector<string> firstTokens;
        string tok;
        while (ss >> tok) firstTokens.push_back(tok);

        int n = stoi(firstTokens[0]); // размер матрицы
        for (int i = 0; i < n; ++i) { // создание n вершин
            g.getId(to_string(i)); 
        }
        for (int i = 0; i < n; ++i) { // проход по матрице смежности 
            for (int j = 0; j < n; ++j) {
                int w;
                in >> w; // 0 - нет ребра, 1 - есть, добавляем 
                if (w != 0 && i < j) { // i < j, чтобы не добавлять дважды одно ребро
                    g.addEdge(i, j);
                }
            }
        } 
        
        vector<int> color; // вектор с окрасом верщин
        bool bip = g.isBipartite(color); // двудольный ли граф
        
        vector<int> match; // вектор какие верщины с какими связаны (паросоч)
        int maxMatchSize = 0;
        if (bip) { // если двудольный поиск макс паросочетаний
            maxMatchSize = g.maxMatching(color, match); 
        }

        ofstream out = common::openOut(output); 
        if (!bip) {
            out << "Graph is NOT bipartite.\n";
        } else {
            out << "Graph is bipartite.\n";
            out << "Max matching size: " << maxMatchSize << "\n"; // максимальное паросочетание (длина)
            out << "Matching edges:\n";
            
            for (int v = 0; v < g.idToName.size(); ++v) { // вывод паросечтенных верщин
                if (color[v] == 0 && match[v] != -1) {
                    out << g.idToName[v] << " - " << g.idToName[match[v]] << "\n";
                }
            }
        }
    }
}

struct CliOptions { // вспомогательный тип - результат разбора команды
    string part;
    string input;
    string output = "ans.txt";
    optional<common::Point> a;
    optional<common::Point> b;
};

static CliOptions parseArgs(const vector<string>& args) { // заполнение структуры данными о команде
    if (args.size() < 2) throw runtime_error("Not enough arguments");

    CliOptions opt;
    opt.part  = args[0]; // какая часть задания
    opt.input = args[1]; // путь входного файла

    if (opt.input.empty() || opt.input[0] == '-')
        throw runtime_error("Input file must be the second argument");

    for (size_t i = 2; i < args.size(); ++i) {
        const string& key = args[i];

        if (key == "-o") { // путь выходного файла перезапись
            if (i + 1 >= args.size()) throw runtime_error("-o requires a value");
            opt.output = args[++i];
        } else if (key == "-a") { // координаты начала пути
            if (i + 2 >= args.size()) throw runtime_error("-a requires two values (row col)");
            int r = stoi(args[++i]);
            int c = stoi(args[++i]);
            opt.a = common::Point{r, c};
        } else if (key == "-b") { // координаты конца пути
            if (i + 2 >= args.size()) throw runtime_error("-b requires two values (row col)");
            int r = stoi(args[++i]);
            int c = stoi(args[++i]);
            opt.b = common::Point{r, c};
        } else {
            throw runtime_error("Unknown key: " + key);
        }
    }

    return opt;
}

static vector<string> splitString(const string& str) { // вспомогательное - разбиение строки на слова
    vector<string> result;
    stringstream ss(str);
    string word;
    while (ss >> word) {
        result.push_back(word);
    }
    return result;
}

int main() {

    cout << "Usage:\n"
        << "  1 <input.txt> [-o output.txt]\n"
        << "  2 <input.txt> -a <r1> <c1> -b <r2> <c2> [-o output.txt]\n"
        << "  3 <input.txt> [-o output.txt]\n"
        << "Default output: ans.txt\n";

    while (true) { 
        try {
            cout << "\nEnter command (e.g. '1 input.txt -o out.txt') or 'exit': \n";

            string line;
            if (!getline(cin, line)) break; 
            if (line == "exit" || line.empty()) break;

            vector<string> args = splitString(line);
            CliOptions opt = parseArgs(args);

            if (opt.part == "1") { // макс поток в сети Фордом-Фалкерсоном
                part1::run(opt.input, opt.output);
                cout << "Part 1 finished. Check " << opt.output << endl;
            } else if (opt.part == "2") { // Дейкстра и А* (эвристика Чебышева)
                if (!opt.a || !opt.b) throw runtime_error("Part 2 requires -a and -b");
                part2::run(opt.input, opt.output, opt.a.value(), opt.b.value());
                cout << "Part 2 finished. Check " << opt.output << endl;
            } else if (opt.part == "3") { // проверка двудольности и макс паросочетание
                part3::run(opt.input, opt.output);
                cout << "Part 3 finished. Check " << opt.output << endl;
            } else {
                throw runtime_error("Unknown part: " + opt.part);
            }

        } catch (const exception& e) {
            cerr << "Error: " << e.what() << '\n';
        }
    }
    return 0;
}


