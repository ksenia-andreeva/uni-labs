#include <iostream>
#include <functional>
#include <stdexcept>
#include <string>
#include <vector>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <fstream>
#include <utility>
#include <windows.h>
#include <chrono>
#include <iomanip>
#include <random>
#include <cctype>
#include <initializer_list> 

using namespace std;

// ОБЕРТКА НАД INT[]

class IntArray { // для int[] обертка над ним
    std::unique_ptr<int[]> data_;
    size_t size_ = 0;

public:
    IntArray() = default;

    IntArray(std::initializer_list<int> il) // создание через фигурные скобки
        : data_(il.size() ? std::make_unique<int[]>(il.size()) : nullptr),
          size_(il.size()) {
        size_t i = 0;
        for (int x : il) data_[i++] = x;
    }

    IntArray(const IntArray& o) // конструктор копироваия
        : data_(o.size_ ? std::make_unique<int[]>(o.size_) : nullptr),
          size_(o.size_) {
        for (size_t i = 0; i < size_; ++i) data_[i] = o.data_[i];
    }

    IntArray(IntArray&&) noexcept = default; // конструктор перемещения
    IntArray& operator=(IntArray&&) noexcept = default; // оператор перемещения

    IntArray& operator=(const IntArray& o) { // оператор присваивания копированием
        if (this != &o) {
            IntArray tmp(o);
            data_ = std::move(tmp.data_);
            size_ = tmp.size_;
        }
        return *this;
    }

    ~IntArray() = default;

    int& operator[](size_t i) { return data_[i]; } // «массивный» интерфейс - обращ к элементам как к int[]
    const int& operator[](size_t i) const { return data_[i]; }
    size_t size() const  { return size_; }
    bool empty() const { return size_ == 0; }
    
    void push_back(int x) { // для safeRead / handleLoad - добавление элемента в массив
        auto nd = std::make_unique<int[]>(size_ + 1);
        for (size_t i = 0; i < size_; ++i) nd[i] = data_[i]; // очень медленно
        nd[size_] = x;
        data_ = std::move(nd);
        ++size_;
    }

    const int* begin() const { return data_.get(); } // для range-for в хэш-функциях поддержка циклов
    const int* end() const { return data_.get() ? data_.get() + size_ : data_.get(); }

    bool operator==(const IntArray& o) const { // операторы сравнения
        if (size_ != o.size_) return false;
        for (size_t i = 0; i < size_; ++i)
            if (data_[i] != o.data_[i]) return false;
        return true;
    }
    bool operator!=(const IntArray& o) const { return !(*this == o); }
};

// ИНТЕРФЕЙС ХЭШ-ТАБЛИЦЫ

template<typename T> // обертка разных хэш-функций в один контейнер
using HashFunction = function<size_t(const T&)>; // прием ключа возврат числа (не индекса)

template<typename T>
class IHashTable { // контракт и абстрактный базовый класс для полиморфизма классов и наследования
public:
    virtual ~IHashTable() = default; 

    virtual void add(const T& data) = 0;
    virtual bool isContains(const T& data) const = 0;
    virtual size_t getHashId(const T& data) const = 0; // индекс в [0, capacity)
    virtual const T& getDataId(size_t hash) const = 0; // данные по индексу
    virtual size_t getRawHash(const T& data) const = 0;  // новое: hashFn(data)
    virtual const T& getData(size_t rawHash) const = 0;  // новое: по сырому хэшу
    virtual bool deleteData(const T& data) = 0;
    virtual size_t size() const = 0;
    virtual bool isEmpty() const = 0;
    virtual void clear() = 0;
    virtual void print(ostream& os = cout) const = 0;

    virtual size_t collisionCount() const = 0; // для анализа частоты коллизий и скорости
    virtual double loadFactor() const = 0;
};

// ХЭШ-ФУНКЦИИ 

namespace detail {

    // для int 

    inline size_t hashIntMod(int x) { // метод деления: сырое значение = ключ, ид - h % table_size
        return static_cast<size_t>(x);}
    inline size_t hashIntMul(int x) { // метод умножения Кнута: умножение на 2^32/φ золотое сечение 1.618
        return static_cast<size_t>(x) * 2654435761ULL;}
    inline size_t hashIntMix(int x) { // финализатор MurmurHash3 с лавинным эффектом
        size_t h = static_cast<size_t>(x);
        h ^= h >> 16; // побитовый сдвиг
        h *= 0x85ebca6bULL; // простое число
        h ^= h >> 13;
        h *= 0xc2b2ae35ULL; 
        h ^= h >> 16;
        return h;}

    // для string 

    inline size_t hashStringPoly(const string& s, size_t base) { // полиномиальный хэш: h = c0*base^(n-1) + c1*base^(n-2) + ... + cn
        size_t h = 0;
        for (unsigned char c : s) h = h * base + c;
        return h;}
    inline size_t hashStringFNV(const string& s) { // стандартный FNV-1a (32 бита) 
        size_t h = 2166136261ULL; // начальное число
        for (unsigned char c : s) {
            h ^= static_cast<size_t>(c); // XOR побайтово
            h *= 16777619ULL;  } // умнож на простое число
        return h;}

    // для int[]

    inline size_t hashVecPoly(const IntArray& v) { // полиномиальная свёртка, начало с size(), чтобы {1,2} и {1,2,0} не совпали
        size_t h = v.size();
        for (int x : v) h = h * 31 + static_cast<size_t>(x);
        return h;}
    inline size_t hashVecXor(const IntArray& v) { // XOR-свёртка с золотой константой 
        size_t h = v.size();
        for (int x : v) {
            h ^= static_cast<size_t>(x) + 0x9e3779b9ULL + (h << 6) + (h >> 2);}
        return h;}
} 

