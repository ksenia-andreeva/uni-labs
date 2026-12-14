#include <algorithm>
#include <atomic>
#include <fstream>
#include <iostream>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

using namespace std;
typedef long long ll;

// Борувка MST, гамма-планарность, красно-черное дерево

// ПАРСЕР КОМАНДНОЙ СТРОКИ (CLI)

vector<string> splitString(const string& s) { // разбитие строки на слова
    vector<string> out;
    istringstream iss(s);
    string tok;
    while (iss >> tok) out.push_back(tok);
    return out;
}

struct CliOptions { // структура хранения 
    string part;
    string input;
    string output = "ans.txt";
};

CliOptions parseArgs(const vector<string>& args) { // заполнение структуры, проверка правильнотси
    if (args.size() < 2)
        throw runtime_error("Usage: <part> <input> [-o output]");
    CliOptions opt;
    opt.part  = args[0];
    opt.input = args[1];
    for (size_t i = 2; i < args.size(); ++i) {
        if (args[i] == "-o") {
            if (i + 1 >= args.size())
                throw runtime_error("-o requires a filename");
            opt.output = args[++i];
        } else {
            throw runtime_error("Unknown option: " + args[i]);
        }
    }
    return opt;
}

// МИНИМАЛЬНОЕ ОСНОВНОЕ ДЕРЕВО ПАРАЛЛЕЛЬНОЙ БОРУВКОЙ 

