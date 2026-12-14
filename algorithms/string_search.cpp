#include <iostream>
#include <fstream>
#include <vector>
#include <queue>
#include <string>
#include <sstream>
#include <windows.h>
#include <limits>
#include <cstdio>
#include <chrono>
#include <random>

using namespace std;

const int INPUT_FILE = 1, INPUT_CONSOLE = 2; // откуда читаем текст
const int ALGO_NAIVE = 1, ALGO_KMP = 2, ALGO_TRIE = 3; // какой алгоритм
const int OUT_CONSOLE = 1, OUT_FILE = 2; // куда выводим

const size_t MAX_TEXT_SIZE = 50ull * 1024 * 1024; // макс размер файла (50 МБ)
const size_t MAX_PATTERN_SIZE = 100000; // макс длина подстроки
const size_t MAX_PRINTED_POSITIONS = 100; // сколько позиций печатать

// НАИВНЫЙ АЛГОРИТМ O(n*m)

vector<int> naiveSearch(const string& text, const string& pattern) {
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res; // подстрока пустая или длиннее текста

    for (int i = 0; i + m <= n; ++i) { // проход по всему тексту, поиск начала 
        int j = 0;
        while (j < m && text[i + j] == pattern[j]) ++j; // сверка по одному символу
        if (j == m) res.push_back(i); // все символы совпали
    }
    return res;
}

// АЛГОРИТМ КНУТА-МОРРИСА-ПРАТТА O(n+m)

vector<int> buildPrefixFunction(const string& s) { // префикс-функция подстроки
    vector<int> pi(s.size(), 0); // для кажджой i длина наиб собств префикса который суффикс s 
    for (int i = 1; i < (int)s.size(); ++i) { // для каждого i вычисл длина наиб собств префикса
        int j = pi[i - 1];
        while (j > 0 && s[i] != s[j]) j = pi[j - 1]; // поиск совпадения
        if (s[i] == s[j]) ++j;
        pi[i] = j; // индекс совпадающего
    }
    return pi; // массив с длинами совпадений
}

vector<int> kmpSearch(const string& text, const string& pattern) { // как бы улучшенный наивный
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res; // подстрока пустая или длиннее текста

    vector<int> pi = buildPrefixFunction(pattern); // префикс-функция - получ таблица сдвигов

    int j = 0; // сколько символов подстроки совпало подряд 
    for (int i = 0; i < n; ++i) {
        while (j > 0 && text[i] != pattern[j]) j = pi[j - 1]; // при несовпадении прыг по табл до норм поз
        if (text[i] == pattern[j]) ++j; 
        if (j == m) { // если строка совпала 
            res.push_back(i - m + 1); // вычсил и сохран индекс начала вхождения 
            j = pi[j - 1]; // поиск возможного перекрывающего вхождения
        }
    }
    return res;
}

// ПРОСТОЙ АЛГОРИТМ ПОИСКА БОРОМ СТРОКИ
vector<int> trieSearch(const string& text, const string& pattern) {
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res;

    struct SimpleNode { // построение бора из подстроки
        int next[256];
        bool terminal = false;
        SimpleNode() { fill(begin(next), end(next), -1); }
    };
    vector<SimpleNode> trie;
    trie.reserve(m + 1);
    trie.emplace_back(); // корень
    int node = 0;
    for (unsigned char c : pattern) {
        if (trie[node].next[c] == -1) {
            trie[node].next[c] = (int)trie.size();
            trie.emplace_back();
        }
        node = trie[node].next[c];
    }
    trie[node].terminal = true; // цепочка узлов на выходе 

    for (int i = 0; i + m <= n; ++i) { // проход с каждой позиции текста попытка спуска по бору
        int cur = 0;
        for (int j = i; j < n; ++j) {
            unsigned char c = (unsigned char)text[j];
            int nx = trie[cur].next[c];
            if (nx == -1) break; // переход не найден - заново
            cur = nx;
            if (trie[cur].terminal) { // дошли до конца подстроки
                res.push_back(i);
                break; // одна подстрока — одно вхождение на i
            }
        } // наивный но через бор 
    }
    return res;
}

// АЛГОРИТМ ПОИСКА С БОРОМ Ахо-Корасик O(n + сумма длин образцов + число вхождений)

struct TrieNode { // узел дерева (бора)
    int next[256]; // массив индексов узлов ASCII + UTF-8 табл переходов по байтам
    int fail; // индкес узла - куда откатиться если перехода нет
    vector<int> out; // вектор длин 
    vector<int> outIdx; // индексы образцов (для мультипоиска)
    TrieNode() {
        fill(begin(next), end(next), -1);
        fail = 0;
    }
}; // память O(256 * число узлов)