// РЕЕСТР ХЭШ-ФУНКЦИЙ

template<typename T>
struct HashRegistry; // основной шаблон

template<>
struct HashRegistry<int> { // специализация для int
    static const vector<pair<string, HashFunction<int>>>& getAll() {
        static const vector<pair<string, HashFunction<int>>> v = {
            {"int_mod", detail::hashIntMod},
            {"int_mul", detail::hashIntMul},
            {"int_mix", detail::hashIntMix},};
        return v;}
};
template<>
struct HashRegistry<string> { // специализация для string
    static const vector<pair<string, HashFunction<string>>>& getAll() {
        static const vector<pair<string, HashFunction<string>>> v = {
            {"str_poly31",  [](const string& s) { return detail::hashStringPoly(s, 31); }},
            {"str_poly131", [](const string& s) { return detail::hashStringPoly(s, 131); }},
            {"str_fnv1a",   detail::hashStringFNV},};
        return v;}
};
template<>
struct HashRegistry<IntArray> { // специализация для int[]
    static const vector<pair<string, HashFunction<IntArray>>>& getAll() {
        static const vector<pair<string, HashFunction<IntArray>>> v = {
            {"arr_poly", detail::hashVecPoly},
            {"arr_xor",  detail::hashVecXor},
        };
        return v;
    }
};

template<typename T>
const vector<pair<string, HashFunction<T>>>& getAllHashFunctions() { // обертка для удобного вызова
    return HashRegistry<T>::getAll();
}

template<typename T>
HashFunction<T> getHashFunctionByNumber(size_t number) { // функция по её номеру 
    const auto& all = getAllHashFunctions<T>();
    if (number < 1 || number > all.size())
        throw out_of_range("Номер хэш-функции вне диапазона 1.." +
                           to_string(all.size()) + ": " + to_string(number));
    return all[number - 1].second;
}
template<typename T>
const string& getHashFunctionNameByNumber(size_t number) { // имя функции по номеру
    const auto& all = getAllHashFunctions<T>();
    if (number < 1 || number > all.size())
        throw out_of_range("Номер хэш-функции вне диапазона 1.." +
                           to_string(all.size()) + ": " + to_string(number));
    return all[number - 1].first;
}

// РЕАЛИЗАЦИЯ МЕТОДА ЦЕПОЧЕК

template<typename T>
void printElement(ostream& os, const T& data) { // вспомогательное для вывода элементов
    os << data;
}
inline void printElement(ostream& os, const IntArray& v) { // перегрузка int[] для печати
    os << "{";
    for (size_t i = 0; i < v.size(); ++i) {
        os << v[i];
        if (i + 1 < v.size()) os << ",";
    }
    os << "}";
}

template<typename T>
class ChainedHashTable : public IHashTable<T> { // класс хэш-таблиц по методу цепочек
private:
    vector<list<T>> table; // массив списков это корзины (для коллизий)
    size_t capacity; // размер таблицы
    size_t count; // количество добавленных элементов
    size_t collisions; // счетчик коллизий
    HashFunction<T> hashFn; // выбранная хэш-функция

    size_t getIndex(const T& data) const { // получение индекса массива списков
        return hashFn(data) % capacity;
    }

public:
    ChainedHashTable(size_t cap = 100, HashFunction<T> fn = nullptr) 
        : capacity(cap), count(0), collisions(0), hashFn(fn) { 

        if (!hashFn) {
            hashFn = getAllHashFunctions<T>()[0].second; // по умолч берет первую хэш-функцию из реестра
        }
        table.resize(capacity);
    }

    void add(const T& data) override { // добавление элемента в таблицу
        size_t idx = getIndex(data);
        if (!table[idx].empty()) { // если список не пуст - коллизия
            collisions++;
        }
        table[idx].push_back(data);
        count++;
    }

    bool isContains(const T& data) const override { // проверка наличия data в таблице
        size_t idx = getIndex(data);
        for (const auto& item : table[idx]) {
            if (item == data) return true;
        }
        return false;
    }

    size_t getHashId(const T& data) const override { // получение hash для data
        return getIndex(data); // возврат индекса списка = хэш
    }

    size_t getRawHash(const T& data) const override { return hashFn(data); } // возврат сырого хэша

    const T& getDataId(size_t id) const override { // получение данных по хэшу
        if (id >= capacity || table[id].empty()) {
            throw out_of_range("Ячейка пуста или индекс вне диапазона");
        }
        return table[id].front(); // возврат первого элемента из корзины из ячейки
    } 

    const T& getData(size_t rawHash) const override { 
        size_t idx = rawHash % capacity; // корзина по сырому хэшу
        for (const auto& item : table[idx])
            if (hashFn(item) == rawHash) return item; // поиск с сырым хэшем
        throw out_of_range("Нет элемента с таким хэшем");
    }

    bool deleteData(const T& data) override { // удаление данных из таблицы
        size_t idx = getIndex(data);
        for (auto it = table[idx].begin(); it != table[idx].end(); ++it) {
            if (*it == data) {
                table[idx].erase(it);
                count--;
                return true;
            }
        }
        return false;
    }

    size_t size() const override { return count; } // размер таблицы
    bool isEmpty() const override { return count == 0; } // пуста ли таблица

    void clear() override { // очистка данных из таблицы
        for (auto& bucket : table) bucket.clear();
        count = 0;
        collisions = 0;
    }

    void print(ostream& os = cout) const override { // вывод содержимого таблицы hash-data
        for (size_t i = 0; i < capacity; ++i) {
            if (!table[i].empty()) {
                os << "[" << i << "]";
                for (const auto& item : table[i]) {
                    os << " -> ";
                    printElement(os, item);
                }
                os << "\n";
            }
        }
    }

    size_t collisionCount() const override { return collisions; } // сколько коллизий
    