namespace part1 {

struct Edge { int u, v; ll w; int id; }; // ребро

class WaitFreeDSU { // потокобезопасная система непересекающихся множеств (DSU)
    // для проверки лежат ли две вершины в одной компоненте связности
    mutable vector<atomic<int>> parent; 
    vector<atomic<int>> rnk; // глубина дерева
    // атомарный доступ к переменной из нескольких потоков одновременно
public:
    explicit WaitFreeDSU(int n) : parent(n), rnk(n) { // инициализация DSU
        for (int i = 0; i < n; ++i) { // один поток
            parent[i].store(i, memory_order_relaxed);
            rnk[i].store(0, memory_order_relaxed);
        }
    }
    int find(int x) const { // поиск корня компоненты 
        while (true) { // эвристика сжатия путей с делением пополам
            int p  = parent[x].load(memory_order_acquire);
            if (p == x) return x;
            int gp = parent[p].load(memory_order_acquire); // дедушка
            if (gp == p) return p;
            parent[x].store(gp, memory_order_release); // x подчиняется сразу дедушке, не отцу
            x = gp;
        } // memory_order_итп - процессору как кэшировать память
    }
    bool unite(int a, int b) { // объединение компонент
        while (true) {
            int ra = find(a), rb = find(b); // нахождение корней ra и rb 
            if (ra == rb) return false; // сравнение рангов корней
            int rra = rnk[ra].load(memory_order_acquire);
            int rrb = rnk[rb].load(memory_order_acquire);
            if (rra < rrb) { swap(ra, rb); swap(rra, rrb); } // если ранг больше - это новый корень
            int expected = rb; // эвристика объединения по рангу
            if (parent[rb].compare_exchange_strong(expected, ra, memory_order_acq_rel)) {
                if (rra == rrb) rnk[ra].fetch_add(1, memory_order_acq_rel);
                return true;
            } // атомарная проверка если родитель равен rb, то записать ra, если нет - повтор снова
        }
    }
};

static void parseInput(const string& path, int& n, vector<tuple<int,int,ll>>& rawEdges) { // чтение графа
    ifstream fin(path); // чтение файла 
    if (!fin) throw runtime_error("Cannot open input file: " + path);
    if (!(fin >> n) || n < 0) // первая строка - число вершин
        throw runtime_error("Bad vertex count in " + path);
    string line;
    getline(fin, line);
    for (int u = 0; u < n; ++u) { // списки смежности 
        if (!getline(fin, line))
            throw runtime_error("Unexpected EOF at vertex line " + to_string(u));
        istringstream iss(line);
        int v; ll w;
        while (iss >> v >> w) {
            if (v < 0 || v >= n)
                throw runtime_error("Invalid vertex " + to_string(v) + " in adjacency of " + to_string(u));
            rawEdges.emplace_back(u, v, w);
        }
        if (!iss.eof() && iss.fail())
            throw runtime_error("Malformed pair at vertex " + to_string(u));
    }
}

void run(const string& inputFile, const string& outputFile) { // алгоритм Борувки
    int n = 0;
    vector<tuple<int,int,ll>> rawEdges;
    parseInput(inputFile, n, rawEdges); // чтение ребер графа

    map<pair<int,int>, ll> bestWeight;
    for (auto& [u, v, w] : rawEdges) { // проход по ребрам
        if (u == v) continue; // отбрасывание петель
        int a = min(u, v), b = max(u, v); // превращение ребра в неориентированное
        auto key = make_pair(a, b);
        auto it = bestWeight.find(key);
        if (it == bestWeight.end() || w < it->second) // удаление параллельных ребер с большин весом
            bestWeight[key] = w;
    }

    vector<Edge> edges; // перенос ребер в массив, ребро - ид
    edges.reserve(bestWeight.size());
    for (auto& [uv, w] : bestWeight)
        edges.push_back({uv.first, uv.second, w, (int)edges.size()});
    int m = (int)edges.size();

    vector<vector<int>> incident(n); // построение списков инцидентности 
    for (int i = 0; i < m; ++i) {
        incident[edges[i].u].push_back(i);
        incident[edges[i].v].push_back(i);
    }

    WaitFreeDSU dsu(n); // инициализация DSU с каждой вершиной как отдельной компонентой
    vector<int> mstEdges; // ид ребре
    ll mstWeight = 0; // суммарный вес

    unsigned hw = thread::hardware_concurrency(); // колво возможных потоков
    if (hw == 0) hw = 4;
    int numThreads = (int)min<unsigned>(hw, (unsigned)max(1, n)); // ограничено числом вершин

    while (true) { // итерации Борувки пока компоненты не перетанут сливаться
        vector<int> cheapest(n, -1); // ид самых дешевых ребер в другую компоненту
        int chunk = (n + numThreads - 1) / numThreads; // сколько вершин обработает один поток

        vector<thread> workers;
        auto worker = [&](int from, int to) { // перебор вершин от from до to
            for (int u = from; u < to; ++u) { // поиск минимального ребра для вершины u 
                int ru = dsu.find(u);
                int best = -1;
                for (int ei : incident[u]) {
                    const Edge& e = edges[ei];
                    int v = (e.u == u) ? e.v : e.u;
                    if (dsu.find(v) == ru) continue; // если ребро в эту же компоненту - цикл, скип
                    if (best == -1) { best = ei; continue; }
                    const Edge& be = edges[best];
                    if (e.w < be.w || (e.w == be.w && e.id < be.id)) // если ребра одинаковы - с меньшим ид
                        best = ei;
                }
                cheapest[u] = best;
            } 
        };
        for (int t = 0; t < numThreads; ++t) { // запуск потоков
            int s = t * chunk;
            int e = min(n, (t + 1) * chunk);
            if (s < e) workers.emplace_back(worker, s, e);
        }
        for (auto& th : workers) th.join(); // пока все закончат поиск

        map<int, int> best_edge_for_root; // группировка ребер по корню компоненты
        for (int u = 0; u < n; ++u) {
            if (cheapest[u] == -1) continue;
            int root = dsu.find(u);
            if (best_edge_for_root.find(root) == best_edge_for_root.end() || // если для этого корня еще нет ребра, или новое ребро легче - обновление
                edges[cheapest[u]].w < edges[best_edge_for_root[root]].w) {
                best_edge_for_root[root] = cheapest[u];
            }
        }

        int merged = 0; // счетчик слияний
        for (auto const& [root, ei] : best_edge_for_root) { // проход по полученному массиву меньших ребер
            const Edge& e = edges[ei];
            if (dsu.unite(e.u, e.v)) { // попытка слить компоненты
                mstEdges.push_back(ei); // если можно - добавление в MST 
                mstWeight += e.w;
                ++merged;
            }
        }
        if (merged == 0) break; // условие выхода из цикла - не слилось ни компоненты
    }

    int initialComponents = n - (int)mstEdges.size(); // связный ли граф (если да - ребер n-1)
    bool connected = (initialComponents == 1);
    sort(mstEdges.begin(), mstEdges.end());

    ofstream fout(outputFile);
    if (!fout) throw runtime_error("Cannot write " + outputFile);
    fout << "Total weight: " << mstWeight << "\n";
    if (connected) { // если граф связный
        fout << "Graph is connected. MST edges: " << mstEdges.size() << "\n";
    } else { // если несвязный лес 
        fout << "Graph is disconnected. Initial components: " << initialComponents << "\n";
        fout << "Spanning forest edges: " << mstEdges.size() << "\n";
    }
    fout << "Edges:\n"; // 
    for (int ei : mstEdges) { // вывод ребер MST 
        const Edge& e = edges[ei];
        fout << e.u << " - " << e.v << " : " << e.w << "\n";
    }
}

} 

// ГАММА-АЛГОРИТМ ПРОВЕРКИ ПЛАНАРНОСТИ ГРАФА (МОДИФИКАЦИЯ ДЕМУКРОНА)

