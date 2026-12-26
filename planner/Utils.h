#pragma once
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <limits>
#include <cctype>
#include <ctime>
#include <iomanip> 

using namespace std;

const size_t MAX_TEXT_SIZE = 50ull * 1024 * 1024; 
const size_t MAX_PATTERN_SIZE = 100000;

const int PRIORITY_MIN = 0;
const int PRIORITY_MAX = 10;

enum ReadStatus { READ_OK, READ_EXIT, READ_ERROR }; // статус чтения

// ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ

inline string utf8Preview(const string& s, size_t limit) { // обрезка строк при превышени лимита
    if (s.size() <= limit) return s;
    size_t cut = limit;
    while (cut > 0 && ((unsigned char)s[cut] & 0xC0) == 0x80) --cut;
    return s.substr(0, cut) + "...";
}

inline void toLowerUTF8(string& s) { // приведение к нижнему регистру
    for (size_t i = 0; i < s.size(); ) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x80) {
            if (c >= 'A' && c <= 'Z') s[i] = c + 32;
            ++i;
        } else if (c == 0xD0) {
            unsigned char c2 = (unsigned char)s[i + 1];
            if (c2 >= 0x90 && c2 <= 0x9F) s[i + 1] = c2 + 0x20;
            else if (c2 >= 0xA0 && c2 <= 0xAF) { s[i] = 0xD1; s[i + 1] = c2 - 0x20; }
            else if (c2 == 0x81) { s[i] = 0xD1; s[i + 1] = 0x91; }
            i += 2;
        } else {
            if ((c & 0xE0) == 0xC0) i += 2;
            else if ((c & 0xF0) == 0xE0) i += 3;
            else if ((c & 0xF8) == 0xF0) i += 4;
            else ++i;
        }
    }
}

inline void clearCin() { // очистка буфера
    if (cin.fail()) {
        cin.clear();
        cin.ignore((numeric_limits<streamsize>::max)(), '\n');
    }
}

inline void trimTrailingCR(string& s) { // убрать \r\n в конце
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n'))
        s.pop_back();
}

inline bool parseToken(const string& token, int& value) { // защита от букв
    try {
        size_t pos = 0;
        value = stoi(token, &pos);
        while (pos < token.size() && isspace((unsigned char)token[pos])) ++pos;
        return pos == token.size();
    } catch (...) {
        return false;
    }
}

inline int chooseFromMenu(const string& title, const vector<string>& items) { // меню выбора
    int fails = 0;
    while (true) {
        cout << "\n" << title << "\n";
        for (size_t i = 0; i < items.size(); ++i)
            cout << (i + 1) << ". " << items[i] << "\n";
        cout << "exit - выход\n> ";

        string s;
        if (!getline(cin, s)) return 0;
        if (s == "exit") return 0;

        int idx;
        if (parseToken(s, idx) && idx >= 1 && idx <= (int)items.size())
            return idx;

        ++fails;
        if (fails >= 3)
            cout << "Подсказка: введите число от 1 до " << items.size()
                 << " или 'exit' для выхода.\n";
        else
            cout << "Введите число от 1 до " << items.size() << " или exit!\n";
    }
}

inline ReadStatus readFilename(string& filename) { // чтение имени файла
    while (true) {
        cout << "Введите имя файла (exit - выход): ";
        if (!getline(cin, filename)) return READ_EXIT;
        trimTrailingCR(filename);

        size_t start = filename.find_first_not_of(" \t"); // обрезка внешних пробелов/табов
        size_t end = filename.find_last_not_of(" \t");
        if (start == string::npos) {
            cout << "Ошибка: имя файла не может быть пустым.\n";
            continue;
        }
        filename = filename.substr(start, end - start + 1);

        if (filename == "exit") return READ_EXIT;
        if (filename.find_first_of("<>\"|?*") != string::npos) {
            cout << "Ошибка: имя содержит недопустимые символы (< > \" | ? *).\n";
            continue;
        }
        return READ_OK;
    }
}

inline ReadStatus readTextFromFile(const string& filename, string& text) { // чтение текста из файла
    text.clear();
    ifstream fin(filename, ios::binary);
    if (!fin.is_open()) {
        cout << "Ошибка: не удалось открыть файл '" << filename << "'.\n";
        return READ_ERROR;
    }

    fin.seekg(0, ios::end);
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
    return READ_OK;
}

inline string trim(const string& s) { // обрезка пробелов с обеих крайних сторон 
    size_t a = 0, b = s.size();
    while (a < b && (s[a]==' ' || s[a]=='\t' || s[a]=='\r' || s[a]=='\n')) ++a;
    while (b > a && (s[b-1]==' ' || s[b-1]=='\t' || s[b-1]=='\r' || s[b-1]=='\n')) --b;
    return s.substr(a, b - a);
}

inline vector<string> splitBy(const string& s, char sep) { // разбиение строки на вектор по разделителю
    vector<string> res;
    string cur;
    for (char c : s) {
        if (c == sep) { res.push_back(cur); cur.clear(); }
        else cur += c;
    }
    res.push_back(cur);
    return res;
}

