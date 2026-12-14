#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <windows.h>
#include <limits>
#include <cstdio>  
#include <sstream>

using namespace std;

int linearSearch(const vector<int>& arr, int key) { // линейный поиск до O(n)
    for (size_t i = 0; i < arr.size(); ++i)
        if (arr[i] == key) return (int)i;
    return -1;
}

int binarySearch(const vector<int>& arr, int key) { // бинарный поиск до O(log n)
    int left = 0, right = (int)arr.size() - 1;
    while (left <= right) {
        int mid = left + (right - left) / 2;
        if (arr[mid] == key) return mid;
        if (arr[mid] < key) left = mid + 1;
        else right = mid - 1;
    }
    return -1;
} 

void insertionSort(vector<int>& arr) { // сортировка вставками от O(n), O(nk) до O(n^2)
    for (size_t i = 1; i < arr.size(); ++i) {
        int key = arr[i];
        int j = (int)i - 1;
        while (j >= 0 && arr[j] > key) { arr[j+1] = arr[j]; --j; }
        arr[j+1] = key;
    }
}

void selectionSort(vector<int>& arr) { // сортировка выбором O(n^2)
    for (size_t i = 0; i < arr.size(); ++i) {
        size_t minIdx = i;
        for (size_t j = i + 1; j < arr.size(); ++j)
            if (arr[j] < arr[minIdx]) minIdx = j;
        swap(arr[i], arr[minIdx]);
    }
}

bool isSorted(const vector<int>& arr) { // отсортирован ли массив
    for (size_t i = 1; i < arr.size(); ++i)
        if (arr[i-1] > arr[i]) return false;
    return true;
}

void printArray(const vector<int>& arr) { // вывод массива
    for (int x : arr) cout << x << ' ';
    cout << '\n';
}

enum ReadStatus { READ_OK, READ_EXIT, READ_ERROR };

void clearCin() { // очистка буфера
    if (cin.fail()) {
        cin.clear();
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
    }
}

bool parseToken(const string& token, int& value) { // защита от букв 
    try {
        size_t pos = 0;
        value = stoi(token, &pos);
        while (pos < token.size() && isspace(token[pos])) ++pos;
        return pos == token.size(); 
    } catch (...) { 
        return false; 
    }
}
ReadStatus readFromConsole(vector<int>& arr) { // чтение из консоли 
    arr.clear();
    cout << "Введите элементы массива через пробел (exit - выход):\n";

    string line;
    clearCin();
    if (cin.peek() == '\n') cin.get(); 
    if (!getline(cin, line)) return READ_EXIT;

    istringstream iss(line);
    string token;
    while (iss >> token) {
        if (token == "exit") return READ_EXIT;
        int val;
        if (!parseToken(token, val)) {
            cout << "Ошибка: '" << token
                 << "' - не целое число. Массив сброшен, попробуйте снова.\n";
            arr.clear();
            return READ_ERROR;
        }
        arr.push_back(val);
    }
    if (arr.empty()) {
        cout << "Ошибка: массив пуст.\n";
        return READ_ERROR;
    }
    return READ_OK;
}

ReadStatus readFromFile(const string& filename, vector<int>& arr) { // чтение из файла
    arr.clear();
    ifstream fin(filename);
    if (!fin.is_open()) {
        cout << "Ошибка: не удалось открыть файл '" << filename << "'.\n";
        return READ_ERROR;
    }
    string line;
    int lineNum = 0;
    while (getline(fin, line)) {
        ++lineNum;
        istringstream iss(line);
        string token;
        while (iss >> token) {
            int val;
            if (!parseToken(token, val)) {
                cout << "Ошибка: строка " << lineNum << ": '" << token
                     << "' — не целое число. Файл отклонён.\n";
                return READ_ERROR;
            }
            arr.push_back(val);
        }
    }
    if (fin.bad()) {
        cout << "Ошибка чтения файла.\n";
        return READ_ERROR;
    }
    if (arr.empty()) {
        cout << "Ошибка: файл пуст или не содержит чисел.\n";
        return READ_ERROR;
    }
    return READ_OK;
}

ReadStatus readKey(int& key) { // проверка корректности ключа
    while (true) {
        cout << "Введите искомый элемент (exit - выход): ";
        string s;
        if (!getline(cin, s)) return READ_EXIT;
        if (s == "exit") return READ_EXIT;
        if (parseToken(s, key)) return READ_OK;
        cout << "Ошибка: '" << s << "' - не целое число. Попробуйте снова.\n";
    }
}

ReadStatus readFilename(string& filename) { // проверка корректности имени
    cout << "Введите имя файла (exit - выход): ";
    if (!getline(cin, filename)) return READ_EXIT;
    if (filename == "exit") return READ_EXIT;
    return READ_OK;
}