namespace part2 {

struct Edge { int u, v, id; }; // структура ребра для графа

int n_global; // глобальные состояния для алгоритма Тарьяна (поиск блоков)
vector<vector<pair<int, int>>> adj_global; // списки смежности
vector<Edge> edges_global; // глобальный список ребер
vector<int> tin, low; // время входа и минимальное достижимое
vector<bool> visited; // посещенные вершины
int timer;
vector<int> st; // стек для ребер (Тарьян)
bool is_planar_graph; // итоговый флаг

// гамма-алгоритм Демукрона - проверка планарности двусвязного компонента
bool is_planar_core(int n, const vector<vector<pair<int,int>>>& adj, const vector<Edge>& edges) {
    int m = edges.size();
    if (m == 0) return true;
    
    vector<bool> edge_placed(m, false); // какие ребра уже уложены
    vector<bool> in_H(n, false); // какие вершины уложены в графе H
    vector<vector<int>> faces; // список граней, каждая - список вершин
    
    vector<int> parent_vertex(n, -1); // поиск первого цикла 
    queue<int> q;
    q.push(edges[0].u);
    parent_vertex[edges[0].u] = edges[0].u;
    while (!q.empty()) { // BFS от начала первого ребра к его концу
        int u = q.front(); q.pop();
        if (u == edges[0].v) break; // конец первого ребра (цикл) - выход
        for (auto [v, eid] : adj[u]) {
            if (eid == edges[0].id) continue; // не ходить по первому
            if (parent_vertex[v] == -1) {
                parent_vertex[v] = u;
                q.push(v);
            }
        }
    }
    if (parent_vertex[edges[0].v] == -1) return false; // защитная проверка
    
    vector<int> cycle; // восстановление цикла 
    int curr = edges[0].v;
    while (curr != edges[0].u) { // поход от v к u 
        cycle.push_back(curr);
        curr = parent_vertex[curr];
    }
    cycle.push_back(edges[0].u);
    reverse(cycle.begin(), cycle.end());
    
    for (int v : cycle) in_H[v] = true; // пометка вершин как уложенных в H 
    for (size_t i = 0; i < cycle.size(); ++i) { // пометка ребер цикла как уложенных
        int u = cycle[i], v = cycle[(i + 1) % cycle.size()];
        for (auto [nxt, eid] : adj[u]) {
            if (nxt == v) {
                edge_placed[eid] = true;
                break;
            }
        }
    }
    edge_placed[edges[0].id] = true; // страховка первого ребра (уложено)
    
    faces.push_back(cycle); // внутренняя грань создание
    faces.push_back(cycle); // внешняя грань создание
    
    while (true) { // основной цикл попытка уложить оставшиеся ребра в две грани
        struct Segment { // связная группа ребер, пока не нарисованых
            vector<int> edge_ids; // ребра в сегменте
            set<int> contact_vertices; // контактные вершины (уже в H)
        };
        vector<Segment> segments;
        vector<bool> edge_in_seg(m, false); // какие ребра попали в сегменты
        
        for (int i = 0; i < m; ++i) { // поиск изолированных непомещенных ребер (оба конца в H)
            if (edge_placed[i] || edge_in_seg[i]) continue;
            int u = edges[i].u, v = edges[i].v;
            if (in_H[u] && in_H[v]) {
                Segment seg;
                seg.edge_ids.push_back(i);
                seg.contact_vertices.insert(u);
                seg.contact_vertices.insert(v);
                segments.push_back(seg);
                edge_in_seg[i] = true;
            }
        }
        
        // Ищем связные сегменты через непомещённые вершины (BFS по ребрам)
        for (int i = 0; i < m; ++i) { // поиск связных сегметнов через непомещенные вершины
            if (edge_placed[i] || edge_in_seg[i]) continue;
            Segment seg;
            queue<int> sq;
            sq.push(i);
            edge_in_seg[i] = true;
            
            while (!sq.empty()) { // BFS по ребрам, нахождение цепочек неразмеренных ребер
                int eid = sq.front(); sq.pop();
                int u = edges[eid].u, v = edges[eid].v;
                seg.edge_ids.push_back(eid); // сбор их в один сегмент
                if (in_H[u]) seg.contact_vertices.insert(u);
                if (in_H[v]) seg.contact_vertices.insert(v);
                
                for (int j = 0; j < m; ++j) { // нахождение контактных вершин встреченных по пути
                    if (edge_placed[j] || edge_in_seg[j]) continue;
                    int a = edges[j].u, b = edges[j].v;
                    bool connected = false;
                    if (!in_H[u] && (a == u || b == u)) connected = true;
                    if (!in_H[v] && (a == v || b == v)) connected = true;
                    
                    if (connected) {
                        edge_in_seg[j] = true;
                        sq.push(j);
                    }
                }
            }
            segments.push_back(seg);
        }
        
        if (segments.empty()) break; // все ребра помещены - граф планарен
        
        int best_seg_idx = -1; // выбор сегмента и допустимой грани (эвристика Демукрона)
        int best_face_idx = -1;
        int min_faces = 1e9;
        
        for (size_t s = 0; s < segments.size(); ++s) { // поиск допустимых граней - проверка на тупик
            const auto& seg = segments[s];
            vector<int> admissible_faces;
            for (size_t f = 0; f < faces.size(); ++f) { // в какие грани можно вписать сегмент
                bool ok = true;
                for (int cv : seg.contact_vertices) {
                    bool found = false;
                    for (int fv : faces[f]) {
                        if (fv == cv) { found = true; break; }
                    }
                    if (!found) { ok = false; break; } // контактной вершины нет - грань не подходит
                }
                if (ok) admissible_faces.push_back(f);
            }
            
            if (admissible_faces.empty()) return false; // ни одна грань не подходит - граф непланарен
            
            if ((int)admissible_faces.size() < min_faces) { // выбор сегмента с наименьшим числом допустимых граней (эвристика Демукрона)
                min_faces = admissible_faces.size();
                best_seg_idx = s;
                best_face_idx = admissible_faces[0];
            }
        }
        
        const auto& seg = segments[best_seg_idx];
        int face_idx = best_face_idx;
        
        int c1 = *seg.contact_vertices.begin(); // поиск пути внутри сегмента между двумя контактными вершинами
        vector<vector<int>> seg_adj(n);
        for (int eid : seg.edge_ids) {
            seg_adj[edges[eid].u].push_back(edges[eid].v);
            seg_adj[edges[eid].v].push_back(edges[eid].u);
        }
        
        vector<int> parent(n, -1);
        vector<bool> visited_seg(n, false);
        queue<int> sq;
        sq.push(c1);
        visited_seg[c1] = true;
        int c2 = -1;
        
        while (!sq.empty()) { // BFS поиск второй контактной вершины и пути до нее
            int u = sq.front(); sq.pop();
            if (u != c1 && in_H[u]) {
                c2 = u;
                break;
            }
            for (int v : seg_adj[u]) {
                if (!visited_seg[v]) {
                    visited_seg[v] = true;
                    parent[v] = u;
                    sq.push(v);
                }
            }
        }
        
        vector<int> path; // восстановление пути
        int curr_node = c2;
        while (curr_node != -1) {
            path.push_back(curr_node);
            curr_node = parent[curr_node];
        }
        reverse(path.begin(), path.end());
        
        for (size_t i = 0; i + 1 < path.size(); ++i) { // помечание ребер пути как размещенных
            int u = path[i], v = path[i+1];
            for (auto [nxt, eid] : adj[u]) {
                if (nxt == v && !edge_placed[eid]) {
                    edge_placed[eid] = true;
                    break;
                }
            }
        }
        for (int v : path) in_H[v] = true; // помечание вершин пути в H
        
        vector<int> F = faces[face_idx]; // разбиение грани на две с помощью уложенного пути 
        int idx1 = -1, idx2 = -1;
        for (size_t i = 0; i < F.size(); ++i) {
            if (F[i] == c1) idx1 = i;
            if (F[i] == c2) idx2 = i;
        }
        
        vector<int> F1, F2; 
        int curr_idx = idx1;
        while (true) { // формирование первой новой грани
            F1.push_back(F[curr_idx]); // поход по старой границе
            if (curr_idx == idx2) break;
            curr_idx = (curr_idx + 1) % F.size();
        }
        for (int i = (int)path.size() - 2; i >= 1; --i) { 
            F1.push_back(path[i]); // возврат по новому пути (обратный порядок)
        }
        
        F2.push_back(c1); // формировние второй новой грани
        for (size_t i = 1; i + 1 < path.size(); ++i) {
            F2.push_back(path[i]); // поход по новому пути
        }
        curr_idx = idx2;
        while (curr_idx != idx1) {
            F2.push_back(F[curr_idx]); // возврат по оставшейся старой границе
            curr_idx = (curr_idx + 1) % F.size();
        }
        
        faces[face_idx] = F1; // замена старой грани на первую новую
        faces.push_back(F2); // вторую новую добавление в конец
    }
    
    return true;
}

void dfs_biconnected(int v, int p_edge) { // алгоритм Тарьяна для поиска мостов и компонент двусвязности (блоков)
    visited[v] = true; // инициализация вершины
    tin[v] = low[v] = timer++; // время входа в вершину, мин время из поддерева v по обратным ребрам
    for (auto [to, id] : adj_global[v]) { // перебор ребер
        if (id == p_edge) continue;
        if (visited[to]) { // обработка обратного ребра (цикла)
            low[v] = min(low[v], tin[to]);
            if (tin[to] < tin[v]) {
                st.push_back(id); // добавление обратного ребра в стек
            }
        } else { // обработка древестного ребра и спуск
            st.push_back(id); // ребро в стек
            dfs_biconnected(to, id); // рекурсивно пошел в ребро 
            low[v] = min(low[v], low[to]); // обновление low[v]
            
            if (low[to] >= tin[v]) { // из to и поддерева нет путь до вершины раньше v - v-to мост или блок двусвязности 
                vector<int> comp_edges; // найденный блок 
                while (true) { // достававние пройденных до этого ребер
                    int eid = st.back(); st.pop_back();
                    comp_edges.push_back(eid);
                    if (eid == id) break;
                }
                
                set<int> vset; // подсчет верщин и ребер в блоке
                for (int eid : comp_edges) {
                    vset.insert(edges_global[eid].u);
                    vset.insert(edges_global[eid].v);
                }
                int n_c = vset.size();
                int m_c = comp_edges.size();
                
                if (n_c <= 4 || m_c == 1) { // если в блоке <= 4 вершин или мосты всегда планарны
                } else if (m_c > 3 * n_c - 6) { // если ребер слишком много - не планарный
                    is_planar_graph = false; // проверка по формуле Эйлера
                } else { // переиндексация вершин блока для запуска ядра
                    vector<int> vmap(n_global, -1);
                    int idx = 0;
                    for (int vv : vset) vmap[vv] = idx++;
                    
                    vector<vector<pair<int,int>>> local_adj(n_c); // мини граф блока
                    vector<Edge> local_edges;
                    for (int eid : comp_edges) {
                        int u = vmap[edges_global[eid].u];
                        int v = vmap[edges_global[eid].v];
                        int lid = local_edges.size();
                        local_edges.push_back({u, v, lid});
                        local_adj[u].push_back({v, lid});
                        local_adj[v].push_back({u, lid});
                    }
                    
                    if (!is_planar_core(n_c, local_adj, local_edges)) { // запуск проверки для блока
                        is_planar_graph = false;}
                }
            }
        }
    }
}

void run(const string& inputFile, const string& outputFile) {
    ifstream fin(inputFile); // считывание списка смежности
    if (!fin) throw runtime_error("Cannot open " + inputFile);
    int n;
    if (!(fin >> n) || n < 0) throw runtime_error("Bad vertex count");
    string line;
    getline(fin, line);
    
    vector<vector<int>> raw_adj(n); // защита от некорректных данных
    for (int u = 0; u < n; ++u) {
        if (!getline(fin, line)) throw runtime_error("Unexpected EOF");
        istringstream iss(line);
        int v;
        while (iss >> v) {
            if (v < 0 || v >= n) throw runtime_error("Invalid vertex");
            raw_adj[u].push_back(v);
        }
    }
    
    n_global = n; // очистка графа и подготовка памяти
    adj_global.assign(n, {});
    edges_global.clear();
    set<pair<int,int>> edge_set; // почищенный граф
    int eid = 0;
    
    for (int u = 0; u < n; ++u) { // уборка петель и дублей ребер
        for (int v : raw_adj[u]) {
            if (u == v) continue;
            int a = min(u, v), b = max(u, v);
            if (edge_set.count({a, b})) continue; // если такое ребро уже было - пропускаем
            edge_set.insert({a, b});
            edges_global.push_back({u, v, eid});
            adj_global[u].push_back({v, eid});
            adj_global[v].push_back({u, eid});
            eid++;
        }
    }
    
    tin.assign(n, -1); // время входа в вершину (умолч -1)
    low.assign(n, -1); // минимальное время, достижимое из поддерева
    visited.assign(n, false); // посещенные вершины
    timer = 0; // глобальный счетчик времени для DFS
    st.clear(); // стек для хранения ребер (для поиска компонент двусвязности)
    is_planar_graph = true; // глобальный флаг, пока планарен
    
    for (int i = 0; i < n; ++i) { // запуск DFS алгоритма проверки планарности
        if (!visited[i]) {dfs_biconnected(i, -1);}
    }
    
    ofstream fout(outputFile); // запись результата
    if (!fout) throw runtime_error("Cannot write " + outputFile);
    if (is_planar_graph) { 
        fout << "planar\n";
    } else {
        fout << "not planar\n";
    }
}

} 

