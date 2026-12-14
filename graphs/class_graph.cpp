#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <string> 
#include <vector>
#include <map>
#include <utility>
#include <stdexcept>
#include <algorithm>
#include <queue>
#include <limits>
#include <numeric>
#include <functional>

using namespace std;

// Разработать на C/C++ консольную программу для работы с классом и поддержкой перечня команд. 
// Поддерживаемые команды: 
// 1)	+ create - создать пустой граф
// 2)	+ read - считать граф из файла, 
// 3)	+ add - добавить вершину / ребро,
// 4)	+ del - удалить вершину / ребро, 
// 5)	+ print - вывести список всех вершин/ребер графа; 
// 6)	+ components - проверить связность графа и вывести компоненты связности графа / компоненты слабой связности орграфа, 
// 7)	+ shortest - найти кратчайший путь и его длину между двумя заданными вершинами, 
// 8)	+ distances - найти расстояния от вершины до всех остальных вершин, 
// 9)	+ mst - вывести минимальное остовное дерево графа (для орграфа – без учёта направлений дуг).

// Хранение графа во входном файле:
// a)	файл со списком рёбер,
// Метод хранения графа в классе:
// a)	в виде списков смежности,
// Алгоритм нахождения расстояния между вершинами:
// a)	Дейкстры,
// Алгоритм нахождения остовного дерева:
// a)	Краскала;


struct Edge { // вспомогательный тип - ребро 
    string from;
    string to;
    int weight;
};

class Graph {
public:
    Graph() = default; // пустой граф

    Graph(const filesystem::path& path, const string& type) {
        loadFromFile(path, type);
    }

    void loadFromFile(const filesystem::path& path, const string& type) { // загрузка графа из файла
        directed_ = parseType(type); 
        
        nameToIndex_.clear(); // сброс прежнего содержимого
        indexToName_.clear();
        adjacency_.clear();

        ifstream file(path); // открыть файл по указанному пути
        if (!file) {
            throw runtime_error("Cannot open file for reading: " + path.string());
        }

        string line;
        int lineNum = 0;
        while (getline(file, line)) { // чтение по строкам
            ++lineNum;
            if (line.empty()) continue; // пропуск пустых строк

            istringstream iss(line); // считать данные из строки
            string source, sink; // исток, сток
            if (!(iss >> source >> sink)) { 
                throw runtime_error("Bad line " + to_string(lineNum) + " in " + path.string());
            }

            int w = 1; // вес ребра по умолч
            if (!(iss >> w)) {w=1;} // при неуказании веса

            add_edge(source, sink, w); // добавить ребро 
        }
    }

    bool empty() const noexcept { return indexToName_.empty(); } // пустой ли граф
    size_t size() const noexcept { return indexToName_.size(); } // число вершин

    bool has_vertex(const string& name) const { // существует ли вершина 
        return nameToIndex_.count(name) > 0;}
    size_t edge_count() const { // количество ребер в графе
        return list_of_edges().size();}
    vector<string> vertices() const { // список имен всех вершин (копированный)
        return indexToName_;}

    vector<Edge> list_of_edges() const { // возвращает все рёбра
        vector<Edge> result;
        for (size_t u = 0; u < adjacency_.size(); ++u) {
            for (const auto& [v, w] : adjacency_[u]) { 
                // для неориентированного пропуск обратных
                if (!directed_ && static_cast<size_t>(v) < u) continue;
                result.push_back({indexToName_[u], indexToName_[v], w});
            }
        }
        return result;
    }

    vector<Edge> list_of_edges(const string& vertexName) const { // все ребра из вершины
        int u = indexOf(vertexName);
        vector<Edge> result;
        for (const auto& [v, w] : adjacency_[u]) {
            result.push_back({indexToName_[u], indexToName_[v], w});
        }
        return result;
    }

    vector<pair<string, int>> neighbors(const string& vertex) const { // список соседей вершины 
        int u = indexOf(vertex);
        vector<pair<string, int>> result;
        for (const auto& [v, w] : adjacency_[u]) {
            result.push_back({indexToName_[v], w});
        }
        return result;
    }