const int INPUT_FILE = 1, INPUT_CONSOLE = 2; // тип константы чтобы не путаться
const int SEARCH_LINEAR = 1, SEARCH_BINARY = 2;
const int SORT_INSERT = 1, SORT_SELECT = 2;
const int OUT_CONSOLE = 1, OUT_FILE = 2;

struct Settings { // хранение способа работы программы
    int inputMode;
    string inputFile;
    vector<int> data;

    int searchMode;
    int key;
    int sortMode;

    int outputMode;
    string outputFile;
};

int chooseFromMenu(const string& title, const vector<string>& items) {
    while (true) { // вызов интерфейса выбора и сохрание значения 
        cout << "\n" << title << "\n";
        for (size_t i = 0; i < items.size(); ++i)
            cout << (i+1) << ". " << items[i] << "\n";
        cout << "exit - выход\n> ";

        string s;
        if (!getline(cin, s)) return 0; 
        if (s == "exit") return 0;

        int idx;
        if (parseToken(s, idx) && idx >= 1 && idx <= (int)items.size()) {
            return idx;
        }
        cout << "Введите число от 1 до " << items.size() << " или exit!\n";
    }
}

bool fillSettings(Settings& s) { // настройки поиска 
    clearCin();
    while (true) { // ввод
        s.inputMode = chooseFromMenu("Выберите способ ввода данных:",
            {"Чтение из файла .txt", "Ввод с клавиатуры"});
        if (!s.inputMode) return false;

        ReadStatus st;
        if (s.inputMode == INPUT_FILE) {
            if (readFilename(s.inputFile) != READ_OK) return false;
            st = readFromFile(s.inputFile, s.data);
        } else {
            st = readFromConsole(s.data);
        }
        if (st == READ_EXIT)  return false;
        if (st == READ_OK)    break;
        cout << "Попробуйте снова.\n";
    }
    cout << "\nМассив: "; printArray(s.data);

    s.searchMode = chooseFromMenu("Выберите алгоритм поиска:", // поиск
        {"Линейный поиск", "Бинарный поиск"});
    if (!s.searchMode) return false;

    if (readKey(s.key) != READ_OK) return false;

    if (s.searchMode == SEARCH_BINARY && !isSorted(s.data)) {
        cout << "Массив не отсортирован — бинарный поиск невозможен.\n";
        s.sortMode = chooseFromMenu("Выберите метод сортировки:",
            {"Вставками", "Выбором"});
        if (!s.sortMode) return false;
    } else {
        s.sortMode = SORT_INSERT;
    }

    s.outputMode = chooseFromMenu("Куда сохранить результат?", // вывод
        {"Только в консоль", "В консоль и в файл"});
    if (!s.outputMode) return false;
    if (s.outputMode == OUT_FILE) {
        if (readFilename(s.outputFile) != READ_OK) return false;
    }
    return true;
}

int testsPassed = 0, testsFailed = 0;

void check(const string& name, bool ok) { // подсчет тестов
    cout << "  " << name << " - " << (ok ? "[PASS]" : "[FAIL]") << "\n";
    ok ? ++testsPassed : ++testsFailed;
}

