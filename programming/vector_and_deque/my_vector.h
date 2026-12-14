#pragma once

#include <cstddef>
#include <stdexcept>

template <typename T> // для множества типов данных
class MyVector {
public:
    MyVector() = default; // пустой вектор с настройками по умолчанию
    
    explicit MyVector (std::size_t n, const T& value=T{}) // конструктор
        : data_(new T[n]), size_(n), capacity_(n) { 
        for (std::size_t i=0; i<n; ++i) {
            data_[i]=value;}
    } // explicit запрещает присваивание 

    MyVector(const MyVector& other) { // конструктор копирования
        reserve(other.size_);
        for (std::size_t i = 0; i < other.size_; ++i) {
            data_[i] = other.data_[i];
        }
        size_ = other.size_;   
    }

    MyVector& operator=(const MyVector& other) { // оператор присваивания 
        if (this==&other) { return *this;} // самоприсваивание
        if (other.size_ > capacity_) { // нет места на все - перевыделение
            T* new_data=new T[other.size_];
            for (std::size_t i=0; i< other.size_; ++i) {
                new_data[i]=other.data_[i];
            }
            delete[] data_;
            data_=new_data;
            capacity_=other.size_; 
        } else {
            for (std::size_t i=0; i<other.size_; ++i) {
                data_[i]=other.data_[i];
            }
        }
        size_=other.size_;
        return *this;
    }

    ~MyVector() {delete[] data_;}   // деструктор

    std::size_t size() const {return size_;} // вывод длины вектора
    std::size_t capacity() const {return capacity_;} // емкость
    bool empty() const {return size_==0;} // пустой ли вектор

    T& operator[](std::size_t i) { // доступ к элементу без проверки границ
        return data_[i];}
    const T& operator[](std::size_t i) const {
        return data_[i];}

    T& at(std::size_t i) { // доступ к элементу с проверкой границ
        if (i >= size_) {
            throw std::out_of_range("MyVector::at: index out of range");}
        return data_[i];
    }
    const T& at(std::size_t i) const {
        if (i >= size_) {
            throw std::out_of_range("MyVector::at: index out of range");}
        return data_[i];
    }

    T& front() { // вывод первого элемента
        if (size_ == 0) {
            throw std::out_of_range("MyVector::front: empty");}
        return data_[0];
    }
    const T& front() const {
        if (size_ == 0) {
            throw std::out_of_range("MyVector::front: empty");}
        return data_[0];
    }

    T& back() { // вывод последнего элемента
        if (size_ == 0) {
            throw std::out_of_range("MyVector::back: empty");}
        return data_[size_-1];
    }
    const T& back() const {
        if (size_ == 0) {
            throw std::out_of_range("MyVector::back: empty");}
        return data_[size_-1];
    }
    
    T* begin() {return data_;} // указатель на начало вектора
    const T* begin() const {return data_;}

    T* end() {return data_ + size_;} // указатель на конец вектора
    const T* end() const {return data_ + size_;}

    void reserve(std::size_t n) { // выделение нового места
        if (n<=capacity_) { return;}
        T* new_data = new T[n];
        for (std::size_t i=0; i<size_; ++i) {
            new_data[i] = data_[i];
        }
        delete[] data_;
        data_=new_data;
        capacity_=n;
    }

    void push_back(const T& value) { // добавление нового элемента в конец
        T copy = value; // защита от ссылок
        if (size_==capacity_) {
            std::size_t new_cap=(capacity_==0) ? 1: capacity_*2;
            reserve(new_cap);
        }
        data_[size_]=copy;
        ++size_;
    }

    void pop_back() { // удаление последнего элемента
        if (size_==0) {
            throw std::out_of_range("MyVector::pop_back: empty");}
        --size_; // не трогает память
    }

    void resize(std::size_t n, const T& value=T{}) { // приведение к длине n
        if (n<size_) { // обрезать массив до n 
            size_=n;
            return;}
        if (n==size_) {return;} // оставить
        T copy = value;
        if (n>capacity_) {reserve(n);} 
        for (std::size_t i=size_; i<n; ++i) { // дополнить до n 
            data_[i]=copy;
        }
        size_=n;
    }

    void insert(std::size_t pos, const T& value) { // вставка перед pos
        if (pos > size_) {
            throw std::out_of_range("MyVector::insert: pos > size");}
        T copy = value;        
        if (size_ == capacity_) {
            std::size_t new_cap = (capacity_ == 0) ? 1 : capacity_ * 2;
            reserve(new_cap);}
        for (std::size_t i = size_; i > pos; --i) { // сдвиг от конца к началу
            data_[i] = data_[i - 1];
        }
        data_[pos] = copy;
        ++size_;
    }

    void erase(std::size_t pos) { // удаление pos, сдвиг от начала к концу
        if (pos >= size_) {
            throw std::out_of_range("MyVector::erase: pos >= size");}
        for (std::size_t i = pos; i + 1 < size_; ++i) { 
            data_[i] = data_[i + 1];
        }
        --size_;
    }

    void clear() { size_=0;} // очистка, вместимость сохраняется

private:
    T* data_=nullptr; // укакзатель на массив
    std::size_t size_=0; // сколько занято ячеек 
    std::size_t capacity_=0; // сколько ячеек выделено
};