vector<int> ahoCorasickSearch(const string& text, const string& pattern) { // поиск одной подстроки по дереву (автомату)
    vector<int> res;
    const int n = (int)text.size();
    const int m = (int)pattern.size();
    if (m == 0 || m > n) return res;

    vector<TrieNode> trie; // построение бора (цепочка одной подстроки)
    trie.reserve(m + 1);
    trie.emplace_back(); // корень - узел 0
    int node = 0;
    for (unsigned char c : pattern) { // приведение к беззнак байту (для кирилицы и спецсим)
        if (trie[node].next[c] == -1) {
            trie[node].next[c] = (int)trie.size(); // новому переходу - новый номер узла
            trie.emplace_back();
        }
        node = trie[node].next[c]; // спуск в узел
    }
    trie[node].out.push_back(m); // последний узел - конец

    queue<int> q; 
    for (int c = 0; c < 256; ++c) { // BFS расставление failure-ссылок в корень
        int v = trie[0].next[c];
        if (v != -1) {
            trie[v].fail = 0; // дети корня - односимвольные префиксы
            q.push(v);
        } else {
            trie[0].next[c] = 0; // из корня любой отсутствующий переход - в корень
        }
    }

    while (!q.empty()) { // BFS по остальным узлам 
        int u = q.front(); q.pop();
        for (int c = 0; c < 256; ++c) {
            int v = trie[u].next[c];
            if (v != -1) { // настоящий переход - расставить fail, унаследовать out 
                trie[v].fail = trie[trie[u].fail].next[c]; 
                for (int len : trie[trie[v].fail].out)
                    trie[v].out.push_back(len);
                q.push(v);
            } else { // прохода нет - замыкание через fail ссылку родителя
                trie[u].next[c] = trie[trie[u].fail].next[c];
            }
        }
    }

    int state = 0;
    for (int i = 0; i < n; ++i) { // проход по тексту по автомату
        unsigned char c = (unsigned char)text[i]; // приведение к беззнак байту (для кирилицы и спецсим)
        state = trie[state].next[c]; // текущее состояние автомата (какой префикс подстроки накоплен)
        for (int len : trie[state].out) // только один переход на символ
            res.push_back(i - len + 1); 
    }
    return res;
}

vector<vector<int>> trieSearchMulti(const string& text, const vector<string>& patterns) { // мультипоиск
    vector<vector<int>> res(patterns.size()); // позиции вхождений i-й подстроки
    const int n = (int)text.size();
    if (patterns.empty() || n == 0) return res;

    vector<TrieNode> trie; // бор из ВСЕХ образцов
    size_t totalLen = 0;
    for (auto& p : patterns) totalLen += p.size();
    trie.reserve(totalLen + 1); // выделение памяти для скорости (худш случ)
    trie.emplace_back(); // корень дерева

    for (int idx = 0; idx < (int)patterns.size(); ++idx) { // построение бора преф дерева
        const string& p = patterns[idx];
        if (p.empty() || (int)p.size() > n) continue;
        int node = 0;
        for (unsigned char c : p) { // приведение к беззнак байту (для кирилицы и спецсим)
            if (trie[node].next[c] == -1) { // из текущ узла нет стрелки
                trie[node].next[c] = (int)trie.size(); // новый узел
                trie.emplace_back(); // его номер
            }
            node = trie[node].next[c];
        }
        trie[node].out.push_back((int)p.size()); // фиксация конца слова, послед узел - длина слова
        trie[node].outIdx.push_back(idx); // порядковый номер слова. узел создан
    }

    queue<int> q; // BFS - failure-ссылки и замыкание переходов, дерево - автомат
    for (int c = 0; c < 256; ++c) { // настройка детей корня (переходы не к корню, а быстро)
        int v = trie[0].next[c];
        if (v != -1) { trie[v].fail = 0; q.push(v); }
        else trie[0].next[c] = 0;
    }
    while (!q.empty()) { // обход в ширину, по уровням проверка след букв из 256
        int u = q.front(); q.pop();
        for (int c = 0; c < 256; ++c) {
            int v = trie[u].next[c];
            if (v != -1) { // если переход по букве существует в боре
                trie[v].fail = trie[trie[u].fail].next[c];
                int f = trie[v].fail;
                for (size_t k = 0; k < trie[f].out.size(); ++k) { // наследование ответов
                    trie[v].out.push_back(trie[f].out[k]);
                    trie[v].outIdx.push_back(trie[f].outIdx[k]);
                } // тип "апельсин" и "син" будут кидаться оба при входе "апельсин"
                q.push(v); // сохран
            } else { // перехода нет -1
                trie[u].next[c] = trie[trie[u].fail].next[c];
            }
        }
    } // таблица - полный граф, автомат собран

    int state = 0; // ОДИН проход по тексту
    for (int i = 0; i < n; ++i) { // чтение по букве, за шаг - смена сост
        unsigned char c = (unsigned char)text[i]; // приведение к беззнак байту (для кирилицы и спецсим)
        state = trie[state].next[c];
        for (size_t k = 0; k < trie[state].out.size(); ++k) { // проверка массива сост, если не пуст - найдено слово/а 
            int len = trie[state].out[k];
            int idx = trie[state].outIdx[k];
            res[idx].push_back(i - len + 1); // индекс начала каждого слова ++
        }
    }
    return res;
}