    bool is_edge(const string& u, const string& v) const { // есть ли ребро/дуга по вершинам
        auto itU = nameToIndex_.find(u);
        auto itV = nameToIndex_.find(v);
        if (itU == nameToIndex_.end() || itV == nameToIndex_.end()) {
            return false;} // вершины нет - ребра нет
        return findEdge(itU->second, itV->second).first;
    }

    int weight(const string& u, const string& v) const { // вес ребра/дуги между вершинами
        int ui = indexOf(u);
        int vi = indexOf(v);
        auto [found, w] = findEdge(ui, vi);
        if (!found)
            throw runtime_error("No edge between " + u + " and " + v);
        return w;
    }

    void add_vertex(const string& name) { // добавление вершины
        if (has_vertex(name))
            throw runtime_error("Vertex already exists: " + name);
        getId(name);
    }

    void add_edge(const string& from, const string& to, int weight) { // добавление ребра
        int u = getId(from); // создание вершины, если её нет
        int v = getId(to);

        adjacency_[u].push_back({v, weight});
        if (!directed_ && u != v) { // обратное ребро только для неориентированного графа
            adjacency_[v].push_back({u, weight});}
    }

    void remove_edge(const string& from, const string& to) { // удаление ребра/дуги по имени
        int u = indexOf(from);
        int v = indexOf(to);
        bool removed = false;

        for (size_t i = 0; i < adjacency_[u].size(); ++i) { // удаление ребра в прямом направлении
            if (adjacency_[u][i].first == v) {
                adjacency_[u].erase(adjacency_[u].begin() + i);
                removed = true;
                break;}
        }
        if (!directed_ && u != v) { // удалить обратное ребро (только для неориентированого) 
            for (size_t i = 0; i < adjacency_[v].size(); ++i) {
                if (adjacency_[v][i].first == u) {
                    adjacency_[v].erase(adjacency_[v].begin() + i);
                    break;}
            }
        }
        if (!removed) throw runtime_error("No such edge: " + from + " -> " + to);
    }

    void remove_vertex(const string& name) { // удаление веришины по имени
        if (!has_vertex(name)) {
            throw runtime_error("No such vertex: " + name);
        }

        vector<string> oldVerts = indexToName_; // копирование 
        vector<Edge> oldEdges = list_of_edges();
        bool dir = directed_;

        nameToIndex_.clear(); // очистка
        indexToName_.clear();
        adjacency_.clear();
        directed_ = dir; // пересбор графа с нуля без вершины 

        for (const auto& v : oldVerts) { // восст вершин
            if (v != name) add_vertex(v);
        }
        for (const auto& e : oldEdges) { // восст ребер
            if (e.from != name && e.to != name) {
                add_edge(e.from, e.to, e.weight);}
        }
    }

    vector<vector<string>> components() const { // поиск компонент связности/слабой связности для орграфа
        int n = static_cast<int>(indexToName_.size());

        vector<vector<int>> undir(n); // новый неориентированный список смежности 
        if (directed_) { // для ориентированного
            for (int u = 0; u < n; ++u)
                for (auto [v, w] : adjacency_[u]) {
                    undir[u].push_back(v);
                    undir[v].push_back(u);
                }
        } else { // для неориентированного 
            for (int u = 0; u < n; ++u)
                for (auto [v, w] : adjacency_[u])
                    undir[u].push_back(v);
        }

        vector<vector<string>> result;
        vector<char> used(n, false); // посещенные вершины

        for (int s = 0; s < n; ++s) { // цикл по вершинам
            if (used[s]) continue;

            vector<string> comp;
            queue<int> q; // очередь
            q.push(s);
            used[s] = true;

            while (!q.empty()) { // BFS обход в ширину - слой за слоем
                int u = q.front();
                q.pop();
                comp.push_back(indexToName_[u]);

                for (int v : undir[u]) {
                    if (!used[v]) {
                        used[v] = true;
                        q.push(v);}
                }
            }
            result.push_back(comp);
        }

        return result;
    }