// КРАСНО-ЧЁРНОЕ ДЕРЕВО

namespace part3 {

class RBTree { // класс красно-черного дерева
    struct Node { // узел дерева
        ll key;
        bool red; // цвет: true - красный, false - черный
        Node *left, *right, *parent; // указатели на потомков и родителя
        Node(ll k, bool r, Node* nil) // nil - всегда черный
            : key(k), red(r), left(nil), right(nil), parent(nil) {}
    };

    Node* nil; // общий чёрный сентинел-лист вместо nullptr
    Node* root; // корень дерева
    size_t nodeCount; // количество элементов

    void rotateLeft(Node* x) { // левый поворот для балансировки
        Node* y = x->right; // y — это правый ребенок x
        x->right = y->left; // левое поддерево y становится правым поддеревом x
        if (y->left != nil) y->left->parent = x; // починка родителя для пересаженного поддерева
        y->parent = x->parent; // y теперь на месте x (у него тот же родитель)
        if (x->parent == nil) root = y; // если x был корнем, то новый корень — y
        else if (x == x->parent->left)  x->parent->left = y; // x был левым — теперь там y
        else x->parent->right = y; // x был правым — теперь там y
        y->left = x; // x становится левым ребенком y
        x->parent = y; // чиним родителя для x
    }
    