// ВСПОМОГАТЕЛЬНЫЕ

string utf8Preview(const string& s, size_t limit) { // Безопасно обрезает UTF-8 строку до ~limit байт, не разрезая символ
    if (s.size() <= limit) return s;
    size_t cut = limit;
    while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) --cut;
    return s.substr(0, cut) + "...";
} 

void toLowerUTF8(string& s) { // приведение к единому регистру
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { // ASCII
            if (c >= 'A' && c <= 'Z') s[i] = c + 32;
            ++i;
        } else if (c == 0xD0) { // старт кириллицы (А-Я, Ё)
            unsigned char c2 = (unsigned char)s[i + 1];
            if (c2 >= 0x90 && c2 <= 0x9F) {   // А-П  -> а-п
                s[i + 1] = c2 + 0x20;
            } else if (c2 >= 0xA0 && c2 <= 0xAF) { // Р-Я -> р-я (переход D0->D1)
                s[i] = 0xD1;
                s[i + 1] = c2 - 0x20;
            } else if (c2 == 0x81) { // Ё -> ё
                s[i] = 0xD1;
                s[i + 1] = 0x91;
            }
            i += 2;
        } else { // прочие многобайтовые - пропуск
            if ((c & 0xE0) == 0xC0) i += 2;
            else if ((c & 0xF0) == 0xE0) i += 3;
            else if ((c & 0xF8) == 0xF0) i += 4;
            else ++i;
        }
    }
}

string algorithmName(int a) { // название алгоритма для вывода
    if (a == ALGO_NAIVE) return "наивный";
    if (a == ALGO_KMP) return "Кнута-Морриса-Пратта";
    return "бор";
}

enum ReadStatus { READ_OK, READ_EXIT, READ_ERROR }; // статус чтения

void clearCin() { // очистка буфера
    if (cin.fail()) {
        cin.clear();
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
    }
}

void trimTrailingCR(string& s) { // убрать \r\n в конце (Windows-буфер)
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n'))
        s.pop_back();
}

bool parseToken(const string& token, int& value) { // защита от букв
    try {
        size_t pos = 0;
        value = stoi(token, &pos);
        while (pos < token.size() && isspace((unsigned char)token[pos])) ++pos;
        return pos == token.size();
    } catch (...) {
        return false; // переполнение или не число
    }
}

int chooseFromMenu(const string& title, const vector<string>& items) { // меню выбора
    int fails = 0;
    while (true) {
        cout << "\n" << title << "\n";
        for (size_t i = 0; i < items.size(); ++i)
            cout << (i + 1) << ". " << items[i] << "\n";
        cout << "exit - выход\n> ";

        string s;
        if (!getline(cin, s)) return 0; // Ctrl+Z/Ctrl+D
        if (s == "exit") return 0;

        int idx;
        if (parseToken(s, idx) && idx >= 1 && idx <= (int)items.size())
            return idx;

        ++fails; // после 3 опечаток подсказка
        if (fails >= 3)
            cout << "Подсказка: введите число от 1 до " << items.size()
                 << " или 'exit' для выхода.\n";
        else
            cout << "Введите число от 1 до " << items.size() << " или exit!\n";
    }
}

ReadStatus readFilename(string& filename) { // проверка имени файла
    while (true) {
        cout << "Введите имя файла (exit - выход): ";
        if (!getline(cin, filename)) return READ_EXIT;
        trimTrailingCR(filename);

        size_t start = filename.find_first_not_of(" \t"); // обрезка внешних пробелов/табов
        size_t end   = filename.find_last_not_of(" \t");
        if (start == string::npos) {
            cout << "Ошибка: имя файла не может быть пустым.\n";
            continue;
        }
        filename = filename.substr(start, end - start + 1);

        if (filename == "exit") return READ_EXIT;
        if (filename.find_first_of("<>\"|?*") != string::npos) { // недопустимые в Windows символы
            cout << "Ошибка: имя содержит недопустимые символы (< > \" | ? *).\n";
            continue;
        }
        return READ_OK;
    }
}