    double loadFactor() const override { // колво элементов к размеру таблицы
        return static_cast<double>(count) / capacity; 
    }
};

// РЕАЛИЗАЦИЯ ОТКРЫТОЙ АДРЕСАЦИИ

template<typename T>
class OpenAddressingHashTable : public IHashTable<T> { // класс хэш-таблица открытой адресации
private:
    enum class State { EMPTY, OCCUPIED, DELETED }; // состояние ячейки памяти 

    struct Slot { // вспомогательная структура
        T data;
        State state = State::EMPTY;
    };

    vector<Slot> table; // массив ячеек таблицы 
    size_t capacity; // размер таблицы
    size_t count; // колво элементов
    size_t collisions; // колво коллизий     
    HashFunction<T> hashFn; // выбранная хэш-функция

    size_t getIndex(const T& data) const { // получение индекса ячейки
        return hashFn(data) % capacity;
    }

public:
    OpenAddressingHashTable(size_t cap = 100, HashFunction<T> fn = nullptr)
        : capacity(cap), count(0), collisions(0), hashFn(fn) { // конструктор
        if (!hashFn) {
            hashFn = getAllHashFunctions<T>()[0].second;
        }
        table.resize(capacity);
    }

    void add(const T& data) override {
        size_t idx = getIndex(data);
        size_t firstTomb = capacity; // запомнить первое надгробие
        bool collided = false;

        for (size_t step = 0; step < capacity; ++step) {
            if (table[idx].state == State::OCCUPIED) {
                collided = true; // слот занят - коллизия
            } else if (table[idx].state == State::DELETED) {
                if (firstTomb == capacity) firstTomb = idx;
            } else { // EMPTY
                break;
            }
            idx = (idx + 1) % capacity;
        }

        if (collided) collisions++;

        size_t insertIdx = (firstTomb != capacity) ? firstTomb : idx;
        if (table[insertIdx].state == State::OCCUPIED)
            throw runtime_error("Таблица переполнена!");

        table[insertIdx].data = data;
        table[insertIdx].state = State::OCCUPIED;
        count++;
    }

    bool isContains(const T& data) const override { // проверка наличия data в таблице
        size_t idx = getIndex(data);
        size_t startIdx = idx;

        while (table[idx].state != State::EMPTY) {
            if (table[idx].state == State::OCCUPIED && table[idx].data == data) {
                return true;
            }
            idx = (idx + 1) % capacity;
            if (idx == startIdx) break; // если прошли круг
        }
        return false;
    }

    size_t getHashId(const T& data) const override { // фактический индекс после пробирования
        size_t idx = getIndex(data);
        size_t startIdx = idx;

        while (true) {
            if (table[idx].state == State::OCCUPIED && table[idx].data == data)
                return idx;
            if (table[idx].state == State::EMPTY) break;
            idx = (idx + 1) % capacity;
            if (idx == startIdx) break;
        }
        return getIndex(data); // элемент не найден - возврат исходного индекса
    }

    size_t getRawHash(const T& data) const override { return hashFn(data); } // возврат сырого хэша

    const T& getDataId(size_t hash) const override { // получение data по ид
        if (hash >= capacity || table[hash].state != State::OCCUPIED) {
            throw out_of_range("Ячейка пуста или удалена");
        }
        return table[hash].data;
    }

    const T& getData(size_t rawHash) const override { // получение дата по сырому хэшу
        for (size_t i = 0; i < capacity; ++i)
            if (table[i].state == State::OCCUPIED && hashFn(table[i].data) == rawHash)
                return table[i].data;
        throw out_of_range("Нет элемента с таким хэшем");
    }

    bool deleteData(const T& data) override { // удаление элемента
        size_t idx = getIndex(data);
        size_t startIdx = idx;

        while (table[idx].state != State::EMPTY) {
            if (table[idx].state == State::OCCUPIED && table[idx].data == data) {
                table[idx].state = State::DELETED; // возведение надгробия
                count--;
                return true;
            }
            idx = (idx + 1) % capacity;
            if (idx == startIdx) break;
        }
        return false;
    }

    size_t size() const override { return count; } // размер таблицы
    bool isEmpty() const override { return count == 0; } // пуста ли таблица

    void clear() override { // очистка данных таблицы
        for (auto& slot : table) {
            slot.state = State::EMPTY;
        }
        count = 0;
        collisions = 0;
    }

    void print(ostream& os = cout) const override { // вывод данных таблицы
        for (size_t i = 0; i < capacity; ++i) {
            if (table[i].state == State::OCCUPIED) {
                os << "[" << i << "] - ";
                printElement(os, table[i].data);
                os << "\n";
            }
        }
    }

    size_t collisionCount() const override { return collisions; } // колво коллизий
    
    double loadFactor() const override { // колво элементов к размеру таблицы 
        return static_cast<double>(count) / capacity; 
    }
};

// ТЕСТИРОВАНИЕ

int testsPassed = 0, testsFailed = 0;

void check(const string& name, bool ok) {
    cout << "  " << name << " - " << (ok ? "[PASS]" : "[FAIL]") << "\n";
    ok ? ++testsPassed : ++testsFailed;
}

template<typename T>
bool safeRead(stringstream& ss, T& data);

template<>
bool safeRead<IntArray>(stringstream& ss, IntArray& data);