inline string joinBy(const vector<string>& v, const string& sep) { // склеивание вектора в строку через разделитель
    string r;
    for (size_t i = 0; i < v.size(); ++i) {
        if (i) r += sep;
        r += v[i];
    }
    return r;
}

inline long long daysFromCivil(int y, int m, int d) { // день с 1970-01-01 от даты
    y -= (m <= 2) ? 1 : 0; // алгоритм Говарда Хиннанта
    int era = (y >= 0 ? y : y - 399) / 400;
    int yoe = y - era * 400;
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; 
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; 
    return era * 146097LL + doe - 719468LL;
}

inline bool parseDeadlineParts(const string& s, int& y, int& mo, int& d, int& hh, int& mm) {
    if (s.size() != 16) return false; // проверка формата времени
    auto isDig = [](char c){ return isdigit((unsigned char)c) != 0; };
    if (!isDig(s[0])||!isDig(s[1])||!isDig(s[2])||!isDig(s[3])) return false;
    if (s[4] != '-') return false;
    if (!isDig(s[5])||!isDig(s[6])) return false;
    if (s[7] != '-') return false;
    if (!isDig(s[8])||!isDig(s[9])) return false;
    if (s[10] != ' ') return false;
    if (!isDig(s[11])||!isDig(s[12])) return false;
    if (s[13] != ':') return false;
    if (!isDig(s[14])||!isDig(s[15])) return false;

    y = stoi(s.substr(0, 4)); // вытаскивание частей
    mo = stoi(s.substr(5, 2));
    d = stoi(s.substr(8, 2));
    hh = stoi(s.substr(11, 2));
    mm = stoi(s.substr(14, 2));

    if (mo < 1 || mo > 12) return false; 
    if (d < 1 || d > 31) return false;
    if (hh < 0 || hh > 23) return false;
    if (mm < 0 || mm > 59) return false;
    return true;
}

inline bool isLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

inline int daysInMonth(int y, int mo) {
    static const int dm[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    if (mo < 1 || mo > 12) return 0;
    if (mo == 2 && isLeapYear(y)) return 29;
    return dm[mo - 1];
}

inline bool validateDeadline(const string& s, string& error) {
    if (s.size() != 16) {
        error = "длина должна быть 16 символов, ожидается YYYY-MM-DD HH:MM "
                "(например: 2026-12-31 18:30)";
        return false;
    }
    auto isDig = [](char c){ return isdigit((unsigned char)c) != 0; };
    if (!isDig(s[0])||!isDig(s[1])||!isDig(s[2])||!isDig(s[3]) ||
        s[4] != '-' ||
        !isDig(s[5])||!isDig(s[6]) ||
        s[7] != '-' ||
        !isDig(s[8])||!isDig(s[9]) ||
        s[10] != ' ' ||
        !isDig(s[11])||!isDig(s[12]) ||
        s[13] != ':' ||
        !isDig(s[14])||!isDig(s[15])) {
        error = "неверный формат, ожидается YYYY-MM-DD HH:MM "
                "(разделители '-' '-' ' ' ':', на своих местах — цифры)";
        return false;
    }

    int y  = stoi(s.substr(0, 4));
    int mo = stoi(s.substr(5, 2));
    int d  = stoi(s.substr(8, 2));
    int hh = stoi(s.substr(11, 2));
    int mm = stoi(s.substr(14, 2));

    if (mo < 1 || mo > 12) {
        error = "месяц " + to_string(mo) + " вне диапазона 1..12";
        return false;
    }
    int maxD = daysInMonth(y, mo);
    if (d < 1 || d > maxD) {
        error = "день " + to_string(d) + " вне диапазона 1.." + to_string(maxD) +
                " для " + to_string(y) + "-" + (mo < 10 ? "0" : "") + to_string(mo);
        return false;
    }
    if (hh < 0 || hh > 23) {
        error = "часы " + to_string(hh) + " вне диапазона 0..23";
        return false;
    }
    if (mm < 0 || mm > 59) {
        error = "минуты " + to_string(mm) + " вне диапазона 0..59";
        return false;
    }

    error.clear();
    return true;
}

inline bool isValidDeadline(const string& s) {
    string dummy;
    return validateDeadline(s, dummy);
}

inline string nowTime() { // текущее время в нужном формате
    time_t t = time(nullptr);
    tm* lt = localtime(&t);
    char buf[20];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", lt);
    return string(buf);
}

inline double daysUntil(const string& nowStr, const string& deadlineStr) { // сколько дробных дней между датами
    int ny, nm, nd, nh, nmin;
    int dy, dm, dd, dh, dmin;
    if (!parseDeadlineParts(nowStr, ny, nm, nd, nh, nmin)) return  1e9;
    if (!parseDeadlineParts(deadlineStr, dy, dm, dd, dh, dmin)) return -1e9;

    long long nowDays = daysFromCivil(ny, nm, nd);
    long long dDays = daysFromCivil(dy, dm, dd);
    double nowMins = nh * 60 + nmin;
    double dMins = dh * 60 + dmin;
    return (double)(dDays - nowDays) + (dMins - nowMins) / 1440.0; // учитывание дни и часы через минуты
}