ReadStatus readTextFromFile(const string& filename, string& text) { // чтение текста из файла
    text.clear();
    ifstream fin(filename, ios::binary);
    if (!fin.is_open()) {
        cout << "Ошибка: не удалось открыть файл '" << filename << "'.\n";
        return READ_ERROR;
    }

    fin.seekg(0, ios::end); // проверка размера до чтения
    streamoff size = fin.tellg();
    if (size < 0) {
        cout << "Ошибка: не удалось определить размер файла.\n";
        return READ_ERROR;
    }
    if ((size_t)size > MAX_TEXT_SIZE) {
        cout << "Ошибка: файл слишком большой (" << (size_t)size
             << " байт). Максимум: " << MAX_TEXT_SIZE << " байт.\n";
        return READ_ERROR;
    }
    if (size == 0) {
        cout << "Ошибка: файл пуст.\n";
        return READ_ERROR;
    }

    fin.seekg(0, ios::beg);
    text.resize((size_t)size);
    fin.read(&text[0], (streamsize)size);
    if (fin.bad()) {
        cout << "Ошибка чтения файла.\n";
        return READ_ERROR;
    }
    text.resize((size_t)fin.gcount());
    if (text.empty()) {
        cout << "Ошибка: файл пуст.\n";
        return READ_ERROR;
    }

    const size_t PREVIEW_LIMIT = 300;
    cout << "\n--- Начало файла '" << filename << "' ("
        << text.size() << " байт) ---\n";
    cout << utf8Preview(text, PREVIEW_LIMIT) << "\n";
    cout << "--- Конец фрагмента ---\n\n";
    
    return READ_OK;
}

ReadStatus readTextFromConsole(string& text) { // ввод текста с клавиатуры
    text.clear();
    cout << "Введите текст (exit - выход):\n";
    clearCin();
    if (!getline(cin, text)) return READ_EXIT;
    trimTrailingCR(text);
    if (text == "exit") return READ_EXIT;
    if (text.empty()) {
        cout << "Ошибка: пустой текст.\n";
        return READ_ERROR;
    }
    return READ_OK;
}

ReadStatus readPattern(string& pattern) { // ввод искомой подстроки
    cout << "Введите искомую подстроку (exit - выход): ";
    clearCin();
    if (!getline(cin, pattern)) return READ_EXIT;
    trimTrailingCR(pattern);

    if (pattern == "exit") return READ_EXIT;
    if (pattern.empty()) {
        cout << "Ошибка: пустая подстрока.\n";
        return READ_ERROR;
    }
    if (pattern.size() > MAX_PATTERN_SIZE) {
        cout << "Ошибка: подстрока слишком длинная (" << pattern.size()
             << "). Максимум: " << MAX_PATTERN_SIZE << ".\n";
        return READ_ERROR;
    }
    return READ_OK;
}

// ТЕСТИРОВАНИЕ

int testsPassed = 0, testsFailed = 0;

void check(const string& name, bool ok) { // подсчет тестов
    cout << "  " << name << " - " << (ok ? "[PASS]" : "[FAIL]") << "\n";
    ok ? ++testsPassed : ++testsFailed;
}

class CinRedirect { // подмена cin на заданный поток
    streambuf* old;
public:
    CinRedirect(istringstream& iss) : old(cin.rdbuf(iss.rdbuf())) {}
    ~CinRedirect() { cin.rdbuf(old); cin.clear(); }
};

class CoutSilencer { // заглушить cout на время жизни
    streambuf* old;
    ostringstream sink;
public:
    CoutSilencer() : old(cout.rdbuf(sink.rdbuf())) {}
    ~CoutSilencer() { cout.rdbuf(old); }
};

void makeFile(const string& name, const string& content) {
    ofstream(name, ios::binary) << content;
}
void removeFile(const string& name) {
    std::remove(name.c_str());
}