void runTests() {
    cout << "\nАвтоматические тесты\n";
    testsPassed = testsFailed = 0;

    HashFunction<int> mod10 = [](const int& x) { return static_cast<size_t>(x); };
    auto throws = [](auto fn) {
        try { fn(); return false; } catch (...) { return true; }
    };

    cout << "\nБлок A. Реестр хэш-функций\n";
    check("int: 3 функции в реестре", getAllHashFunctions<int>().size() == 3);
    check("getHashFunctionByNumber<int>(0) -> исключение",
          throws([] { getHashFunctionByNumber<int>(0); }));

    cout << "\nБлок B. safeRead\n";
    {int x = 0; stringstream ss("123");
    check("safeRead<int>: \"123\" -> ok, x==123", safeRead(ss, x) && x == 123);}
    {int x = 0; stringstream ss("abc");
    check("safeRead<int>: \"abc\" -> отказ", !safeRead(ss, x));}
    {int x = 0; stringstream ss("12.5");
    check("safeRead<int>: \"12.5\" -> отказ (не целое)", !safeRead(ss, x));}
    {int x = 0; stringstream ss("");
    check("safeRead<int>: пустая строка -> отказ", !safeRead(ss, x));}
    {IntArray v; stringstream ss("1 2 3");
    check("safeRead<int[]>: \"1 2 3\" -> 3 элемента",
        safeRead(ss, v) && v.size() == 3);}
    {IntArray v; stringstream ss("1 2 x");
    check("safeRead<int[]>: \"1 2 x\" -> отказ", !safeRead(ss, v));}

        cout << "\nБлок C. Chained\n";
    {   ChainedHashTable<int> t(10, mod10);
        check("chained: пустая -> isEmpty, size==0", t.isEmpty() && t.size() == 0);
        t.add(5); t.add(5);
        check("chained: add(5) дважды -> size==2, isContains(5)",
              t.size() == 2 && t.isContains(5));
        check("chained: getHashId(5)==5 и getDataId(getHashId(5))==5",
              t.getHashId(5) == 5 && t.getDataId(t.getHashId(5)) == 5);
        check("chained: deleteData(5) удаляет одну копию -> size==1",
              t.deleteData(5) && t.size() == 1 && t.isContains(5));
        check("chained: deleteData(5) удаляет вторую -> size==0",
              t.deleteData(5) && t.size() == 0 && !t.isContains(5));
        check("chained: deleteData(999) отсутствующего -> false", !t.deleteData(999));
        t.clear();
        t.add(1); t.add(11); t.add(21);
        check("chained: 3 элемента в корзине -> collisions==2, size==3",
              t.collisionCount() == 2 && t.size() == 3);
        check("chained: getDataId(getHashId(11)) возвращает front корзины (==1)",
              t.getDataId(t.getHashId(11)) == 1);
        t.clear();
        check("chained: clear -> size==0, isEmpty, collisions==0",
              t.size() == 0 && t.isEmpty() && t.collisionCount() == 0);
        check("chained: getDataId из пустой ячейки -> исключение",
              throws([&] { t.getDataId(0); }));}

    cout << "\nБлок D. Open\n";
    {   OpenAddressingHashTable<int> t(10, mod10);
        check("open: пустая -> isEmpty, size==0", t.isEmpty() && t.size() == 0);
        
        t.add(5); t.add(5);
        check("open: add(5) дважды -> size==2, isContains(5)",
              t.size() == 2 && t.isContains(5));
        check("open: getHashId(5)==5 и getDataId(getHashId(5))==5",
              t.getHashId(5) == 5 && t.getDataId(t.getHashId(5)) == 5);
              
        check("open: deleteData(5) удаляет одну копию -> size==1",
              t.deleteData(5) && t.size() == 1 && t.isContains(5));
        check("open: deleteData(5) удаляет вторую -> size==0",
              t.deleteData(5) && t.size() == 0 && !t.isContains(5));
        check("open: deleteData(999) отсутствующего -> false", !t.deleteData(999));
        
        check("open: getDataId из пустой ячейки -> исключение",
              throws([&] { t.getDataId(0); }));
        check("open: getDataId по индексу вне диапазона -> исключение",
              throws([&] { t.getDataId(999); }));
              
        t.clear();
        check("open: clear -> size==0, isEmpty, collisions==0",
              t.size() == 0 && t.isEmpty() && t.collisionCount() == 0);
    }

    cout << "\nБлок E. Open: пробирование и надгробия\n";
    {   OpenAddressingHashTable<int> t(10, mod10);
        t.add(5); t.add(15);
        check("open: add(15) при занятом 5 -> 15 в слоте 6",
              t.getHashId(15) == 6);
        check("open: getDataId(getHashId(15)) == 15", t.getDataId(t.getHashId(15)) == 15);}
    {   OpenAddressingHashTable<int> t(10, mod10);
        t.add(1); t.add(11); t.add(21); t.add(31);
        check("open: цепочка пробирования -> слоты 1,2,3,4",
              t.getHashId(1) == 1 && t.getHashId(11) == 2 &&
              t.getHashId(21) == 3 && t.getHashId(31) == 4);}
    {   OpenAddressingHashTable<int> t(10, mod10);
        t.add(1); t.add(11); t.deleteData(1);
        check("open: поиск идёт через надгробие (isContains(11))", t.isContains(11));
        t.add(21);
        check("open: add(21) занимает надгробие в слоте 1", t.getHashId(21) == 1);
        t.add(11);
        check("open: дубликат 11 за надгробием ДОБАВЛЯЕТСЯ (size==3)",
              t.size() == 3);}
    {   OpenAddressingHashTable<int> t(3, mod10);
        t.add(1); t.add(2); t.add(3);
        check("open: переполнение -> исключение, size==3",
              throws([&] { t.add(4); }) && t.size() == 3);}

    cout << "\nБлок F. Хэш-функции string / int[]\n";
    {auto h = getHashFunctionByNumber<string>(1);
        check("string poly31: детерминирован и различает abc/abd",
              h("abc") == h("abc") && h("abc") != h("abd"));}
    {auto h = getHashFunctionByNumber<string>(3);
        check("string fnv1a: детерминирован, на пустой строке не 0",
              h("hello") == h("hello") && h("") != 0);}
    {auto h = getHashFunctionByNumber<IntArray>(1);
        check("int[] poly: различает {1,2} и {1,2,0}",
              h({1, 2}) != h({1, 2, 0}));}

    cout << "\n  Итог: " << testsPassed << " из " << (testsPassed + testsFailed) << " тестов пройдено";
    if (testsFailed) cout << " (" << testsFailed << " провалено)";
    cout << "\n";
}

