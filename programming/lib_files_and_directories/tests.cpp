#include "vfs.hpp"
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility> 

using namespace vfs;

// ВСПОМОГАТЕЛИ НА ТЕСТАХ

// макрос, выбрасывает исключение, которое ловит run в main 
#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::ostringstream os;                                        \
            os << "Check failed: " #cond << " at " __FILE__ << ":" << __LINE__; \
            throw std::runtime_error(os.str());                           \
        }                                                                 \
    } while (0)

template <typename F>
bool throwsInvalidArgument(F&& f) { // для проверки ожидаемых исключений 
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// ПРОВЕРКИ ИТЕРФЕЙСА

static void testInterface() {
    static_assert(std::is_abstract_v<Entry>, "Entry must be abstract");
    static_assert(std::has_virtual_destructor_v<Entry>, "Entry needs virtual dtor");
    static_assert(std::is_base_of_v<Entry, File>, "File inherits Entry");
    static_assert(std::is_base_of_v<Entry, Directory>, "Directory inherits Entry");
    static_assert(std::is_final_v<File>, "File is final");
    static_assert(std::is_final_v<Directory>, "Directory is final");

    static_assert(!std::is_copy_assignable_v<File>); // assignability deleted through Entry
    static_assert(!std::is_copy_assignable_v<Directory>);

    static_assert(std::is_same_v<decltype(std::declval<const Entry&>().name()), const std::string&>); // const-correct returns
    static_assert(std::is_same_v<decltype(std::declval<const File&>().content()), const std::string&>);
    static_assert(std::is_same_v<decltype(std::declval<const Directory&>().find("")), const Entry*>);
    static_assert(std::is_same_v<decltype(std::declval<Directory&>().find("")), Entry*>);
}

// ПРОВЕРКА БАЗОВЫХ ОПЕРАЦИЙ

static void testBasicOperations() {
    File f("a.txt", "hello");
    CHECK(f.name() == "a.txt");
    CHECK(f.content() == "hello");
    CHECK(f.size() == 5);

    f.write("");
    CHECK(f.size() == 0);
    CHECK(f.content().empty());

    f.write(std::string("a\0b", 3)); // байтовый размер, включая нулевые байты
    CHECK(f.size() == 3);

    File multi("m", std::string("\x80\x81\x82", 3));
    CHECK(multi.size() == 3);

    CHECK(throwsInvalidArgument([] { File x(""); })); // недопустимые имена
    CHECK(throwsInvalidArgument([] { File x("."); }));
    CHECK(throwsInvalidArgument([] { File x(".."); }));
    CHECK(throwsInvalidArgument([] { File x("a/b"); }));
    CHECK(throwsInvalidArgument([] { File x("a\\b"); }));
    CHECK(throwsInvalidArgument([] { File x(std::string("a\0b", 3)); }));
    CHECK(throwsInvalidArgument([] { Directory x(""); }));

    Directory d("root"); // add / find / remove
    CHECK(d.count() == 0);
    CHECK(d.find("a") == nullptr);
    CHECK(d.find("") == nullptr); // поиск не валидирует строку
    CHECK(d.find(".") == nullptr);
    CHECK(d.find("a/b") == nullptr);

    d.add(std::make_unique<File>("a", "123"));
    CHECK(d.count() == 1);
    CHECK(d.find("a") != nullptr);
    CHECK(d.find("a")->name() == "a");
    CHECK(d.find("a")->size() == 3);

    d.add(std::make_unique<File>("A", "0")); // регистрозависимость
    CHECK(d.count() == 2);
    CHECK(d.find("a")->name() == "a");
    CHECK(d.find("A")->name() == "A");

    CHECK(d.remove("a"));
    CHECK(!d.remove("a"));
    CHECK(d.find("a") == nullptr);
    CHECK(d.count() == 1);
    
    Entry* ptr = d.find("A"); // указатель из find остаётся валиден при add/remove других детей
    d.add(std::make_unique<File>("B", "x"));
    CHECK(ptr == d.find("A"));
    d.remove("B");
    CHECK(ptr == d.find("A"));
}

// ПРОВЕРКИ ВЛОЖЕННОСТИ 

static void testNesting() {
    Directory root("root");
    root.add(std::make_unique<File>("a.txt", "123"));

    auto sub = std::make_unique<Directory>("docs");
    sub->add(std::make_unique<File>("b.txt", "45"));
    root.add(std::move(sub));

    CHECK(root.size() == 5);
    CHECK(root.count() == 2);
    CHECK(root.find("b.txt") == nullptr); // поиск не рекурсивный

    Entry* docs = root.find("docs");
    CHECK(docs != nullptr);
    CHECK(docs->size() == 2);

    File* a = static_cast<File*>(root.find("a.txt")); // size обновляется после write
    a->write("1234567");
    CHECK(root.size() == 9);

    Directory* docsD = static_cast<Directory*>(root.find("docs")); // size обновляется после write во вложенном файле
    File* b = static_cast<File*>(docsD->find("b.txt"));
    b->write("");
    CHECK(root.size() == 7);

    Directory l1("l1"); // глубоко вложенное дерево
    auto l2 = std::make_unique<Directory>("l2");
    auto l3 = std::make_unique<Directory>("l3");
    l3->add(std::make_unique<File>("f", "abc"));
    l2->add(std::move(l3));
    l1.add(std::move(l2));
    CHECK(l1.size() == 3);

    CHECK(l1.remove("l2")); // удаление подкаталога уничтожает поддерево
    CHECK(l1.size() == 0);
    CHECK(l1.count() == 0);

    Directory empty("empty"); // пустой каталог
    CHECK(empty.size() == 0);
    CHECK(empty.count() == 0);
}

// ПРОВЕРКИ КОПИРОВАНИЯ

static void testCopying() {
    Directory root("root");
    root.add(std::make_unique<File>("a.txt", "123"));
    auto sub = std::make_unique<Directory>("docs");
    sub->add(std::make_unique<File>("b.txt", "45"));
    root.add(std::move(sub));

    // конструктор копирования 

    Directory copy(root);
    CHECK(copy.name() == root.name());
    CHECK(copy.size() == root.size());
    CHECK(copy.count() == root.count());
    // у копии свои адреса
    CHECK(copy.find("a.txt") != root.find("a.txt"));
    CHECK(copy.find("docs") != root.find("docs"));

    CHECK(copy.remove("docs")); // изменение копии не влияет на оригинал
    CHECK(copy.size() == 3);
    CHECK(root.size() == 5);

    File* copyA = static_cast<File*>(copy.find("a.txt"));
    copyA->write("XX");
    CHECK(copy.size() == 2);
    CHECK(static_cast<File*>(root.find("a.txt"))->content() == "123");
    CHECK(root.size() == 5);

    // clone

    auto cloned = root.clone();
    CHECK(cloned.get() != &root);
    CHECK(cloned->name() == root.name());
    CHECK(cloned->size() == 5);

    File* rootA = static_cast<File*>(root.find("a.txt")); // изменение оригинала не влияет на клон
    rootA->write("Y");
    CHECK(root.size() == 3);
    CHECK(cloned->size() == 5);

    Directory copy2(root); // clone и copy-ctor эквивалентны
    CHECK(copy2.size() == root.size());
    CHECK(copy2.name() == cloned->name());

    Directory* clonedDir = dynamic_cast<Directory*>(cloned.get()); // динамические типы сохранены в клоне
    CHECK(clonedDir != nullptr);
    Directory* clonedSub = dynamic_cast<Directory*>(clonedDir->find("docs"));
    CHECK(clonedSub != nullptr);
    File* clonedB = dynamic_cast<File*>(clonedSub->find("b.txt"));
    CHECK(clonedB != nullptr);
    CHECK(clonedB->content() == "45");

    File f("f", "data"); // File::clone независим
    auto fc = f.clone();
    CHECK(fc.get() != &f);
    CHECK(fc->name() == "f");
    CHECK(fc->size() == 4);
}

// ПРОВЕРКА ОШИБОК И ПАМЯТИ

static void testErrorsAndMemory() {
    Directory d("root");
    d.add(std::make_unique<File>("a", "x"));

    CHECK(throwsInvalidArgument([&] { d.add(nullptr); })); // nullptr
    CHECK(d.count() == 1);

    CHECK(throwsInvalidArgument([&] { d.add(std::make_unique<File>("a", "y")); })); // повтор имени
    CHECK(d.count() == 1);
    
    CHECK(throwsInvalidArgument([&] { d.add(std::make_unique<Directory>("a")); })); // повтор имени, другой тип
    CHECK(d.count() == 1);

    File* still = dynamic_cast<File*>(d.find("a")); // каталог не изменился после отказов
    CHECK(still != nullptr);
    CHECK(still->content() == "x");

    { // рекурсивное уничтожение - ASan поймает утечки
        Directory big("big");
        auto c1 = std::make_unique<Directory>("c1");
        c1->add(std::make_unique<File>("f1", "12345"));
        big.add(std::move(c1));
        big.add(std::make_unique<File>("f2", "678"));
    }

    Directory p("p"); // одинаковые имена в разных каталогах разрешены
    Directory q("q");
    p.add(std::make_unique<File>("same", "1"));
    q.add(std::make_unique<File>("same", "2"));
    CHECK(p.find("same")->size() == 1);
    CHECK(q.find("same")->size() == 1);

    const Directory& cp = p; // const-перегрузка find
    const Entry* ce = cp.find("same");
    CHECK(ce != nullptr);
    CHECK(ce->name() == "same");
    CHECK(cp.find("missing") == nullptr);
}

// ТЕСТЫ ПРИЛОЖЕНИЯ Б 

static void testAppendixB() {
    Directory root("root");
    root.add(std::make_unique<File>("a.txt", "123"));
    auto sub = std::make_unique<Directory>("docs");
    sub->add(std::make_unique<File>("b.txt", "45"));
    root.add(std::move(sub));

    CHECK(root.size() == 5);
    CHECK(root.count() == 2);
    CHECK(root.find("b.txt") == nullptr);

    Directory copy(root);
    CHECK(copy.remove("docs"));
    CHECK(copy.size() == 3);
    CHECK(root.size() == 5);

    auto cloned = root.clone();
    CHECK(cloned.get() != &root);
    CHECK(cloned->name() == "root");
    CHECK(cloned->size() == 5);

    File binary("raw", std::string("a\0b", 3));
    CHECK(binary.size() == 3);
}

// РАННЕР

static int run(const char* name, void (*fn)()) {
    try {
        fn();
        std::cout << name << " PASS\n";
        return 0;
    } catch (const std::exception& e) {
        std::cout << name << " FAIL: " << e.what() << "\n";
        return 1;
    } catch (...) {
        std::cout << name << " FAIL: unknown exception\n";
        return 1;
    }
}

int main() {
    int failed = 0;
    failed += run("testInterface", testInterface);
    failed += run("testBasicOperations", testBasicOperations);
    failed += run("testNesting", testNesting);
    failed += run("testCopying", testCopying);
    failed += run("testErrorsAndMemory", testErrorsAndMemory);
    failed += run("testAppendixB", testAppendixB);

    if (failed > 0) {
        std::cout << failed << " test(s) FAILED\n";
        return 1;
    }
    return 0;
}