void runTests() {
    cout << "ТЕСТИРОВАНИЕ ПРОГРАММЫ:\n\n";

    cout << "Блок A. Корректность алгоритмов\n";
    auto all3 = [](const string& t, const string& p) {
        auto r1 = naiveSearch(t, p);
        auto r2 = kmpSearch(t, p);
        auto r3 = trieSearch(t, p);
        auto r4 = ahoCorasickSearch(t, p);
        return (r1 == r2 && r2 == r3 && r3 == r4) ? r1 : vector<int>{-999};
    };
    { check("A1. \"abcabcabc\"/\"abc\" -> {0,3,6} (все 3)",
            all3("abcabcabc", "abc") == vector<int>({0,3,6})); }
    { check("A2. Перекрытия \"aaaaa\"/\"aa\" -> {0,1,2,3} (все 3)",
            all3("aaaaa", "aa") == vector<int>({0,1,2,3})); }
    { check("A3. Не найдено (все 3)", all3("abcdef", "xyz").empty()); }
    { check("A4. Подстрока длиннее текста (все 3)",
            all3("ab", "abcdef").empty()); }
    { check("A5. Пустой текст (все 3)", all3("", "a").empty()); }
    { check("A6. Паттерн = весь текст (все 3)",
            all3("hello", "hello") == vector<int>({0})); }
    { check("A7. Вхождения в начале и конце (все 3)",
            all3("hello world hello", "hello") == vector<int>({0,12})); }
    { string t = "кот сидит на окне, кот умывается, и кот мурлычет";
      check("A8. Русский текст: 3 вхождения \"кот\" (все 3)",
            all3(t, "кот").size() == 3);}
    {string t = "кот, котик и котёнок";
      check("A9. \"кот\" внутри \"котик\" и \"котёнок\" (все 3)",
            all3(t, "кот").size() == 3);}
    {   string t = "Кот и КОТ и кот";
        string p = "кОт";
        string tl = t, pl = p;
        toLowerUTF8(tl); toLowerUTF8(pl);
        auto r1 = naiveSearch(tl, pl);
        auto r2 = kmpSearch  (tl, pl);
        auto r3 = trieSearch (tl, pl);
        auto r4 = ahoCorasickSearch(tl, pl);
        check("A10. Регистронезависимый поиск \"кОт\" -> 3 вхождения",
            r1.size() == 3 && r1 == r2 && r2 == r3 && r3 == r4);
    }

    cout << "\nБлок B. Согласованность алгоритмов\n";
    { string t(1000, 'a');
      check("B1. Adversarial \"a\"*1000 / \"aaab\" - все три пусты",
            all3(t, "aaab").empty()); }
    { mt19937 rng(42);
      string t;
      for (int i = 0; i < 1000; ++i) t += char('a' + rng() % 5);
      auto r = all3(t, "abc");
      check("B2. Случайный текст 1000 / \"abc\" - все три совпали",
            !(r.size() == 1 && r[0] == -999)); }

    cout << "\nБлок C. Валидация ввода\n";
    { int v;
      bool ok = parseToken("42", v) && v == 42 && !parseToken("abc", v)
             && !parseToken("", v) && !parseToken("999999999999999999999", v);
      check("C1. parseToken: валид / буквы / пусто / переполнение", ok); }
    { string p;
      istringstream in("\nexit\n"); CinRedirect r(in);
      bool ok;
      { CoutSilencer q;
        ok = readPattern(p) == READ_ERROR;
        ok = ok && readPattern(p) == READ_EXIT; }
      check("C2. readPattern: пустая -> ERROR, exit -> EXIT", ok); }
    { string t;
      istringstream in("\nexit\n"); CinRedirect r(in);
      bool ok;
      { CoutSilencer q;
        ok = readTextFromConsole(t) == READ_ERROR;
        ok = ok && readTextFromConsole(t) == READ_EXIT; }
      check("C3. readTextFromConsole: пусто -> ERROR, exit -> EXIT", ok); }
    { string f;
      istringstream in("\nbad<>name.txt\nok.txt\n"); CinRedirect r(in);
      bool ok;
      { CoutSilencer q;
        ok = readFilename(f) == READ_OK && f == "ok.txt"; }
      check("C4. readFilename: пусто + спецсимволы -> переспрос -> ok.txt", ok); }
    { int v;
      istringstream in("garbage\n1\nexit\n"); CinRedirect r(in);
      bool ok;
      { CoutSilencer q;
        ok = chooseFromMenu("?", {"A","B"}) == 1;
        ok = ok && chooseFromMenu("?", {"A","B"}) == 0; }
      check("C5. chooseFromMenu: мусор -> переспрос, exit -> 0", ok); }

    cout << "\nБлок D. Работа с файлами\n";
    { string t;
      makeFile("__t1.txt", "line1\nline2\nline3");
      bool ok;
      { CoutSilencer q; ok = readTextFromFile("__t1.txt", t) == READ_OK && t == "line1\nline2\nline3"; }
      check("D1. Многострочный файл прочитан точно (с \\n)", ok);
      removeFile("__t1.txt"); }
    { string t;
      bool ok;
      { CoutSilencer q; ok = readTextFromFile("__nope__.txt", t) == READ_ERROR; }
      check("D2. Нет файла -> READ_ERROR", ok); }
    { string t;
      makeFile("__t2.txt", "");
      bool ok;
      { CoutSilencer q; ok = readTextFromFile("__t2.txt", t) == READ_ERROR; }
      check("D3. Пустой файл -> READ_ERROR", ok);
      removeFile("__t2.txt"); }

    cout << "\nБлок E. trim CR\n"; // обрезка \r\n (Windows-буфер) и сохранность строки без \r
    { string a = "abc\r\n", b = "abc";
      trimTrailingCR(a); trimTrailingCR(b);
      check("E1. trim CR: с \\r\\n и без - оба -> \"abc\"",
            a == "abc" && b == "abc"); }

    cout << "\nБлок F. Тексты 100/500/1000 символов (из файлов)\n";
    struct FileCase { string fname; int size; int expected; };
    FileCase fileCases[] = {
        {"text_100.txt",  100,  3},
        {"text_500.txt",  500,  6},
        {"text_1000.txt", 1000, 10},
    };
    for (auto& fc : fileCases) {
        ifstream probe(fc.fname);
        if (!probe.is_open()) {
            cout << "  [SKIP] " << fc.fname
                 << " не найден (положите рядом с программой)\n";
            continue;
        }
        probe.close();

        string t;
        ReadStatus st;
        { CoutSilencer q; st = readTextFromFile(fc.fname, t); }
        if (st != READ_OK) {
            check("F. " + fc.fname + " - не удалось прочитать", false);
            continue;
        }
        while (!t.empty() && isspace((unsigned char)t.back())) t.pop_back();

        auto r1 = naiveSearch(t, "fox");
        auto r2 = kmpSearch  (t, "fox");
        auto r3 = trieSearch (t, "fox");

        bool sizeOk  = (int)t.size() == fc.size;
        bool countOk = (int)r1.size() == fc.expected  && (int)r2.size() == fc.expected && (int)r3.size() == fc.expected;
        bool same    = (r1 == r2 && r2 == r3);

        string msg = "F. " + fc.fname + " (длина " + to_string(t.size())
                   + ", ожидалось " + to_string(fc.size) + "); \"fox\": найдено "
                   + to_string(r1.size()) + "/" + to_string(r2.size())
                   + "/" + to_string(r3.size()) + " (ожидалось "
                   + to_string(fc.expected) + ")";
        check(msg, sizeOk && countOk && same);
    }

    cout << "\nИтог: " << testsPassed << " из " << (testsPassed + testsFailed)
         << " тестов пройдено";
    if (testsFailed > 0) cout << " (" << testsFailed << " провалено)";
    cout << "\n";
}