    void rotateRight(Node* x) { // правый поворот для балансировки (симметрично левому)
        Node* y = x->left; 
        x->left = y->right;
        if (y->right != nil) y->right->parent = x;
        y->parent = x->parent;
        if (x->parent == nil) root = y;
        else if (x == x->parent->right) x->parent->right = y;
        else x->parent->left = y;
        y->right = x;
        x->parent = y;
    }
    
    void insertFixup(Node* z) { // восстановление свойств после вставки (перекраски и повороты)
        while (z->parent->red) { // если красный-красный
            if (z->parent == z->parent->parent->left) {
                Node* y = z->parent->parent->right; // дядя (брат родителя)
                if (y->red) { // случай 1: дядя красный
                    z->parent->red = false; // отец становится черным
                    y->red = false; // дядя становится черным
                    z->parent->parent->red = true; // дедушка становится красным
                    z = z->parent->parent; // поднимаемся на дедушку и проверяем его
                } else { // дядя черный
                    if (z == z->parent->right) { // случай 2: зигзаг (правый ребенок)
                        z = z->parent;
                        rotateLeft(z); // левый поворот, чтобы выпрямить
                    }
                    // случай 3: прямая линия (левый ребенок)
                    z->parent->red = false; // отец становится черным
                    z->parent->parent->red = true; // отец становится черным
                    rotateRight(z->parent->parent); // правый поворот вокруг дедушки
                }
            } else { // симметрично для правого поддерева
                Node* y = z->parent->parent->left;
                if (y->red) {
                    z->parent->red = false;
                    y->red = false;
                    z->parent->parent->red = true;
                    z = z->parent->parent;
                } else {
                    if (z == z->parent->left) {
                        z = z->parent;
                        rotateRight(z);
                    }
                    z->parent->red = false;
                    z->parent->parent->red = true;
                    rotateLeft(z->parent->parent);
                }
            }
        }
        root->red = false; // корень всегда черный
    }