    bool has_negative_weights() const { // проверка что веса в графе не отрицательные (для Дейкстры)
        for (const auto& row : adjacency_) { // перебор вершин
            for (const auto& [v, w] : row) { // перебор ребер вершин
                if (w < 0) return true;
            }
        }
        return false;
    }

    pair<vector<int>, vector<int>> dijkstra(int s) const { // Дейкстра поиск кратчайших расстояний из s до всех вершин
        const int INF = numeric_limits<int>::max() / 4; // бесконечность
        int n = static_cast<int>(indexToName_.size());

        vector<int>  dist(n, INF); // кратчайшее расстояние до вершины с индексом i
        vector<int>  parent(n, -1); // предок вершины i на кратчайшем пути
        vector<bool> visited(n, false); // обработана ли вершина i

        dist[s] = 0; // стартовая вершина

        for (int iter = 0; iter < n; ++iter) { // ближайшая непосещенная вершина
                int u = -1;
                for (int i = 0; i < n; ++i) { // найти непосещенную вершину с минимальным d
                    if (!visited[i] && (u == -1 || dist[i] < dist[u])) u = i;
                }
                if (u == -1 || dist[u] == INF) break; // всё достижимое обработано

                visited[u] = true;

                for (auto [v, w] : adjacency_[u]) { // обновление расстояния до соседей
                    if (dist[u] + w < dist[v]) {
                        dist[v] = dist[u] + w;
                        parent[v] = u;}
                }
            }

        return {dist, parent}; 
    }

    pair<vector<string>, int> shortest_path(const string& from, const string& to) const { // кратчайший путь между вершинами
            int s = indexOf(from); 
            int t = indexOf(to);
            auto [dist, parent] = dijkstra(s); // расстояния и предки от s

            const int INF = numeric_limits<int>::max() / 4; // бесконечность

            if (dist[t] >= INF) { // если вершина недостижима
                throw runtime_error("No path between " + from + " and " + to);}

            vector<string> path;
            for (int cur = t; cur != -1; cur = parent[cur]) { // сбор пути
                path.push_back(indexToName_[cur]);
            }
            reverse(path.begin(), path.end()); 

            return {path, dist[t]};
        }

    vector<pair<string, int>> distances_from(const string& name) const { // расстояния от верщины до остальных
        int s = indexOf(name);
        auto [dist, parent] = dijkstra(s);

        vector<pair<string, int>> result;
        for (int i = 0; i < static_cast<int>(indexToName_.size()); ++i) { // сбор имя-расстояние для всех вершин
            if (i == s) continue; // пропустить саму вершину
            result.push_back({indexToName_[i], dist[i]});
        }

        return result;
    }

    vector<Edge> mst_kruskal() const { // Краскал нахождение остовного дерева
        vector<Edge> edges = list_of_edges(); // все ребра
        sort(edges.begin(), edges.end(), [](const Edge& a, const Edge& b) { // сортировка ребер по весу
                return a.weight < b.weight;
            }); 

        struct DSU { // система не пересекающихся множеств
            vector<int> p; // родитель 

            DSU(int n) : p(n) { iota(p.begin(), p.end(), 0); } // все сами себе родители

            int find(int x) { // в каком множестве (при каком корне) лежит элемент
                if (p[x] == x) return x; // рекурсия пока не дойдет до корня
                return p[x] = find(p[x]); // сжатие
            }

            bool unite(int a, int b) { // объединять или и так из одного корня
                a = find(a);
                b = find(b);
                if (a == b) return false; // если в одном множестве - цикл
                p[b] = a; // цепляет b к a
                return true; // ребро берется в остов
            }
        };

        DSU dsu(static_cast<int>(indexToName_.size()));
        vector<Edge> result;

        for (const Edge& e : edges) { // проход по отсорт ребрам, попытки объединить 
            int u = nameToIndex_.at(e.from);
            int v = nameToIndex_.at(e.to);

            if (dsu.unite(u, v)) {
                result.push_back(e);} // ребро не создает цикл - берется
        }

        return result;
    }

private:
    bool directed_ = false; // true если орграф, false если неориентированный