// АНАЛИЗ ЗАВИСИМОСТИ ЧАСТОТЫ КОЛЛИЗИЙ ОТ ИСПОЛЬЗОВАНОЙ HASH-ФУНКЦИЙ 
// АНАЛИЗ ЗАВИСИМОСТИ СКОРОСТИ ПОИСКА ОТ МЕХАНИЗМА РЕШЕНИЯ КОЛЛИЗИЙ

template<typename T> // строит таблицы
pair<unique_ptr<IHashTable<T>>, unique_ptr<IHashTable<T>>> buildTables(const vector<T>& data, HashFunction<T> fn) {
    size_t cap = data.size() * 2 + 1;
    unique_ptr<IHashTable<T>> ch(new ChainedHashTable<T>(cap, fn));
    unique_ptr<IHashTable<T>> op(new OpenAddressingHashTable<T>(cap, fn));
    for (const auto& x : data) { ch->add(x); op->add(x); }
    return make_pair(move(ch), move(op));
}

template<typename T>
double timeSearch(IHashTable<T>& t, const vector<T>& queries) {
    auto s = chrono::high_resolution_clock::now();
    for (const auto& q : queries) t.isContains(q);
    auto e = chrono::high_resolution_clock::now();
    return chrono::duration<double, std::micro>(e - s).count();
}

template<typename T>
void analyzeOne(const string& name, const vector<T>& data,const vector<T>& queries) {
    size_t cap = data.size() * 2 + 1;
    cout << "\n" << name << ": N=" << data.size() << ", Q=" << queries.size() << ", capacity=" << cap << "\n";
    cout << fixed << setprecision(1);

    for (const auto& h : getAllHashFunctions<T>()) {
        auto t = buildTables(data, h.second);
        size_t c1 = t.first->collisionCount();
        size_t c2 = t.second->collisionCount();
        double tc = timeSearch(*t.first, queries);
        double to = timeSearch(*t.second, queries);

        cout << "\n  " << h.first << "\n";
        cout << "    коллизии:  chained " << c1 << " (" << (100.0 * c1 / data.size()) << "%),  " << "open " << c2
             << " (" << (100.0 * c2 / data.size()) << "%)\n";
        cout << "    поиск:     chained " << tc << " us,  open " << to << " us\n";}
}

void runAnalysis() {
    cout << "\nАнализ коллизий и скорости поиска\n";
    mt19937 rng(12345);

    {uniform_int_distribution<int> in(0, 1000000), out(1000001, 2000000);
        vector<int> d, q;
        for (int i = 0; i < 2000; ++i) d.push_back(in(rng));
        for (int i = 0; i < 1000; ++i) { q.push_back(d[i % 2000]); q.push_back(out(rng)); }
        analyzeOne<int>("int", d, q);}
    {uniform_int_distribution<int> in(0, 1000000);
        vector<string> d, q;
        for (int i = 0; i < 1200; ++i)
            d.push_back("key_" + to_string(in(rng)) + "_" + to_string(i));
        for (int i = 0; i < 1000; ++i) {
            q.push_back(d[i % 1200]);
            q.push_back("absent_" + to_string(i));
        }
        analyzeOne<string>("string", d, q);}
    { uniform_int_distribution<int> in(0, 9999), out(100000, 200000);
    auto gen = [&](uniform_int_distribution<int>& dist) {
        vector<int> v(5);
        for (auto& x : v) x = dist(rng);
        return IntArray{v[0], v[1], v[2], v[3], v[4]}; 
    };
    vector<IntArray> d, q;                               
    for (int i = 0; i < 1000; ++i) d.push_back(gen(in));
    for (int i = 0; i < 800; ++i) {
        q.push_back(d[i % 1000]);
        q.push_back(gen(out));
    }
    analyzeOne<IntArray>("int[]", d, q);                  
    }

    cout << "\nАнализ завершён.\n";
}

// ПОЛЬЗОВАТЕЛЬСКИЙ ИНТЕРФЕЙС

map<string, unique_ptr<IHashTable<int>>> tablesInt; // хранилища таблиц 
map<string, unique_ptr<IHashTable<string>>> tablesStr;
map<string, unique_ptr<IHashTable<IntArray>>> tablesArr;

template<typename T>
bool safeRead(stringstream& ss, T& data) { // чтение данных из консоли, проверка типа данных
    if (!(ss >> data)) {
        cout << "Неверный формат данных! Ожидается корректное значение.\n";
        return false;
    }
    int next = ss.peek();
    if (next != EOF && !std::isspace(next)) {
        cout << "Неверный формат данных! Ожидается корректное значение.\n";
        return false;
    }
    return true;
}

template<>
bool safeRead<IntArray>(stringstream& ss, IntArray& data) { // специализация для массива
    int x;
    if (!(ss >> x)) {
        cout << "Массив не может быть пустым или содержать буквы в начале.\n";
        return false;}
    data.push_back(x);
    while (ss >> x) {
        data.push_back(x);}
    if (!ss.eof()) { 
        cout << "В массиве могут быть только целые числа!\n";
        return false;}
    return true;
}

void checkExtraArgs(stringstream& ss) { // проверка лишних слов в конце команды
    string extra;
    if (ss >> extra) {
        cout << "Лишние аргументы проигнорированы.\n";
    }
}