// ЗАМЕР СКОРОСТИ

void runSpeedTest() { // генерация случайных текстов 100/500/1000/2000 (одна строка) и замер среднего времени
    cout << "\nЗАМЕР СКОРОСТИ\n";

    const string alphabet = "abcde";
    const string pattern  = "abcab";
    const int sizes[] = {100, 500, 1000, 2000};
    const int REPEATS = 100; // прогонов на каждый размер

    cout << "Подстрока: \"" << pattern << "\"\n";
    cout << "Текст: случайный из алфавита \"" << alphabet << "\"\n\n";

    mt19937 rng(12345); // фиксированный seed для воспроизводимости
    uniform_int_distribution<int> dist(0, (int)alphabet.size() - 1);

    for (int sz : sizes) {
        string text; // генерация текста
        text.reserve(sz);
        for (int i = 0; i < sz; ++i) text += alphabet[dist(rng)];

        vector<int> r1 = naiveSearch(text, pattern); // все три алгоритма должны совпасть
        vector<int> r2 = kmpSearch  (text, pattern);
        vector<int> r3 = trieSearch (text, pattern);
        bool consistent = (r1 == r2 && r2 == r3);

        cout << "Текст " << sz << " символов (совпадений: " << r1.size() << "):\n";
        if (!consistent)
            cout << "  [ВНИМАНИЕ: результаты алгоритмов не совпадают!]\n";

        using clk = chrono::high_resolution_clock;

        auto t1 = clk::now(); // наивный
        for (int k = 0; k < REPEATS; ++k) naiveSearch(text, pattern);
        auto t2 = clk::now();
        double naiveUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        t1 = clk::now(); // КМП
        for (int k = 0; k < REPEATS; ++k) kmpSearch(text, pattern);
        t2 = clk::now();
        double kmpUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        t1 = clk::now(); // бор
        for (int k = 0; k < REPEATS; ++k) trieSearch(text, pattern);
        t2 = clk::now();
        double trieUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        cout.setf(ios::fixed);
        cout.precision(3);
        cout << "  Наивный: " << naiveUs << " мкс\n";
        cout << "  КМП:     " << kmpUs << " мкс\n";
        cout << "  Бор:     " << trieUs << " мкс\n\n";
        cout.unsetf(ios::fixed);
    }
}