    // Вспомогательная функция для замены поддерева (при удалении)
    void transplant(Node* u, Node* v) { // пересадка поддерева для замены поддерева 
        if (u->parent == nil) root = v;
        else if (u == u->parent->left) u->parent->left  = v;
        else u->parent->right = v;
        v->parent = u->parent;
    }
    
    Node* minimum(Node* x) const { // поиск минимального узла в поддереве в самом левом узле
        while (x->left != nil) x = x->left; 
        return x; 
    }
    
    Node* findNode(ll key) const { // поиск узла по ключу тип бинарный
        Node* x = root;
        while (x != nil && x->key != key)
            x = (key < x->key) ? x->left : x->right;
        return x;
    }
    
    void deleteFixup(Node* x) { // восстановление свойств после удаления черного узла (обработка "двойного черного")
        while (x != root && !x->red) {
            if (x == x->parent->left) {
                Node* w = x->parent->right; // брат
                if (w == nil) { x = x->parent; continue; }
                if (w->red) { // случай 1: брат красный
                    w->red = false; // брата черн
                    x->parent->red = true; // род в красн
                    rotateLeft(x->parent); // левый поворот вокруг родителя
                    w = x->parent->right; // к случ 2, 3, 4
                }
                if (!w->left->red && !w->right->red) { // случай 2: дети брата черные
                    w->red = true; // брат в красный
                    x = x->parent; // двойная чернота на родителя
                } else {
                    if (!w->right->red) { // случай 3: правый ребенок черный, левый красный
                        w->left->red = false; // лев ребенка брата в черн
                        w->red = true; // брата в красный
                        rotateRight(w); // правый поворот вокруг брата
                        w = x->parent->right; // к случ 4 
                    }
                    // случай 4: правый ребенок красный, брат черный
                    w->red = x->parent->red; // брата в цвет родителя
                    x->parent->red = false; // родителя в черный
                    w->right->red = false; // правого реб брата в черный
                    rotateLeft(x->parent); // левый поворот вокруг родителя
                    x = root; // остановка цикла 
                }
            } else { // симметрично для левого поддерева
                Node* w = x->parent->left;
                if (w == nil) { x = x->parent; continue; }
                if (w->red) {
                    w->red = false;
                    x->parent->red = true;
                    rotateRight(x->parent);
                    w = x->parent->left;
                }
                if (!w->right->red && !w->left->red) {
                    w->red = true;
                    x = x->parent;
                } else {
                    if (!w->left->red) {
                        w->right->red = false;
                        w->red = true;
                        rotateLeft(w);
                        w = x->parent->left;
                    }
                    w->red = x->parent->red;
                    x->parent->red = false;
                    w->left->red = false;
                    rotateRight(x->parent);
                    x = root;
                }
            }
        }
        x->red = false; // x в черный
    }

    void inorderHelper(Node* x, vector<ll>& out) const { // симметричный обход (вывод в отсортированном порядке)
        if (x == nil) return;
        inorderHelper(x->left, out);
        out.push_back(x->key);
        inorderHelper(x->right, out);
    }
    
    int heightHelper(Node* x) const { // подсчет высоты дерева
        if (x == nil) return 0;
        return 1 + max(heightHelper(x->left), heightHelper(x->right));
    }
    
