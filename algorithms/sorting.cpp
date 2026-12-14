#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <sstream>
#include <windows.h>
#include <limits>
#include <cstdio>

using namespace std;

const int INPUT_FILE = 1, INPUT_CONSOLE = 2; // константы
const int SORT_QUICK = 1, SORT_MERGE = 2;
const int PIVOT_FIRST = 1, PIVOT_LAST = 2, PIVOT_MIDDLE = 3;
const int OUT_CONSOLE = 1, OUT_FILE = 2;

// быстрая сортировка по схеме Ломуто от O(n log n) до O(n^2)

int choosePivotIndex(int left, int right, int pivotMode) { // вернуть индекс опорного элемента
    if (pivotMode == PIVOT_FIRST) return left; // опорный - первый
    if (pivotMode == PIVOT_LAST) return right; // опорный - последний
    return left + (right - left) / 2; // опорный - средний
}

int partitionLomuto(vector<int>& arr, int left, int right, int pivotMode) { // разбиение отрезка относ опорного
    int pivotIdx = choosePivotIndex(left, right, pivotMode); // где опорный
    swap(arr[pivotIdx], arr[right]); // выбранный опорный идет в конец отрезка и там стоит на месте
    int pivot = arr[right];
    int i = left - 1; // граница элементов слева - меньше равны опорного, справа - больше 
    for (int j = left; j < right; ++j) { // проход счетчиком до границы
        if (arr[j] <= pivot) { // если элемент больше опорного  
            ++i; // счетчик +1
            swap(arr[i], arr[j]);} // переставить этот эл с эл+1
    }
    swap(arr[i + 1], arr[right]); // опорный эл на свое финальное место до него - меньше, после - больше
    return i + 1; // финальная позиция опорного элемента (те закончен один шаг быстрой сортироки)
}

void quickSortRec(vector<int>& arr, int left, int right, int pivotMode) { // рекурсивный шаг быстрой сорировки 
    while (left < right) {
        int p = partitionLomuto(arr, left, right, pivotMode); // доп память O(log n) до O(n)
        quickSortRec(arr, left, p - 1, pivotMode); // рекурсия для левой части
        left = p + 1; // правая - итеративно
    }
} // он по отрезку [left..right]

void quickSort(vector<int>& arr, int pivotMode) { // обертка для вызова из main
    if (arr.size() < 2) return;
    quickSortRec(arr, 0, (int)arr.size() - 1, pivotMode);
}

// сортировка слиянием O(n log n)

void mergeHalves(vector<int>& arr, int left, int mid, int right, vector<int>& buffer) { // слияние меньших половин
    int i = left, j = mid + 1, k = left;
    while (i <= mid && j <= right) { // сравнивает элементы из обеих половин, записывает меньший в доп память 
        if (arr[i] <= arr[j]) buffer[k++] = arr[i++]; // для устйчивости
        else buffer[k++] = arr[j++];
    }
    while (i <= mid) buffer[k++] = arr[i++]; // допись остатков, если одна из половинзакончилась раньше
    while (j <= right) buffer[k++] = arr[j++];
    for (int t = left; t <= right; ++t) arr[t] = buffer[t]; // копи отсорт отрез в основной массив
} // сливается в один отрезок

void mergeSortRec(vector<int>& arr, int left, int right, vector<int>& buffer) { // рекурсивный шаг сортировки слиянием
    if (left >= right) return; // базовый случай
    int mid = left + (right - left) / 2;
    mergeSortRec(arr, left, mid, buffer); // делит данные пополам пока они не останутся по однмоу элементу
    mergeSortRec(arr, mid + 1, right, buffer);
    mergeHalves(arr, left, mid, right, buffer);
} // он по отрезку [left..right] 

void mergeSort(vector<int>& arr) { // обертка для вызова 
    if (arr.size() < 2) return;
    vector<int> buffer(arr.size()); // доп пямять O(n)
    mergeSortRec(arr, 0, (int)arr.size() - 1, buffer);
} 

// вспомогательные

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
            cout << "Ошибка: '" << token << "' - не целое число. Массив сброшен, попробуйте снова.\n";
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