void runMultiPatternSpeedTest() { // N подстрок одновременно (мультипоиск)
    cout << "\nЗамер: поиск N подстрок одновременно\n";
    vector<string> patterns = { // словарь 
        "fox", "cat", "the", "and", "sat", "up", "sky", "was", "there", "then",
        "on", "mat", "dog", "ran", "hill", "sun", "quick", "brown", "jumped", "clear"
    };
    const int REPEATS = 1000;

    vector<string> coreWords = {"fox", "cat", "the", "and", "sat", "up", "sky", "was",
        "there", "then", "on", "mat", "dog", "ran", "hill", "sun","quick", "brown", "jumped", "clear"};

    for (int i = 0; i < 39; ++i) {
        coreWords.push_back("up");
        coreWords.push_back("on");
    }
    string core;
    for (size_t i = 0; i < coreWords.size(); ++i) {
        if (i) core += ' ';
        core += coreWords[i];
    }

    const vector<string> fillers = {
        "apple", "zebra", "banana", "purple", "silver", "golden",
        "winter", "summer", "ocean", "river", "valley", "forest",
        "garden", "music", "picture", "pencil", "window", "yellow",
        "dolphin", "pillow", "turtle", "cookie", "pebble", "planet",
        "guitar", "cheese", "butter", "coffee", "pepper"
    };

    struct TextCase { string label; int targetChars; };
    vector<TextCase> cases = { { "100 символов",  100 }, { "500 символов",  500 }, { "1000 символов", 1000 },{ "2000 символов", 2000 }};
    std::mt19937 rng(42); // воспроизводимость
    cout << "Подстрок: " << patterns.size() << "\n\n";
    using clk = chrono::high_resolution_clock;
    cout.setf(ios::fixed); cout.precision(3);

    for (const auto& c : cases) {
        string text = core;
        while (true) {
            const string& f = fillers[rng() % fillers.size()];
            if ((int)text.size() + 1 + (int)f.size() > c.targetChars) break;
            text += ' ';
            text += f;
        }
        while ((int)text.size() < c.targetChars) {
            int rem = c.targetChars - (int)text.size();
            if (rem >= 2) { text += ' '; text += 'x'; }
            else { text += ' '; }
        }

        size_t nNaive = 0, nKmp = 0, nTrie = 0;
        for (auto& p : patterns) nNaive += naiveSearch(text, p).size();
        for (auto& p : patterns) nKmp   += kmpSearch(text, p).size();
        {
            auto r = trieSearchMulti(text, patterns);
            for (auto& v : r) nTrie += v.size();
        }

        cout << c.label << " (символов " << text.size() << "):\n";
        if (nNaive != nKmp || nKmp != nTrie) {
            cout << "  [!!] РАСХОЖДЕНИЕ: naive=" << nNaive
                 << " kmp=" << nKmp << " trie=" << nTrie << "\n";
        } else if (nNaive != 100) {
            cout << "  [!!] ожидалось 100, получено " << nNaive << "\n";
        } else {
            cout << "  совпадений: " << nNaive << "\n";
        }

        auto t1 = clk::now();
        for (int k = 0; k < REPEATS; ++k) {
            size_t total = 0;
            for (auto& p : patterns) total += naiveSearch(text, p).size();
            (void)total;
        }
        auto t2 = clk::now();
        double naiveUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        t1 = clk::now();
        for (int k = 0; k < REPEATS; ++k) {
            size_t total = 0;
            for (auto& p : patterns) total += kmpSearch(text, p).size();
            (void)total;
        }
        t2 = clk::now();
        double kmpUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        t1 = clk::now();
        for (int k = 0; k < REPEATS; ++k) {
            auto r = trieSearchMulti(text, patterns);
            size_t total = 0;
            for (auto& v : r) total += v.size();
            (void)total;
        }
        t2 = clk::now();
        double trieUs = chrono::duration<double, micro>(t2 - t1).count() / REPEATS;

        cout << "  Наивный x" << patterns.size() << ": " << naiveUs << " мкс\n";
        cout << "  КМП x"     << patterns.size() << ": " << kmpUs   << " мкс\n";
        cout << "  Бор (1 проход): " << trieUs << " мкс\n\n";
    }
    cout.unsetf(ios::fixed);
}

// НАСТРОЙКИ ПРОГРАММЫ

struct Settings {
    int inputMode; // откуда текст
    string inputFile;
    string text;

    string pattern; // что искать
    int algorithm; // каким алгоритмом

    int outputMode; // куда результат
    string outputFile;

    bool caseInsensitive = false;
};