    bool checkRedRed(Node* x) const { // проверка свойства: у красного узла не может быть красных детей
        if (x == nil) return true;
        if (x->red && (x->left->red || x->right->red)) return false;
        return checkRedRed(x->left) && checkRedRed(x->right);
    }
    
    bool checkBH(Node* x, int& bh) const { // проверка черной высоты: все пути от узла до листьев должны иметь одинаковое число черных узлов
        if (x == nil) { bh = 0; return true; }
        int lbh, rbh;
        if (!checkBH(x->left,  lbh)) return false;
        if (!checkBH(x->right, rbh)) return false;
        if (lbh != rbh) return false;
        bh = (x->red ? 0 : 1) + lbh;
        return true;
    }
    
    void destroy(Node* x) { // рекурсивное удаление всех узлов (для деструктора)
        if (x == nil) return;
        destroy(x->left); destroy(x->right); delete x;
    }

public:
    RBTree() : nodeCount(0) { // конструктор
        nil = new Node(0, false, nullptr);
        nil->left = nil->right = nil->parent = nil; // nil ссылается сам на себя
        root = nil;
    }
    
    ~RBTree() { destroy(root); delete nil; } // деструктор
    
    RBTree(const RBTree&) = delete; // запрет копирования (чтобы не было двойного удаления)
    RBTree& operator=(const RBTree&) = delete;

    size_t size() const { return nodeCount; }
    bool search(ll key) const { return findNode(key) != nil; }

    void insert(ll key) { // вставка ключа
        if (search(key)) return; // дубликаты игнорируем
        Node* z = new Node(key, true, nil); // новый узел всегда красный
        Node* y = nil;
        Node* x = root;
        while (x != nil) { // спуск по бинарному дереву поиска
            y = x;
            x = (key < x->key) ? x->left : x->right;
        }
        z->parent = y;
        if (y == nil) root = z; // если дерево было пустым, z становится корнем
        else if (key < y->key) y->left  = z; // вставляем слева
        else y->right = z; // вставляем справа
        ++nodeCount;
        insertFixup(z); // запуск балансировки
    }

    bool remove(ll key) { // удаление ключа
        Node* z = findNode(key);
        if (z == nil) return false; // узел не найден
        Node* y = z; // y — узел, который физически будет удален из дерева
        bool yRed = y->red; // запоминаем его цвет
        Node* x; // x — ребенок, который встанет на место y
        if (z->left == nil) { // нет левого ребенка
            x = z->right;
            transplant(z, z->right); // пересаж правого на место z 
        } else if (z->right == nil) { // нет правого ребенка
            x = z->left;
            transplant(z, z->left); // симметрично
        } else { // два ребенка
            y = minimum(z->right); // находим "наследника" (минимум в правом поддереве)
            yRed = y->red; // запоминаем цвет наследника
            x = y->right; // правый ребенок наследника (у наследника нет левого по определению)
            if (y->parent == z) {
                x->parent = y; // если наследник — прямой ребенок z, просто чиним родителя у x
            } else {
                transplant(y, y->right); // вырезаем наследника с его старого места
                y->right = z->right; // прикрепляем к наследнику правое поддерево z
                y->right->parent = y;
            }
            transplant(z, y); // ставим наследника на место z
            y->left = z->left; // прикрепляем к наследнику левое поддерево z
            y->left->parent = y;
            y->red = z->red; // наследник принимает цвет удаляемого узла
        }
        if (!yRed) deleteFixup(x); // если удалили черный узел - балансируем
        delete z; // освобождение памяти
        --nodeCount;
        return true;
    }

    // публичные обертки для получения информации
    void inorder(vector<ll>& out) const { inorderHelper(root, out); }
    int  height() const { return heightHelper(root); }
    int  blackHeight() const { int bh; return checkBH(root, bh) ? bh : -1; }

