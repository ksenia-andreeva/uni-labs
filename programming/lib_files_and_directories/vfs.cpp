#include "vfs.hpp"
#include <stdexcept>
#include <utility>

namespace vfs { 

namespace { // видно только в файле vfs.cpp

void validateName(const std::string& name) { // проверка корректности имени (для Entry)
    if (name.empty()) {
        throw std::invalid_argument("vfs: empty name");}
    if (name == "." || name == "..") {
        throw std::invalid_argument("vfs: reserved name");}
    if (name.find_first_of("/\\") != std::string::npos) {
        throw std::invalid_argument("vfs: slash in name");}
    if (name.find('\0') != std::string::npos) {
        throw std::invalid_argument("vfs: NUL byte in name");}
}

std::size_t indexOf(const std::vector<std::unique_ptr<Entry>>& v, // поиск элемента по имени
                    const std::string& name) { // внутри вектора детей каталога
    for (std::size_t i = 0; i < v.size(); ++i) { 
        if (v[i]->name() == name) {
            return i;}
    }
    return v.size();
}

} // namespace

// Entry 

Entry::Entry(std::string name) { // конструктор
    validateName(name); // проверяет имя 
    name_ = std::move(name); // если ок - перемещает имя из name в поле 
}

const std::string& Entry::name() const noexcept { // возврат ссылки на имя, noexcept тк не выбрасывает исключения
    return name_;}

// File

File::File(std::string name, std::string content) // конструктор списком инициализации
    : Entry(std::move(name)), content_(std::move(content)) {} // вызов конструктора Entry, приватного поля содуржимого  

const std::string& File::content() const noexcept { // возвращает ссылку на содержимое для чтения
    return content_;}

void File::write(std::string content) { // перемещает значение в поле содержимого файла
    content_ = std::move(content);}

std::size_t File::size() const noexcept { // возврат длины строки в байтах, реализация вирт метода из Entry
    return content_.size();}

std::unique_ptr<Entry> File::clone() const { // создает новый объект передавая в его конструктор копию заданного
    return std::make_unique<File>(*this);} // реализация вирт метода глубокого копирования 

// Directory

Directory::Directory(std::string name) : Entry(std::move(name)) {} // вызов конструктора Entry

Directory::Directory(const Directory& other) : Entry(other) { // конструктор копирования, вызов копирования имени оригинала
    children_.reserve(other.children_.size()); // выделение памяти под колво детей
    for (const auto& child : other.children_) { // проход по детям, клонирование каждого
        children_.push_back(child->clone());
    }
}

void Directory::add(std::unique_ptr<Entry> entry) { // добавление нового элемента в кталог
    if (!entry) {
        throw std::invalid_argument("vfs: null entry");}
    if (indexOf(children_, entry->name()) != children_.size()) {
        throw std::invalid_argument("vfs: duplicate name");}
    children_.push_back(std::move(entry)); // передача владения объектом в вектор детей
}

Entry* Directory::find(const std::string& name) noexcept { // поиск ребенка по имени
    const auto i = indexOf(children_, name); 
    return i < children_.size() ? children_[i].get() : nullptr; // найден - указатель, иначе nullptr
}
const Entry* Directory::find(const std::string& name) const noexcept { // перегрузка для констант
    const auto i = indexOf(children_, name);
    return i < children_.size() ? children_[i].get() : nullptr;
}

bool Directory::remove(const std::string& name) noexcept { // удаление элемента по имени
    const auto i = indexOf(children_, name); 
    if (i == children_.size()) { // поиск индекса
        return false;}
    children_.erase(children_.begin() + static_cast<std::ptrdiff_t>(i)); // удаление 
    return true;
} 

std::size_t Directory::count() const noexcept { // колво детей
    return children_.size();}

std::size_t Directory::size() const noexcept { // суммарный размер файлов
    std::size_t total = 0;
    for (const auto& child : children_) { // проход по детям
        total += child->size(); // полиморфизм
    }
    return total;
}

std::unique_ptr<Entry> Directory::clone() const { // клонирование - создание нового Directory 
    return std::make_unique<Directory>(*this);} // передача в конструктор копирования нынешний Directory

} // namespace vfs