bool fillSettings(Settings& s) { // настройка поиска
    clearCin();

    while (true) { 
        s.inputMode = chooseFromMenu("Выберите способ ввода текста:",
            {"Чтение из файла .txt", "Ввод с клавиатуры"});
        if (!s.inputMode) return false;

        ReadStatus st;
        if (s.inputMode == INPUT_FILE) {
            if (readFilename(s.inputFile) != READ_OK) return false;
            st = readTextFromFile(s.inputFile, s.text);
        } else {
            st = readTextFromConsole(s.text);
        }
        if (st == READ_EXIT) return false;
        if (st == READ_OK) break;
        cout << "Попробуйте снова.\n";
    }

    while (true) {
        ReadStatus st = readPattern(s.pattern);
        if (st == READ_EXIT) return false;
        if (st == READ_OK) break;
        cout << "Попробуйте снова.\n";
    }

    if (s.pattern.size() > s.text.size()) {
        cout << "Внимание: подстрока (" << s.pattern.size()
             << " симв.) длиннее текста (" << s.text.size()
             << " симв.). Вхождений быть не может.\n";
    }

    s.algorithm = chooseFromMenu("Выберите алгоритм поиска:",
        {"Наивный алгоритм", "Кнута-Морриса-Пратта", "Бор (простой)"});
    if (!s.algorithm) return false;

    int reg = chooseFromMenu("Учитывать регистр?",
        {"Да (А и а — разные)", "Нет (А и а — одно и то же)"});
    if (!reg) return false;
    s.caseInsensitive = (reg == 2);

    s.outputMode = chooseFromMenu("Куда вывести результат?",
        {"Только в консоль", "В консоль и в файл"});
    if (!s.outputMode) return false;
    if (s.outputMode == OUT_FILE) {
        if (readFilename(s.outputFile) != READ_OK) return false;

        if (s.inputMode == INPUT_FILE && s.outputFile == s.inputFile) {
            cout << "Внимание: выходной файл совпадает с входным - "
                    "результат будет дописан в конец исходного файла.\n";
        }
    }

    return true;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "Программа для поиска подстроки в тексте.\n"
         << "Реализованы: наивный алгоритм, КМП, бор.\n"
         << "Для выхода введите exit.\n";

    cout << "\nЗапустить тесты? (y/n): "; // запуск тестов
    string testAns;
    if (!getline(cin, testAns)) return 0;
    if (!testAns.empty() && (testAns[0] == 'y' || testAns[0] == 'Y')) {
        runTests();
        cout << "\nНажмите Enter, чтобы перейти к обычной работе...";
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
        cin.get();
    }

    cout << "\nЗапустить замер скорости алгоритмов? (y/n): "; // замер скорости 
    string ans;
    if (!getline(cin, ans)) return 0;
    if (!ans.empty() && (ans[0] == 'y' || ans[0] == 'Y')) {
        runSpeedTest();
        runMultiPatternSpeedTest();
        cout << "\nНажмите Enter, чтобы перейти к обычной работе...";
        cin.get();
    }

    while (true) {
        Settings s; 
        if (!fillSettings(s)) break;

        string textForSearch = s.text; // нормализация копий
        string patternForSearch = s.pattern;
        if (s.caseInsensitive) {
            toLowerUTF8(textForSearch);
            toLowerUTF8(patternForSearch);
        }

        vector<int> positions; // запуск выбранного алгоритма
        if (s.algorithm == ALGO_NAIVE) positions = naiveSearch(textForSearch, patternForSearch);
        else if (s.algorithm == ALGO_KMP) positions = kmpSearch(textForSearch, patternForSearch);
        else positions = trieSearch(textForSearch, patternForSearch);

        ostringstream out; // результат в одну строку
        out << "Длина текста: " << s.text.size() << "\n";
        out << "Подстрока: " << s.pattern << "\n";
        out << "Алгоритм: " << algorithmName(s.algorithm) << "\n";
        out << "Найдено вхождений: " << positions.size() << "\n";
        if (!positions.empty()) {
            size_t shown = min(positions.size(), MAX_PRINTED_POSITIONS);
            out << "Позиции (с нуля): ";
            for (size_t i = 0; i < shown; ++i) {
                out << positions[i];
                if (i + 1 < shown) out << ' ';
            }
            if (positions.size() > shown)
                out << " ... и ещё " << (positions.size() - shown);
            out << "\n";
        } else {
            out << "Подстрока в тексте не найдена.\n";
        }

        cout << out.str();

        if (s.outputMode == OUT_FILE) { // запись в файл (дописывание в конец)
            ofstream fout(s.outputFile, ios::app);
            if (fout.is_open()) {
                fout << out.str();
                cout << "Результат дописан в файл: " << s.outputFile << '\n';
            } else {
                cerr << "Не удалось открыть файл: " << s.outputFile << '\n';
            }
        }
    }

    cout << "Вы вышли из программы.\n";
    return 0;
}