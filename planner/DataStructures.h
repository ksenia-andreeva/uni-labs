#pragma once
#include <vector>
#include <iostream>
#include <utility> 

using namespace std;

// СТЕК 

template<typename T>
class Stack { // стек на vector<T> 
    vector<T> data; // вершина стека - последний элемент вектора

public:
    void push(const T& x) { data.push_back(x); } // положить элемент на вершину
    void push(T&& x) { data.push_back(std::move(x)); }

    bool pop(T& out) { // снять элемент в вершины
        if (data.empty()) return false; // если стек пуст 
        out = std::move(data.back());
        data.pop_back();
        return true; 
    }

    bool peek(T& out) const { // посмотреть вершину 
        if (data.empty()) return false; // если пусто
        out = data.back();
        return true;
    }

    T& top() { return data.back(); } // прямой доступ к вершине
    const T& top() const { return data.back(); }

    bool empty() const { return data.empty(); }
    size_t size() const { return data.size(); }
    void clear() { data.clear(); }

    void dropOldest() { // удалить самый старый элемент 
        if (data.empty()) return;
        data.erase(data.begin());
    }
};

// БИНАРНАЯ КУЧА

struct HeapEntry { // элемент кучи 
    double key; // приоритет задачи
    int id; // id задачи

    bool operator<(const HeapEntry& o) const { // оператор сравнения
        if (key != o.key) return key < o.key; // сначала по приоритету
        return id > o.id;
    }
};

template<typename T>
class BinaryHeap { // бинарная куча
    vector<T> data; // массив-куча

    void siftUp(size_t i) { // поднимать элемент вверх, пока он больше родителя
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (data[p] < data[i]) { // родитель меньше - обмен
                swap(data[p], data[i]);
                i = p;
            } else break;
        }
    }

    void siftDown(size_t i) { // опустить вниз, пока дите больше
        size_t n = data.size();
        while (true) {
            size_t l = 2 * i + 1;
            size_t r = 2 * i + 2;
            size_t largest = i;
            if (l < n && data[largest] < data[l]) largest = l;
            if (r < n && data[largest] < data[r]) largest = r;
            if (largest == i) break;
            swap(data[i], data[largest]);
            i = largest;
        }
    }

public:
    void push(const T& x) { // добавить элемент O(log n)
        data.push_back(x);
        siftUp(data.size() - 1);
    }

    bool peek(T& out) const { // посмотреть максимум не извлекая
        if (data.empty()) return false;
        out = data[0];
        return true;
    }

    bool pop(T& out) { // извлечь максимум O(log n)
        if (data.empty()) return false;
        out = data[0]; // максимум - корень
        data[0] = data.back(); // на корень - последний элемент
        data.pop_back();
        if (!data.empty()) siftDown(0); // вниз его
        return true;
    }

    const T& top() const { return data[0]; } // посмотреть максимум не извлекая O(1)

    bool empty() const { return data.empty(); }
    size_t size()  const { return data.size(); }
    void clear() { data.clear(); }

    
    void buildFrom(const vector<T>& v) { // строить кучу из массива O(n) (алгоритм Флойда)
        data = v;
        if (data.empty()) return; // siftDown для всех внутренних узлов снизу вверх
        for (long long i = (long long)data.size() / 2 - 1; i >= 0; --i)
            siftDown((size_t)i); // n/2 - 1 последний внутренний узел (у листьев детей нет)
    }

    void update(size_t i, const T& val) { // ручное обновление элемента по индексу O(log n) 
        if (i >= data.size()) return;
        data[i] = val;
        siftUp(i);
        siftDown(i);
    }

    const vector<T>& rawData() const { return data; } // доступ к сырому массиву (отладка)

    void print(ostream& os = cout) const { // печать сырого обхода (отладка)
        for (size_t i = 0; i < data.size(); ++i)
            os << "  [" << i << "] key=" << data[i].key
               << " id=" << data[i].id << "\n";
    }

    void printSorted(ostream& os = cout) const { // печать в порядке убывания кучи (на копии)
        BinaryHeap<T> copy = *this;
        T e;
        while (copy.pop(e))
            os << "  key=" << e.key << " id=" << e.id << "\n";
    }
};