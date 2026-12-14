#pragma once

#include "my_vector.h"
#include <cstddef>
#include <stdexcept>

template <typename T> // для множества типов данных
class MyDeque { // двусторонняя очередь 
public:
    using value_type = T;
    using size_type = std::size_t;

    MyDeque() = default; // конструкторы
    MyDeque(const MyDeque&) = default;
    MyDeque& operator=(const MyDeque&) = default; // копирование
    ~MyDeque() = default; // деструктор

    std::size_t size() const {return left_.size()+right_.size();} // вывод длины 
    bool empty() const {return left_.empty() && right_.empty();} // пусто ли в деке

    void push_back(const T& value) { // добавление элемента в конец
        T copy = value; 
        right_.push_back(copy);
    }

    void push_front(const T& value) { // добавление в начало
        T copy = value; 
        left_.push_back(copy);
    }

    T& operator[](std::size_t i) { // доступ по индексу 
        if (i < left_.size()) {
            return left_[left_.size() - 1 - i];}
        return right_[i - left_.size()];
    }
    const T& operator[](std::size_t i) const {
        if (i < left_.size()) {
            return left_[left_.size() - 1 - i];}
        return right_[i - left_.size()];
    }

    T& at(std::size_t i) { // доступ по индексу с проверкой
        if (i >= size()) {
            throw std::out_of_range("MyDeque::at: index out of range");}
        return (*this)[i];
    }
    const T& at(std::size_t i) const {
        if (i >= size()) {
            throw std::out_of_range("MyDeque::at: index out of range");}
        return (*this)[i];
    }

    T& back() { // доступ к концу
        if (right_.empty()) { // если нужная половина вектора пуста 
            if (left_.empty()) { // смотрим другую половину
                throw std::out_of_range("MyDeque::back: empty");}
            return left_.front(); 
        }
        return right_.back();
    }
    const T& back() const { 
        if (right_.empty()) { 
            if (left_.empty()) {
                throw std::out_of_range("MyDeque::back: empty");}
            return left_.front();   
        }
        return right_.back();
    }

    T& front() { // доступ к началу
        if (!left_.empty()) {
            return left_.back();}
        if (right_.empty()) {
            throw std::out_of_range("MyDeque::front: empty");}
        return right_.front();       
    }
    const T& front() const {
        if (!left_.empty()) {
            return left_.back();}
        if (right_.empty()) {
            throw std::out_of_range("MyDeque::front: empty");}
        return right_.front();       
    }

    void pop_back() { // удаление последнего элемента
        if (right_.empty()) {
            if (left_.empty()) throw std::out_of_range("MyDeque::pop_back: empty");
            left_.erase(0);   
            return;
        }
        right_.pop_back();
    }

    void pop_front() { // удаление начального элемента
        if (left_.empty()) {
            if (right_.empty()) throw std::out_of_range("MyDeque::pop_front: empty");
            right_.erase(0);   // O(n), но допустимо
            return;
        }
        left_.pop_back();
    }

    void clear() { left_.clear(); right_.clear();} // очистка с сохранением вместимости

private:
    MyVector<T> left_;   // левая часть деки в обратном порядке
    MyVector<T> right_;  // правая в прямом порядке
};