template<typename T> // обработка команд 
bool processCommand(map<string, unique_ptr<IHashTable<T>>>& tables, const string& cmd, stringstream& ss) {
    string name;
    if (!(ss >> name)) {
        cout << "Не указано имя таблицы.\n";
        return true;}
    if (tables.find(name) == tables.end()) return false; // есть ли таблица
    IHashTable<T>* table = tables[name].get();
    T data;
    try {
        if (cmd == "add") { // добавление элемента в таблицу
            if (!safeRead(ss, data)) return true;
            table->add(data);
            cout << "Успешно добавлено.\n";
            checkExtraArgs(ss);
        }
        else if (cmd == "isContains") { // есть ли data в талице
            if (!safeRead(ss, data)) return true;
            cout << (table->isContains(data) ? "Да, содержится." : "Нет, не найдено.") << "\n";
            checkExtraArgs(ss);
        }
        else if (cmd == "getHashId") { // ид хэша
            if (!safeRead(ss, data)) return true;
            cout << "  Bucket id: " << table->getHashId(data) << "\n";
            checkExtraArgs(ss);
        }
        else if (cmd == "getHash") { // сырой хэш
            if (!safeRead(ss, data)) return true;
            cout << "  Raw hash: " << table->getRawHash(data) << "\n";
            checkExtraArgs(ss);
        }
        else if (cmd == "getDataId") { // данные по ид
            size_t id;
            if (!(ss >> id)) { cout << "Id должен быть числом.\n"; return true; }
            try {
                cout << "Данные по id " << id << ": ";
                printElement(cout, table->getDataId(id));
                cout << "\n";
            } catch (const exception& e) { cout << "Ошибка: " << e.what() << "\n"; }
            checkExtraArgs(ss);
        }
        else if (cmd == "getData") { // данные по сырому хэшу
            size_t h;
            if (!(ss >> h)) { cout << "Хэш должен быть числом.\n"; return true; }
            try {
                cout << "Данные по хэшу " << h << ": ";
                printElement(cout, table->getData(h));
                cout << "\n";
            } catch (const exception& e) { cout << "Ошибка: " << e.what() << "\n"; }
            checkExtraArgs(ss);
        }
        else if (cmd == "deleteData") { // удаление данных из ячейки
            if (!safeRead(ss, data)) return true;
            if (table->deleteData(data)) cout << "Успешно удалено.\n";
            else cout << "Элемент не найден, удалять нечего.\n";
            checkExtraArgs(ss);
        }
        else if (cmd == "size") { // размер таблицы
            cout << "Размер таблицы: " << table->size() << "\n";
        }
        else if (cmd == "isEmpty") { // пуста ли таблица
            cout << (table->isEmpty() ? "Таблица пуста." : "Таблица содержит элементы.") << "\n";
        }
        else { // команда неизвестна
            return false; 
        }
    } catch (const exception& e) { // отлов переполненности таблицы
        cout << "Критическая ошибка выполнения: " << e.what() << "\n";
    }
    return true;
}

// обработка clear/print с именем таблицы, имя не указано - применяется ко ВСЕМ табл
void handleClearOrPrint(const string& cmd, stringstream& ss, map<string, unique_ptr<IHashTable<int>>>& ti,
                        map<string, unique_ptr<IHashTable<string>>>& ts, map<string, unique_ptr<IHashTable<IntArray>>>& ta) {
    string name;

    if (ss >> name) {
        if (ti.count(name)) { // имя указано
            if (cmd == "clear") { ti[name]->clear(); cout << "Таблица '" << name << "' (int) очищена.\n"; }
            else { cout << "Таблица '" << name << "' (int):\n"; ti[name]->print(); }
            return;}
        if (ts.count(name)) {
            if (cmd == "clear") { ts[name]->clear(); cout << "Таблица '" << name << "' (string) очищена.\n"; }
            else { cout << "Таблица '" << name << "' (string):\n"; ts[name]->print(); }
            return;}
        if (ta.count(name)) {
            if (cmd == "clear") { ta[name]->clear(); cout << "Таблица '" << name << "' (int[]) очищена.\n"; }
            else { cout << "Таблица '" << name << "' (int[]):\n"; ta[name]->print(); }
            return;}
        cout << "Таблица с именем '" << name << "' не найдена.\n";
        return;
    }

    if (cmd == "clear") { // имя НЕ указано - все таблицы
        for (auto& p : ti) p.second->clear();
        for (auto& p : ts) p.second->clear();
        for (auto& p : ta) p.second->clear();
        cout << "Все таблицы очищены.\n";
        return;}
    
    if (ti.empty() && ts.empty() && ta.empty()) { // print без имени
        cout << "Нет созданных таблиц.\n";
        return;}
    for (auto& p : ti) { cout << "\nТаблица '" << p.first << "' (int):\n";    p.second->print(); }
    for (auto& p : ts) { cout << "\nТаблица '" << p.first << "' (string):\n"; p.second->print(); }
    for (auto& p : ta) { cout << "\nТаблица '" << p.first << "' (int[]):\n";  p.second->print(); }
}