ReadStatus readFilename(string& filename) { // проверка корректности имени
    cout << "Введите имя файла (exit - выход): ";
    if (!getline(cin, filename)) return READ_EXIT;
    if (filename == "exit") return READ_EXIT;
    return READ_OK;
}

struct Settings { // хранение способа работы программы
    int inputMode;  
    string inputFile;
    vector<int> data;

    int algorithm; 
    int pivotMode;  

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

bool fillSettings(Settings& s) { // настройки сортировки
    clearCin();
    while (true) { // ввод данных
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
        if (st == READ_EXIT) return false;
        if (st == READ_OK) break;
        cout << "Попробуйте снова.\n";
    }
    cout << "\nМассив: "; printArray(s.data);

    s.algorithm = chooseFromMenu("Выберите алгоритм сортировки:", // выбор алгоритма
        {"Быстрая сортировка", "Сортировка слиянием"});
    if (!s.algorithm) return false;

    if (s.algorithm == SORT_QUICK) { // выбор опорного элемента только для быстрой сортировки
        s.pivotMode = chooseFromMenu("Выберите способ выбора опорного элемента:",
            {"Первый элемент", "Последний элемент", "Средний элемент"});
        if (!s.pivotMode) return false;
    } else {
        s.pivotMode = 0; 
    }

    s.outputMode = chooseFromMenu("Куда сохранить результат?", // вывод результаты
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

// тесты

void runTests() {
    cout << "ТЕСТИРОВАНИЕ ПРОГРАММЫ:\n\nБлок A. Алгоритмы сортировки\n";

    {vector<int> base = {5, 2, 8, 1, 9, 3};
    for (int pm : {PIVOT_FIRST, PIVOT_LAST, PIVOT_MIDDLE}) {
        vector<int> a = base;
        quickSort(a, pm);
        string name = "Быстрая сортировка (опорный "
            + string(pm == PIVOT_FIRST ? "первый" : pm == PIVOT_LAST ? "последний" : "средний")
            + "): {5,2,8,1,9,3} -> {1,2,3,5,8,9}";
        check(name, a == vector<int>({1, 2, 3, 5, 8, 9}));}}
    {for (int pm : {PIVOT_FIRST, PIVOT_LAST, PIVOT_MIDDLE}) {
            vector<int> a = {5, 4, 3, 2, 1};
            quickSort(a, pm);
            string name = "Быстрая сортировка (опорный "
                + string(pm == PIVOT_FIRST ? "первый" : pm == PIVOT_LAST ? "последний" : "средний")
                + "): обратный порядок -> возрастающий";
            check(name, a == vector<int>({1, 2, 3, 4, 5}));}}
    {vector<int> a = {3, 1, 3, 2, 3, 1, 2, 3};
    quickSort(a, PIVOT_MIDDLE);
    check("Быстрая сортировка: дубликаты {3,1,3,2,3,1,2,3} -> {1,1,2,2,3,3,3,3}",
        a == vector<int>({1, 1, 2, 2, 3, 3, 3, 3})); }
    {vector<int> a;
    quickSort(a, PIVOT_MIDDLE);
    check("Быстрая сортировка: пустой массив не меняется", a.empty()); }

    {vector<int> a = {5, 2, 8, 1, 9, 3}; mergeSort(a);
    check("Сортировка слиянием: {5,2,8,1,9,3} -> {1,2,3,5,8,9}",
        a == vector<int>({1, 2, 3, 5, 8, 9})); }
    {vector<int> a = {5, 4, 3, 2, 1}; mergeSort(a);
    check("Сортировка слиянием: обратный порядок -> возрастающий",
        a == vector<int>({1, 2, 3, 4, 5})); }
    {vector<int> a = {3, 1, 3, 2, 3, 1, 2, 3}; mergeSort(a);
    check("Сортировка слиянием: массив с дубликатами -> отсортирован",
        a == vector<int>({1, 1, 2, 2, 3, 3, 3, 3})); }
    {vector<int> a; mergeSort(a);
    check("Сортировка слиянием: пустой массив не меняется", a.empty()); }

    check("isSorted: {1,2,3} -> true", isSorted({1, 2, 3}));
    check("isSorted: {1,3,2} -> false", !isSorted({1, 3, 2}));
    check("isSorted: пустой массив -> true", isSorted({}));

    cout << "\nБлок B. Валидация ввода\n";

    {int v;
    check("parseToken(\"42\") -> число 42", parseToken("42", v) && v == 42);
    check("parseToken(\"abc\") -> отказ: буквы не число", !parseToken("abc", v));
    check("parseToken(\"999999999999999999999\") -> отказ: переполнение",
        !parseToken("999999999999999999999", v)); }
    {vector<int> arr; makeFile("t1.txt", "1 2 3");
    check("readFromFile: файл \"1 2 3\" -> прочитано 3 числа",
            readFromFile("t1.txt", arr) == READ_OK && arr.size() == 3);
    removeFile("t1.txt"); }
    {vector<int> arr; bool ok; makeFile("t2.txt", "1 2 abc");
        { CoutSilencer q; ok = readFromFile("t2.txt", arr) == READ_ERROR; }
    check("readFromFile: файл \"1 2 abc\" -> ошибка (нечисло в файле)", ok);
    removeFile("t2.txt"); }
    {vector<int> arr; bool ok;
        { CoutSilencer q; ok = readFromFile("__nope__.txt", arr) == READ_ERROR; }
        check("readFromFile: файл не существует -> ошибка (не открылся)", ok); }

    cout << "\nБлок C. Меню и пользовательский ввод\n";

    {istringstream in("2\n"); CinRedirect r(in); bool ok;
        { CoutSilencer q; ok = chooseFromMenu("?", {"A","B","C"}) == 2; }
        check("chooseFromMenu: ввод \"2\" -> выбран пункт 2", ok); }
    {istringstream in("exit\n"); CinRedirect r(in); bool ok;
        { CoutSilencer q; ok = chooseFromMenu("?", {"A","B"}) == 0; }
        check("chooseFromMenu: ввод \"exit\" -> код 0 (выход)", ok); }
    {istringstream in("1 2 abc\n"); CinRedirect r(in); vector<int> arr; bool ok;
        { CoutSilencer q; ok = readFromConsole(arr) == READ_ERROR; }
        check("readFromConsole: строка \"1 2 abc\" -> ошибка (нечисло)", ok); }

    cout << "  Итог: " << testsPassed << " из " << (testsPassed + testsFailed) << " тестов пройдено";
    if (testsFailed > 0) cout << " (" << testsFailed << " провалено)";
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "Программа для сортировки массива.\n"
     << "Реализованы: быстрая сортировка и сортировка слиянием.\n"
     << "Для быстрой сортировки доступен выбор опорного элемента:\n"
     << "первый, последний или средний.\n"
     << "Для выхода введите exit.\n";

    cout << "Запустить тесты? (y/n): \n";
    char c;
    cin >> c;
    cin.ignore((numeric_limits<streamsize>::max)(), '\n');
    if (c == 'y' || c == 'Y') {
        runTests();
        cout << "\nНажмите Enter...";
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
        cin.get();
    }

    while (true) {
        Settings s; // свежие настройки
        if (!fillSettings(s)) break;
        vector<int> original = s.data; // исходный массив для вывода

        if (s.algorithm == SORT_QUICK) quickSort(s.data, s.pivotMode); // сортитровка
        else mergeSort(s.data);

        ostringstream out;
        out << "Исходный массив: ";
        for (int x : original) out << x << ' ';
        out << '\n';
        out << "Алгоритм: " << (s.algorithm == SORT_QUICK ? "быстрая сортировка" : "сортировка слиянием") << '\n';

        if (s.algorithm == SORT_QUICK) {
            out << "Опорный элемент: ";
            if (s.pivotMode == PIVOT_FIRST) out << "первый\n";
            else if (s.pivotMode == PIVOT_LAST) out << "последний\n";
            else out << "средний\n";
        }

        out << "Отсортированный массив: ";
        for (int x : s.data) out << x << ' ';
        out << '\n';

        out << (isSorted(s.data) ? "Проверка: массив отсортирован корректно.\n" : "Ошибка: массив не отсортирован!\n");
        cout << out.str();

        if (s.outputMode == OUT_FILE) { // запись в файл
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