    bool checkInvariants(string& reason) const { // проверка всех свойств красно-черного дерева
        if (root != nil && root->red) { reason = "root is red"; return false; }
        if (!checkRedRed(root)) { reason = "red node has red child"; return false; }
        int bh;
        if (!checkBH(root, bh)) { reason = "black heights inconsistent"; return false; }
        return true;
    }
};

static vector<ll> parseArray(const string& path) { // чтение числового массива из файла
    ifstream fin(path);
    if (!fin) throw runtime_error("Cannot open " + path);
    vector<ll> arr;
    ll x;
    while (fin >> x) arr.push_back(x);
    if (!fin.eof())
        throw runtime_error("Non-numeric data in " + path);
    return arr;
}

static void writeReport(const RBTree& tree, const string& path) { // генерация и запись текстового отчета в файл
    vector<ll> inOrder;
    tree.inorder(inOrder);

    vector<ll> sorted = inOrder;
    sort(sorted.begin(), sorted.end());
    bool sortedOK = (inOrder == sorted);
    string reason;
    bool invOK = tree.checkInvariants(reason);
    ofstream fout(path);
    if (!fout) throw runtime_error("Cannot write " + path);

    fout << "In tree (unique): " << tree.size() << "\n";
    fout << "In-order (sorted):";
    for (ll v : inOrder) fout << ' ' << v;
    fout << "\n";
    fout << "Height: " << tree.height() << "\n";
    fout << "Black height: " << tree.blackHeight() << "\n";
    fout << "In-order sorted check: " << (sortedOK ? "OK" : "FAILED") << "\n";
    fout << "RB invariants: " << (invOK ? string("OK") : ("FAILED: " + reason)) << "\n";
}

static void printHelp() { // вывод справки по командам
    cout << "Commands (examples):\n"
              << "  add 5 10       insert values\n"
              << "  del 5          delete value\n"
              << "  find 5         search value\n"
              << "  print          print sorted (in-order)\n"
              << "  stat           tree stats & invariants\n"
              << "  save [file]    save report (default: current -o)\n"
              << "  back           save & return to main menu\n";
}

void run(const string& inputFile, const string& outputFile) { // работа с деревом
    vector<ll> arr = parseArray(inputFile);
    RBTree tree;
    for (ll x : arr) tree.insert(x); // загрузка начального массива

    cout << "\nLoaded " << arr.size() << " values, unique in tree: " << tree.size() << "\n";
    printHelp();

    auto save = [&](const string& path) { // лямбда для сохранения
        writeReport(tree, path);
        cout << "Saved to " << path << "\n";
    };

    string line;
    while (true) {
        cout << "part3> " << flush;
        if (!getline(cin, line)) break; // EOF (Ctrl+D)
        istringstream iss(line);
        string cmd;
        iss >> cmd;

        if (cmd.empty()) continue;
        if (cmd == "back" || cmd == "q" || cmd == "exit") {
            save(outputFile);
            return;
        }
        if (cmd == "help") { printHelp(); continue; }
        if (cmd == "print") { // вывод элементов
            vector<ll> out;
            tree.inorder(out);
            cout << "In-order:";
            for (ll v : out) cout << ' ' << v;
            cout << "\n";
            continue;
        }
        if (cmd == "stat") { // статистика
            string reason;
            bool ok = tree.checkInvariants(reason);
            cout << "Size: " << tree.size() << ", Height: " << tree.height() << ", Black height: " << tree.blackHeight()
                      << ", Invariants: " << (ok ? "OK" : ("FAILED: " + reason)) << "\n";
            continue;
        }
        if (cmd == "save") { // сохранение
            string path;
            if (iss >> path) save(path);
            else save(outputFile);
            continue;
        }
        if (cmd == "add") { // добавление
            ll x; bool any = false;
            while (iss >> x) {
                any = true;
                if (tree.search(x))
                    cout << "Already exists: " << x << "\n";
                else {
                    tree.insert(x);
                    cout << "Inserted: " << x << "\n";
                }
            }
            if (!any) cout << "add requires a number\n";
            continue;
        }
        if (cmd == "del") { // удаление
            ll x; bool any = false;
            while (iss >> x) {
                any = true;
                if (tree.remove(x))
                    cout << "Deleted: " << x << "\n";
                else
                    cout << "Not found: " << x << "\n";
            }
            if (!any) cout << "del requires a number\n";
            continue;
        }
        if (cmd == "find") { // поиск
            ll x; bool any = false;
            while (iss >> x) {
                any = true;
                cout << "" << x << ": "
                          << (tree.search(x) ? "found" : "not found") << "\n";
            }
            if (!any) cout << "find requires a number\n";
            continue;
        }

        cout << "Unknown command: " << cmd << " (type 'help')\n";
    }

    save(outputFile); // сохранение при выходе
}

} 

int main() {
    cout << "Usage:\n"
         << "  1 <input.txt> [-o output.txt]   -- parallel Boruvka MST\n"
         << "  2 <input.txt> [-o output.txt]   -- planarity check (gamma)\n"
         << "  3 <input.txt> [-o output.txt]   -- red-black tree\n"
         << "Default output: ans.txt\n";

    while (true) {
        try {
            cout << "\nEnter command (e.g. '1 input.txt -o out.txt') or 'exit':\n";
            string line;
            if (!getline(cin, line)) break; // чтение строки от пользователя
            if (line == "exit" || line.empty()) break; // условие выхода

            vector<string> args = splitString(line); // разбиение на токены и разбор аргументов
            CliOptions opt = parseArgs(args);

            if (opt.part == "1") {
                part1::run(opt.input, opt.output);
                cout << "Part 1 finished. Check " << opt.output << endl;
            } else if (opt.part == "2") {
                part2::run(opt.input, opt.output);
                cout << "Part 2 finished. Check " << opt.output << endl;
            } else if (opt.part == "3") {
                part3::run(opt.input, opt.output);
                cout << "Part 3 finished. Check " << opt.output << endl;
            } else {
                throw runtime_error("Unknown part: " + opt.part);
            }
        } catch (const exception& e) { // обработка исключений
            cerr << "Error: " << e.what() << '\n';
        }
    }
    return 0;
}