void printHelp() { // текст справки 
    cout << "Доступные команды:\n";
    cout << "  create [int/str/int[]] <имя табл> <chained/open> <вариант_хэша> - создать новую таблицу\n";
    cout << "  add <имя табл> <данные> - добавить элемент\n";
    cout << "  isContains <имя табл> <данные> - есть ли элемент в таблице\n";
    cout << "  getHashId <имя табл> <данные> - индекс корзины\n";
    cout << "  getHash <имя табл> <данные> - сырой хэш по хэш-функции таблицы\n";
    cout << "  getDataId <имя табл> <индекс> - данные по индексу корзины\n";
    cout << "  getData <имя табл> <хэш> - данные по сырому хэшу\n";
    cout << "  deleteData <имя табл> <данные> - удалить элемент\n";
    cout << "  size <имя табл> - количество элементов в таблице\n";
    cout << "  isEmpty <имя табл> - пуста ли таблица\n";
    cout << "  clear [имя табл] - очистить таблицу; без имени - очистить ВСЕ таблицы\n";
    cout << "  print [имя табл] - вывести таблицу; без имени - вывести ВСЕ таблицы\n";
    cout << "  drop <имя табл> - удалить таблицу из памяти\n";
    cout << "  rawHash <int|str|int[]> <variant> <данные> - сырой хэш по данным\n\n";
    
    cout << "  load <имя> <файл.txt> - загрузить данные из файла в таблицу\n";
    cout << "  save <имя> <файл.txt> - сохранить содержимое таблицы в файл\n";
    cout << "  test - запустить автоматические тесты\n";
    cout << "  analyze - запустить анализ колизий и скорости\n";
    cout << "  exit - завершить работу программы\n\n";

    cout << "Тип данных:\n";
    cout << "   int - целые числа\n";
    cout << "   str - строки\n";
    cout << "   int[] - массив целых чисел\n\n";
    
    cout << "Имя таблицы: любое слово без пробелов (например, t1, myTable)\n";
    cout << "Метод разрешения коллизий:\n";
    cout << "   chained - метод цепочек\n";
    cout << "   open - открытая адресация\n";
    
    cout << "Номер хэш-функции (зависит от типа):\n";
    cout << "   Для int:\n";
    for (size_t i = 0; i < getAllHashFunctions<int>().size(); ++i)
        cout << "     " << (i + 1) << ". - " << getAllHashFunctions<int>()[i].first << "\n";
    cout << "   Для str:\n";
    for (size_t i = 0; i < getAllHashFunctions<string>().size(); ++i)
        cout << "     " << (i + 1) << ". - " << getAllHashFunctions<string>()[i].first << "\n";
    cout << "   Для int[]:\n";
    for (size_t i = 0; i < getAllHashFunctions<IntArray>().size(); ++i)
        cout << "     " << (i + 1) << ". - " << getAllHashFunctions<IntArray>()[i].first << "\n";
    cout << "\nПример: create int t1 chained 1\n\n";
}

// ЗАПИСЬ И ЧТЕНИЕ ИЗ ФАЙЛА

template<typename T> // загрузка из файла для int и string
bool handleLoad(map<string, unique_ptr<IHashTable<T>>>& tables, const string& name, const string& filename) {
    if (tables.find(name) == tables.end()) return false; // если таблицы такого типа нет

    ifstream file(filename);
    if (!file.is_open()) {
        cout << "Не удалось открыть файл '" << filename << "'\n";
        return true;}

    T data;
    int count = 0;
    while (file >> data) {
        tables[name]->add(data);
        count++;
    }
    cout << "Загружено элементов в таблицу '" << name << "': " << count << "\n";
    return true;
}

template<> // для int[] чтение построчно
bool handleLoad<IntArray>(map<string, unique_ptr<IHashTable<IntArray>>>& tables, const string& name, const string& filename) {
    if (tables.find(name) == tables.end()) return false;
    
    ifstream file(filename);
    if (!file.is_open()) {
        cout << "Не удалось открыть файл '" << filename << "'\n";
        return true;
    }
    
    string line;
    int count = 0;
    while (getline(file, line)) {
        if (line.empty()) continue;
        stringstream ss(line);
        IntArray v;
        int x;
        while (ss >> x) v.push_back(x);
        if (!v.empty()) {
            tables[name]->add(v);
            count++;
        }
    }
    cout << "Загружено массивов в таблицу '" << name << "': " << count << "\n";
    return true;
}