    map<string, int> nameToIndex_; // имя вершины -> её индекс
    vector<string> indexToName_; // индекс -> имя вершины
    vector<vector<pair<int, int>>> adjacency_; // список смежностей - вершина[ном]{(сосед, вес), }

    static bool parseType(const string& s) { // преобразование типа графа из str в bool
        if (s == "directed") return true; 
        if (s == "undirected") return false;
        throw runtime_error("Unknown graph type: " + s);
    }

    int getId(const string& name) { // возвращенеи индекса вершины, если нет - создание
        auto it = nameToIndex_.find(name);
        if (it != nameToIndex_.end()) {
            return it->second;}

        int id = static_cast<int>(indexToName_.size()); // создание
        nameToIndex_[name] = id;
        indexToName_.push_back(name); 
        adjacency_.emplace_back();
        return id;
    } // для is_edge и add_vertex

    int indexOf(const string& name) const { // возврат индекса существующей вершины
        auto it = nameToIndex_.find(name);
        if (it == nameToIndex_.end()) {
            throw runtime_error("No such vertex: " + name);} // если вершины нет - исключение
        return it->second;
    } // для weight, remove_edge, neighbors и list_of_edges

    pair<bool, int> findEdge(int u, int v) const { // поиск ребра - есть/нет, возврат веса
        for (const auto& [neighbor, w] : adjacency_[u]) {
            if (neighbor == v) return {true, w};
        }
        return {false, 0};
    }
};