class CinRedirect { // смена cin на заданный поток, восстановление после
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

void makeFile(const string& name, const string& content) { // создает временный файл для тестов
    ofstream(name) << content;
}
void removeFile(const string& name) { // удаляет временный файл для тестов
    std::remove(name.c_str());
}

void runTests() {
    cout << "ТЕСТИРОВАНИЕ ПРОГРАММЫ: \n";

    cout << "\nБлок A. Алгоритмы поиска и сортировки\n";

    { vector<int> a = {1,2,3,4,5};
      check("Линейный поиск: элемент 3 найден на позиции 2",
            linearSearch(a, 3) == 2);
      check("Линейный поиск: элемента 99 нет -> возвращено -1",
            linearSearch(a, 99) == -1);
      check("Бинарный поиск: элемент 3 найден на позиции 2",
            binarySearch(a, 3) == 2);
      check("Бинарный поиск: элемента 99 нет -> возвращено -1",
            binarySearch(a, 99) == -1); }
    { vector<int> a = {5,2,8,1,9,3}; insertionSort(a);
      check("Сортировка вставками: {5,2,8,1,9,3} -> {1,2,3,5,8,9}",
            a == vector<int>({1,2,3,5,8,9})); }
    { vector<int> a = {5,4,3,2,1}; insertionSort(a);
      check("Сортировка вставками: обратный порядок -> возрастающий",
            a == vector<int>({1,2,3,4,5})); }
    { vector<int> a = {5,2,8,1,9,3}; selectionSort(a);
      check("Сортировка выбором: {5,2,8,1,9,3} -> {1,2,3,5,8,9}",
            a == vector<int>({1,2,3,5,8,9})); }
    { vector<int> a = {5,4,3,2,1}; selectionSort(a);
      check("Сортировка выбором: обратный порядок -> возрастающий",
            a == vector<int>({1,2,3,4,5})); }

    check("isSorted: {1,2,3} -> true", isSorted({1,2,3}));
    check("isSorted: {1,3,2} -> false", !isSorted({1,3,2}));
    check("isSorted: пустой массив -> true", isSorted({}));

    cout << "\nБлок B. Валидация ввода\n";

    { int v;
      check("parseToken(\"42\") -> число 42",
            parseToken("42", v) && v == 42);
      check("parseToken(\"abc\") -> отказ: буквы не число",
            !parseToken("abc", v));
      check("parseToken(\"999999999999999999999\") -> отказ: переполнение",
            !parseToken("999999999999999999999", v)); }
    { vector<int> arr;
      makeFile("t1.txt", "1 2 3");
      check("readFromFile: файл \"1 2 3\" -> прочитано 3 числа",
            readFromFile("t1.txt", arr) == READ_OK && arr.size() == 3);
      removeFile("t1.txt"); }
    { vector<int> arr; bool ok;
      makeFile("t2.txt", "1 2 abc");
      { CoutSilencer q; ok = readFromFile("t2.txt", arr) == READ_ERROR; }
      check("readFromFile: файл \"1 2 abc\" -> ошибка (нечисло в файле)",
            ok);
      removeFile("t2.txt"); }

    { vector<int> arr; bool ok;
      { CoutSilencer q; ok = readFromFile("__nope__.txt", arr) == READ_ERROR; }
      check("readFromFile: файл не существует -> ошибка (не открылся)",
            ok); }

    cout << "\nБлок C. Меню и пользовательский ввод\n";

    { istringstream in("2\n"); CinRedirect r(in); bool ok;
      { CoutSilencer q; ok = chooseFromMenu("?", {"A","B","C"}) == 2; }
      check("chooseFromMenu: ввод \"2\" -> выбран пункт 2", ok); }
    { istringstream in("exit\n"); CinRedirect r(in); bool ok;
      { CoutSilencer q; ok = chooseFromMenu("?", {"A","B"}) == 0; }
      check("chooseFromMenu: ввод \"exit\" -> код 0 (выход)", ok); }
    { istringstream in("42\n"); CinRedirect r(in); int k; bool ok;
      { CoutSilencer q; ok = readKey(k) == READ_OK && k == 42; }
      check("readKey: ввод \"42\" -> ключ 42", ok); }
    { istringstream in("exit\n"); CinRedirect r(in); int k; bool ok;
      { CoutSilencer q; ok = readKey(k) == READ_EXIT; }
      check("readKey: ввод \"exit\" -> выход", ok); }
    { istringstream in("1 2 abc\n"); CinRedirect r(in); vector<int> arr; bool ok;
      { CoutSilencer q; ok = readFromConsole(arr) == READ_ERROR; }
      check("readFromConsole: строка \"1 2 abc\" -> ошибка (нечисло)",
            ok); }

    cout << "  Итог: " << testsPassed << " из "
         << (testsPassed + testsFailed) << " тестов пройдено";
    if (testsFailed > 0) cout << " (" << testsFailed << " провалено)";
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "Программа для поиска элемента в массиве.\n"
         << "Реализованы: линейный поиск, бинарный поиск,\n"
         << "сортировка вставками и выбором.\n"
         << "Для выхода введите exit.\n";

    cout << "Запустить тесты? (y/n): \n";
    char c;
    cin >> c;
    cin.ignore((numeric_limits<streamsize>::max)(), '\n');
    if (c == 'y' || c == 'Y') {
        runTests();
        cout << "\nНажмите Enter для перехода к использованию...";
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
        cin.get();
    }

    while (true) {
        Settings s;
        if (!fillSettings(s)) break;

        ostringstream out;
        out << "Массив: "; for (int x : s.data) out << x << ' '; out << '\n';
        out << "Искомый элемент: " << s.key << '\n';

        int idx; // поиск
        if (s.searchMode == SEARCH_LINEAR) {
            out << "Алгоритм: линейный поиск\n";
            idx = linearSearch(s.data, s.key);
        } else {
            out << "Алгоритм: бинарный поиск\n";
            if (!isSorted(s.data)) { // если массив не отсортирован
                if (s.sortMode == SORT_INSERT) {
                    insertionSort(s.data); out << "Сортировка: вставками\n";
                } else {
                    selectionSort(s.data); out << "Сортировка: выбором\n";
                }
                out << "Отсортированный массив: ";
                for (int x : s.data) out << x << ' ';
                out << '\n';
            } else {
                out << "Массив уже отсортирован.\n";
            }
            idx = binarySearch(s.data, s.key);
        }
        if (idx == -1) out << "Элемент не найден.\n";
        else out << "Элемент найден на позиции " << idx << ".\n";

        cout << out.str(); // вывод результата
        if (s.outputMode == OUT_FILE) {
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