template<typename T> // сохранение в файл
bool handleSave(map<string, unique_ptr<IHashTable<T>>>& tables, const string& name, const string& filename) {
    if (tables.find(name) == tables.end()) return false; // если таблицы такого типа нет
    
    ofstream file(filename);
    if (!file.is_open()) {
        cout << "Не удалось создать файл '" << filename << "'\n";
        return true;
    }
    
    tables[name]->print(file); // передача файлового потока в print
    cout << "Таблица '" << name << "' успешно сохранена в файл '" << filename << "'\n";
    return true;
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    cout << "Программа для работы с хэш-таблицами.\n"
         << "Реализованы хэш-таблицы методом цепочек и методом открытой адресации.\n"
         << "Поддерживаемые типы данных: int, string, int[].\n"
         << "Доступные хэш-функции можно посмотреть при создании таблицы.\n"
         << "Для вызова справки введите команду help.\n"
         << "Для выхода введите команду exit.\n\n";
    printHelp();

    cout << "Запустить автоматические тесты и анализ коллизий? (y/n): ";
    string answer;
    getline(cin, answer);
    if (answer == "y" || answer == "Y") {
        runTests();
        runAnalysis();
        cout << "Нажмите Enter, чтобы перейти в интерактивный режим...";
        getline(cin, answer);
    }

    string line;
    while (true) { // программа работает
        cout << "> ";
        if (!getline(cin, line)) break;
        
        stringstream ss(line);
        string cmd;
        if (!(ss >> cmd)) continue; 

        if (cmd == "exit") {
            cout << "Вы вышли из программы.\n";
            break;}
        else if (cmd == "help") {
            printHelp();}
        else if (cmd == "test") { // тесты
            runTests();}
        else if (cmd == "analyze") { // анализ коллизий
            runAnalysis();}
        else if (cmd == "drop") { // удаление таблицы с именем по имени
            string name;
            if (!(ss >> name)) { cout << "Не указано имя таблицы.\n"; continue; }
            bool removed = tablesInt.erase(name)|| tablesStr.erase(name)|| tablesArr.erase(name);
            if (removed) cout << "Таблица '" << name << "' удалена.\n";
            else cout << "Таблица с именем '" << name << "' не найдена.\n";
        }
        else if (cmd == "rawHash") { // вычисление сырого хэша 
            string type;
            size_t variant;
            if (!(ss >> type >> variant)) {
                cout << "Формат: rawHash <int|str|int[]> <вариант> <данные>\n";
                continue;
            }
            try {
                if (type == "int") {
                    int x;
                    if (!safeRead(ss, x)) continue;
                    auto fn = getHashFunctionByNumber<int>(variant);
                    cout << "Raw hash (" << getHashFunctionNameByNumber<int>(variant)
                        << "): " << fn(x) << "\n";
                } else if (type == "str") {
                    string s;
                    if (!safeRead(ss, s)) continue;
                    auto fn = getHashFunctionByNumber<string>(variant);
                    cout << "Raw hash (" << getHashFunctionNameByNumber<string>(variant)
                        << "): " << fn(s) << "\n";
                } else if (type == "int[]") {
                    IntArray v;
                    if (!safeRead(ss, v)) continue;
                    auto fn = getHashFunctionByNumber<IntArray>(variant);
                    cout << "Raw hash (" << getHashFunctionNameByNumber<IntArray>(variant)
                        << "): " << fn(v) << "\n";
                } else {
                    cout << "Неизвестный тип. Доступны: int, str, int[].\n";
                }
            } catch (const exception& e) {
                cout << "Ошибка: " << e.what() << "\n";
            }
            checkExtraArgs(ss);
        }
        else if (cmd == "load" || cmd == "save") {
            string name, filename;
            if (!(ss >> name >> filename)) {
                cout << "Неверный формат. Пример: " << cmd << " t1 data.txt\n";
                continue;
            }
            if (cmd == "load") { // поиск по имени и вызов функции 
                if (handleLoad(tablesInt, name, filename)) continue;
                if (handleLoad(tablesStr, name, filename)) continue;
                if (handleLoad(tablesArr, name, filename)) continue;
            } else {
                if (handleSave(tablesInt, name, filename)) continue;
                if (handleSave(tablesStr, name, filename)) continue;
                if (handleSave(tablesArr, name, filename)) continue;
            }
            
            cout << "Таблица с именем '" << name << "' не найдена.\n";
        }
        else if (cmd == "create") {
            string type, name, method;
            string hashNumStr;
            if (!(ss >> type >> name >> method >> hashNumStr)) { // защита от букв
                cout << "Неверный формат. Пример: create int t1 chained 1\n";
                continue;}
            if (tablesInt.count(name) || tablesStr.count(name) || tablesArr.count(name)) { // от дубликатов имен таблиц
                cout << "Таблица с именем '" << name << "' уже существует!\n";
                continue;}
            if (method != "chained" && method != "open") { // от неверного метода
                cout << "Метод должен быть 'chained' (метод цепочки) или 'open' (открытая адресация).\n";
                continue;}

            int hashNum;
            try { // от букв вместо номера хэш-функции
                hashNum = stoi(hashNumStr);
            } catch (...) {
                cout << "Номер хэш-функции должен быть числом.\n";
                continue;
            }
            if (hashNum <= 0) {
                cout << "Номер хэш-функции должен быть положительным.\n";
                continue;}

            try {
                if (type == "int") {
                    auto hFn = getHashFunctionByNumber<int>(hashNum);
                    if (method == "chained") tablesInt[name] = make_unique<ChainedHashTable<int>>(10, hFn);
                    else tablesInt[name] = make_unique<OpenAddressingHashTable<int>>(10, hFn);
                } else if (type == "str") {
                    auto hFn = getHashFunctionByNumber<string>(hashNum);
                    if (method == "chained") tablesStr[name] = make_unique<ChainedHashTable<string>>(10, hFn);
                    else tablesStr[name] = make_unique<OpenAddressingHashTable<string>>(10, hFn);
                } else if (type == "int[]") {
                    auto hFn = getHashFunctionByNumber<IntArray>(hashNum);
                    if (method == "chained") tablesArr[name] = make_unique<ChainedHashTable<IntArray>>(10, hFn);
                    else tablesArr[name] = make_unique<OpenAddressingHashTable<IntArray>>(10, hFn);
                } else {
                    cout << "Неизвестный тип. Доступны: int, str, int[].\n";
                    continue;
                }
                cout << "  Таблица '" << name << "' успешно создана.\n";
            } catch (const exception& e) { // номер хэш-функции вне диапазона
                cout << "Ошибка создания " << e.what() << "\n";
            }
        }
        else if (cmd == "clear" || cmd == "print") {
            handleClearOrPrint(cmd, ss, tablesInt, tablesStr, tablesArr);
        }
        else {
            auto pos = ss.tellg();
            string nameProbe;
            if (!(ss >> nameProbe)) {
                cout << "Не указано имя таблицы.\n";
                continue;
            }
            ss.clear();
            ss.seekg(pos);

            bool tableFound = false;
            bool cmdKnown   = false;

            auto tryProcess = [&](auto& tables) {
                if (!tables.count(nameProbe)) return false;
                cmdKnown = processCommand(tables, cmd, ss);
                tableFound = true;
                return true;
            };

            if (tryProcess(tablesInt)) {}
            else if (tryProcess(tablesStr)) {}
            else if (tryProcess(tablesArr)) {}

            if (!tableFound) {
                cout << "Таблица с именем '" << nameProbe << "' не найдена.\n";
            } else if (!cmdKnown) {
                cout << "Неизвестная команда: " << cmd << ". Введите 'help'.\n";
            }
        }
    }
    return 0;
}