int main()
{
    cout << "Commands:\n"
         << "  create      - create an empty graph (and an empty file graph.txt)\n"
         << "  read        - load a graph from a file (list of edges: 'from to [weight]')\n"
         << "  add         - add a vertex (v) or an edge (e)\n"
         << "  del         - delete a vertex (v) or an edge (e)\n"
         << "  print       - print all vertices (v) or all edges (e)\n"
         << "  components  - print connected components (weakly connected for digraph)\n"
         << "  shortest    - shortest path and its length between two vertices (Dijkstra)\n"
         << "  distances   - distances from a vertex to all other vertices (Dijkstra)\n"
         << "  mst         - minimum spanning tree (Kruskal, directions ignored for digraph)\n"
         << "  end         - exit the program\n";
    cout << "Enter the command:\n";

    string start; // для старта 
    Graph g; // пустой граф

    while (true) {
            try {
            getline(cin, start); // ввод комманды 

            if (start == "create") { // создать пустой граф
                g = Graph(); 
                ofstream file("graph.txt"); // создание пустого файла 
                if (!file) {
                    throw runtime_error("Cannot open file for writing: 'graph.txt'");
                }
                cout << "An empty graph has been created in the file 'graph.txt'.\n";
            }

            else if (start == "read") { // считать граф из файла
                string path, type; 

                cout << "Enter the file path (C:/Users/asus/Desktop/Si/Grafi/graph1neor.txt or graph.txt):" << endl;
                getline(cin, path); // ввести путь к файлу
                cout << "Enter the graph type (directed/undirected):" << endl;
                getline(cin, type); // ввести тип графа
                
                g.loadFromFile(path, type); // наполнить существующий граф
                cout << "Graph loaded from '" << path << "'.\n";
            }

            else if (start == "print") { // вывести список всех вершин/ребер графа
                if (g.empty()) {
                    cout << "Graph is empty.\n";
                } 
                else { // если граф не пустой
                    string what;
                    cout << "vertex or edge? (v/e) ";
                    getline(cin, what);

                    if (what == "v") {
                        cout << "Vertices:\n";
                        for (const auto& v : g.vertices()) {
                            cout << v << '\n'; }
                    }
                    else if (what == "e") {
                        cout << "Edges:\n";
                        for (const auto& e : g.list_of_edges()) {
                            cout << e.from << " -> " << e.to << " (" << e.weight << ")\n";
                        }
                    }
                    else {cout << "Unknown option: '" << what << "'. Use 'v' - vertex or 'e' - edge.\n";}
                }
            }

            else if (start == "add") { // добавить вершину/ребро графа
                string what;
                cout << "vertex or edge? (v/e) ";
                getline(cin, what);

                if (what == "v") {
                    string name;
                    cout << "name: "; getline(cin, name);
                    g.add_vertex(name);
                }
                else if (what == "e") {
                    string from, to; int w;
                    cout << "from: "; getline(cin, from);
                    cout << "to: "; getline(cin, to);

                    cout << "weight: "; 
                    if (!(cin >> w)) {
                        cin.clear();
                        cin.ignore(numeric_limits<streamsize>::max(), '\n');
                        throw runtime_error("Invalid weight");
                    }
                    cin.ignore(numeric_limits<streamsize>::max(), '\n');
                    g.add_edge(from, to, w);
                }
                else {cout << "Unknown option: '" << what << "'. Use 'v' - vertex or 'e' - edge.\n";}
            }

            else if (start == "del") { // удалить вершины/ребра
                string what;
                cout << "vertex or edge? (v/e) ";
                getline(cin, what);

                if (what == "v") {
                    string name;
                    cout << "name: ";
                    getline(cin, name);
                    g.remove_vertex(name);
                } 
                else if (what == "e") {
                    string from, to;
                    cout << "from: "; getline(cin, from);
                    cout << "to: "; getline(cin, to);
                    g.remove_edge(from, to);
                }
                else {cout << "Unknown option: '" << what << "'. Use 'v' - vertex or 'e' - edge.\n";}
            }

            else if (start == "components") { // проверить свзяность графа, вывести компоненты связности 
                auto comps = g.components();
                cout << "Components: " << comps.size() << '\n';

                for (size_t i = 0; i < comps.size(); ++i) {
                    cout << "Component " << i + 1 << ": ";
                    for (const auto& v : comps[i]) {
                        cout << v << ' ';
                    }
                    cout << '\n';
                }
            }

            else if (start == "shortest") { // кратчайший путь и его длина между двумя заданными вершинами
                if (g.has_negative_weights()) {
                    cout << "Warning: graph contains negative edge weights. Dijkstra may give incorrect results.\n";}

                string from, to;
                cout << "from: "; getline(cin, from);
                cout << "to: "; getline(cin, to);

                auto [path, length] = g.shortest_path(from, to);

                cout << "Path: ";
                for (const auto& v : path) {
                    cout << v << ' ';
                }
                cout << "\nLength: " << length << '\n';
            }

            else if (start == "distances") { // расстояния от вершины до всех остальных вершин
                if (g.has_negative_weights()) {
                    cout << "Warning: graph contains negative edge weights. Dijkstra may give incorrect results.\n";}

                string from;
                cout << "from: ";
                getline(cin, from);

                const int INF = numeric_limits<int>::max() / 4;
                auto dist = g.distances_from(from);

                for (auto [v, d] : dist) {
                    if (d >= INF) {
                        cout << from << " -> " << v << " : no path\n";
                    } else {
                        cout << from << " -> " << v << " = " << d << '\n';
                    }
                }
            }

            else if (start == "mst") { // минимальное остовное дерево графа
                if (g.empty()) {
                    cout << "Graph is empty.\n";} 
                else {
                    auto tree = g.mst_kruskal();

                    int total = 0;
                    for (const auto& e : tree) {
                        cout << e.from << " -- " << e.to << " (" << e.weight << ")\n";
                        total += e.weight;
                    }
                    cout << "MST total weight: " << total << '\n';

                    if (tree.size() != g.size() - 1) {
                        cout << "Warning: graph is disconnected. Kruskal returned a spanning forest, not a single tree.\n";}
                }
            }

            else if (start == "end") { // выход из цикла 
                cout << endl << "You have logged out of the program." << endl;
                break;
            }

            else { cout << "Unknown command: " << start << '\n'; } // неизвестная комманда

        } catch (const exception& e) { // поймайка ошибок
            cerr << "Error: " << e.what() << '\n';
            if (cin.fail()) cin.clear();
        }
    }

    return 0;
}


