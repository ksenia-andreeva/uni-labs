#include "test_runner.h"
#include "my_vector.h"
#include "my_deque.h"

#include <algorithm>
#include <deque>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

// вспомогательные типы 

struct Person { // пользовательская структура 
    string name; int age; double score;
    Person() : name(), age(0), score(0) {}
    Person(string n, int a, double s) : name(move(n)), age(a), score(s) {}
    bool operator==(const Person& o) const { // для ASSERT_EQUAL и std::find
        return name == o.name && age == o.age && score == o.score;
    }
};

ostream& operator<<(ostream& os, const Person& p) { // для вывода при расхождении
    return os << "{" << p.name << "," << p.age << "," << p.score << "}";
}

struct Tracked { // счетчик живых объектов
    static int alive;
    int value;
    Tracked(int v = 0) : value(v) { ++alive; }
    Tracked(const Tracked& o) : value(o.value) { ++alive; }
    Tracked& operator=(const Tracked& o) { value = o.value; return *this; }
    ~Tracked() { --alive; }
};
int Tracked::alive = 0; // исходное значение

// вспомогательные функции 

// перегрузки чтобы не требовать value_type от MyVector
template <typename T>
vector<T> Snap(const MyVector<T>& v) { // снимок логического содержимого контейнера
    vector<T> r; 
    for (size_t i = 0; i < v.size(); ++i) r.push_back(v[i]);
    return r;
}
template <typename T>
vector<T> Snap(const MyDeque<T>& d) {
    vector<T> r;
    for (size_t i = 0; i < d.size(); ++i) r.push_back(d[i]);
    return r;
}

// OutOfRange — проверяет, что лямбда бросает std::out_of_range
template <typename F> void OutOfRange(F f, const string& hint) { 
    try { f(); }
    catch (const std::out_of_range&) { return; }
    catch (...) { Assert(false, hint + ": wrong exception"); }
    Assert(false, hint + ": no exception"); // какая проверка упала
}

// MyVector 

void TestVector() {
    // общие состояния + доступ + const
    MyVector<int> v;
    ASSERT(v.empty() && v.size() == 0 && v.begin() == v.end());

    v.push_back(10); v.push_back(20); v.push_back(30);
    ASSERT_EQUAL(v.front(), 10); ASSERT_EQUAL(v.back(), 30);
    ASSERT_EQUAL(v.at(1), 20);
    v[0] = 1; v.at(2) = 3; v.front() = 7; v.back() = 9;
    ASSERT_EQUAL(Snap(v), (vector<int>{7, 20, 9}));

    const MyVector<int>& cv = v;
    ASSERT_EQUAL(cv[0], 7); ASSERT_EQUAL(cv.at(1), 20);
    ASSERT_EQUAL(cv.front(), 7); ASSERT_EQUAL(cv.back(), 9);

    // ошибки + неизменность
    auto s = Snap(v); size_t n = v.size();
    OutOfRange([&]{ v.at(v.size()); }, "at(size)");
    OutOfRange([&]{ v.at((size_t)-1); }, "at(-1)");
    OutOfRange([&]{ v.insert(4, 0); }, "insert pos>size");
    OutOfRange([&]{ v.erase(v.size()); }, "erase pos==size");
    ASSERT_EQUAL(v.size(), n); ASSERT_EQUAL(Snap(v), s);
    MyVector<int> e;
    OutOfRange([&]{ e.pop_back(); }, "pop_back empty");
    OutOfRange([&]{ e.front(); }, "front empty");
    OutOfRange([&]{ e.back(); }, "back empty");

    // рост + reserve + resize
    MyVector<int> g;
    size_t cap0 = g.capacity();
    g.reserve(cap0 + 50);
    ASSERT(g.capacity() >= cap0 + 50);
    int* p = g.begin();
    g.reserve(0); g.reserve(g.capacity());
    ASSERT(g.begin() == p); // reserve при n<=cap не меняет адрес

    for (int i = 0; i < 100; ++i) g.push_back(i);
    for (int i = 0; i < 100; ++i) ASSERT_EQUAL(g[i], i);
    g.resize(3);   ASSERT_EQUAL(Snap(g), (vector<int>{0, 1, 2}));
    g.resize(5);   ASSERT_EQUAL(Snap(g), (vector<int>{0, 1, 2, 0, 0}));
    g.resize(7, 9);ASSERT_EQUAL(Snap(g), (vector<int>{0, 1, 2, 0, 0, 9, 9}));
    size_t big_cap = g.capacity();
    g.resize(2);
    ASSERT_EQUAL(g.capacity(), big_cap); // не уменьшает cap

    // insert / erase
    MyVector<int> t;
    t.insert(0, 1); // pos == size == 0
    t.insert(0, 0); t.insert(t.size(), 2); t.insert(1, 5);
    ASSERT_EQUAL(Snap(t), (vector<int>{0, 5, 1, 2}));
    t.erase(0); t.erase(1); t.erase(t.size() - 1);
    ASSERT_EQUAL(Snap(t), (vector<int>{5}));

    // ссылки на свои элементы
    MyVector<int> r; r.push_back(11); r.push_back(22);
    r.push_back(r[0]); r.insert(0, r[1]); r.resize(5, r[0]);
    ASSERT_EQUAL(r[0], 22); ASSERT_EQUAL(r[1], 11); ASSERT_EQUAL(r[2], 22);
    ASSERT_EQUAL(r[4], 22);

    // clear + повторное заполнение
    r.clear();
    ASSERT(r.empty() && r.capacity() >= 5);
    r.clear(); // повторный
    r.push_back(1);
    ASSERT_EQUAL(r.size(), 1u);

    // обход + алгоритмы
    MyVector<int> a{};
    a.push_back(3); a.push_back(1); a.push_back(3);
    for (auto& x : a) x *= 2;
    ASSERT_EQUAL(Snap(a), (vector<int>{6, 2, 6}));
    const MyVector<int>& ca = a;
    ASSERT(std::find(ca.begin(), ca.end(), 2) != ca.end());
    ASSERT(std::find(ca.begin(), ca.end(), 9) == ca.end());
    ASSERT_EQUAL(std::count(ca.begin(), ca.end(), 6), 2);
    std::reverse(a.begin(), a.end());
    ASSERT_EQUAL(Snap(a), (vector<int>{6, 2, 6}));
}

void TestVectorCopy() {
    MyVector<int> src; src.push_back(1); src.push_back(2); src.push_back(3);

    MyVector<int> c(src);
    src[0] = 100;
    ASSERT_EQUAL(c[0], 1); // независимая копия

    MyVector<int> asn;
    asn = src;
    ASSERT_EQUAL(Snap(asn), (vector<int>{100, 2, 3}));
    src.push_back(4);
    ASSERT_EQUAL(asn.size(), 3u);

    asn = asn; // самоприсваивание
    ASSERT_EQUAL(Snap(asn), (vector<int>{100, 2, 3}));

    MyVector<int> empty;
    MyVector<int> ce(empty); ASSERT(ce.empty());
    MyVector<int> ae; ae = empty; ASSERT(ae.empty());
    ae = asn; ASSERT_EQUAL(Snap(ae), (vector<int>{100, 2, 3}));
    ae = empty; ASSERT(ae.empty());
}

// MyDeque 

void TestDeque() {
    MyDeque<int> d;
    ASSERT(d.empty() && d.size() == 0);
    OutOfRange([&]{ d.front(); }, "front empty");
    OutOfRange([&]{ d.back(); }, "back empty");
    OutOfRange([&]{ d.pop_front(); }, "pop_front empty");
    OutOfRange([&]{ d.pop_back(); }, "pop_back empty");
    OutOfRange([&]{ d.at(0); }, "at empty");

    // два конца: 4 сочетания
    d.push_back(2); d.push_back(3);
    d.push_front(1); d.push_front(0);
    ASSERT_EQUAL(Snap(d), (vector<int>{0, 1, 2, 3}));
    ASSERT_EQUAL(d.front(), 0); ASSERT_EQUAL(d.back(), 3);
    ASSERT_EQUAL(d.at(1), 1);

    d[0] = 10; d.at(3) = 30; d.front() = 11; d.back() = 31;
    ASSERT_EQUAL(Snap(d), (vector<int>{11, 1, 2, 31}));
    const MyDeque<int>& cd = d;
    ASSERT_EQUAL(cd[0], 11); ASSERT_EQUAL(cd.at(2), 2);
    ASSERT_EQUAL(cd.front(), 11); ASSERT_EQUAL(cd.back(), 31);

    OutOfRange([&]{ d.at(d.size()); }, "deque at(size)");
    OutOfRange([&]{ d.at((size_t)-1); }, "deque at(-1)");

    // удаление единственного + исчерпание
    MyDeque<int> s; s.push_back(5);
    s.pop_back(); ASSERT(s.empty());
    s.push_front(6);
    s.pop_front(); ASSERT(s.empty());

    // чередование: заполнение с одного конца, удаление с другого
    MyDeque<int> alt;
    for (int i = 0; i < 10; ++i) alt.push_back(i); // [0..9]
    for (int i = 0; i < 5; ++i) alt.pop_front(); // [5..9]
    ASSERT_EQUAL(Snap(alt), (vector<int>{5, 6, 7, 8, 9}));
    for (int i = 0; i < 5; ++i) alt.push_front(-i); // [-4..-1,5..9]
    for (int i = 0; i < 3; ++i) alt.pop_back();
    ASSERT_EQUAL(Snap(alt), (vector<int>{-4, -3, -2, -1, 0, 5, 6}));

    // смешанные + многократная смена направления
    MyDeque<int> m;
    m.push_back(1); m.push_front(0); m.push_back(2); m.push_front(-1);
    ASSERT_EQUAL(Snap(m), (vector<int>{-1, 0, 1, 2}));
    m.pop_front(); m.pop_back();
    ASSERT_EQUAL(Snap(m), (vector<int>{0, 1}));

    // clear + повторное заполнение
    m.clear(); ASSERT(m.empty());
    m.clear(); ASSERT(m.empty());
    m.push_back(7);
    ASSERT_EQUAL(Snap(m), (vector<int>{7}));

    // ссылки на свои элементы
    MyDeque<int> r;
    r.push_back(1); r.push_front(r.back());
    r.push_back(r.front());
    ASSERT_EQUAL(Snap(r), (vector<int>{1, 1, 1}));
}

void TestDequeCopy() {
    MyDeque<int> src;
    src.push_back(2); src.push_back(3); src.push_front(1); src.push_front(0);

    MyDeque<int> c(src);
    src[0] = 100;
    ASSERT_EQUAL(c[0], 0);

    MyDeque<int> asn;
    asn = src;
    ASSERT_EQUAL(Snap(asn), (vector<int>{100, 1, 2, 3}));
    src.push_back(4);
    ASSERT_EQUAL(asn.size(), 4u);

    asn = asn; // самоприсваивание
    ASSERT_EQUAL(Snap(asn), (vector<int>{100, 1, 2, 3}));

    MyDeque<int> empty, ce(empty), ae;
    ASSERT(ce.empty());
    ae = empty; ASSERT(ae.empty());
    ae = asn;  ASSERT_EQUAL(Snap(ae), (vector<int>{100, 1, 2, 3}));
    ae = empty; ASSERT(ae.empty());
}

// Шаблонные типы 

void TestTypesReal() {
    // vector<string>
    MyVector<string> vs;
    vs.push_back("a"); vs.push_back("b"); vs.push_back("c");
    vs.insert(1, "x"); vs[0] = "A"; vs.erase(2);
    ASSERT_EQUAL(Snap(vs), (vector<string>{"A", "x", "c"}));
    ASSERT(std::find(vs.begin(), vs.end(), string("x")) != vs.end());
    ASSERT(std::find(vs.begin(), vs.end(), string("z")) == vs.end());
    MyVector<string> vs2 = vs; vs2.push_back("d");
    ASSERT_EQUAL(vs.size(), 3u); ASSERT_EQUAL(vs2.size(), 4u);

    // deque<string>
    MyDeque<string> ds;
    ds.push_back("b"); ds.push_front("a"); ds.push_back("c");
    ds.pop_front(); ds.push_front("A");
    ASSERT_EQUAL(Snap(ds), (vector<string>{"A", "b", "c"}));

    // Person
    MyVector<Person> vp;
    vp.push_back(Person("Ivan", 20, 4.5));
    vp.push_back(Person("Petr", 21, 4.8));
    vp[0].age = 22;
    vp.insert(1, Person("Anna", 19, 5.0));
    vp.erase(0);
    ASSERT_EQUAL(vp.front(), (Person("Anna", 19, 5.0)));
    ASSERT(std::find(vp.begin(), vp.end(), Person("Anna", 19, 5.0)) != vp.end());
    ASSERT(std::find(vp.begin(), vp.end(), Person("Ivan", 22, 4.5)) == vp.end());
    MyVector<Person> vp2 = vp; vp2[0].age = 30;
    ASSERT_EQUAL(vp[0].age, 19); ASSERT_EQUAL(vp2[0].age, 30);

    MyDeque<Person> dp;
    dp.push_back(Person("Ivan", 20, 4.5));
    dp.push_front(Person("Anna", 19, 5.0));
    dp[1].age = 21;
    ASSERT_EQUAL(dp.back(), (Person("Ivan", 21, 4.5)));
    MyDeque<Person> dp2 = dp;
    ASSERT_EQUAL(dp2.front(), (Person("Anna", 19, 5.0)));
}

// учёт освобождения 

void TestMemory() {
    int start = Tracked::alive;
    {
        MyVector<Tracked> v;
        v.push_back(Tracked(1)); v.push_back(Tracked(2));
        v.insert(1, Tracked(3)); v.resize(5, Tracked(4));
        MyVector<Tracked> c(v), a; a = v; a = a;
        v.clear(); v.push_back(Tracked(5));

        MyDeque<Tracked> d;
        d.push_back(Tracked(10)); d.push_front(Tracked(20));
        d.push_back(d.front());
        MyDeque<Tracked> dc(d), da; da = d;
        d.clear(); d.push_back(Tracked(30));
    }
    ASSERT_EQUAL(Tracked::alive, start);
}

// случайные тесты 

template <typename Container, typename Ref, typename Apply>
void RunRandom(int seed, Apply apply) {
    mt19937 gen(seed);
    Container c; Ref r;
    uniform_int_distribution<int> vd(-1000, 1000);

    for (int step = 0; step < 10000; ++step) {
        apply(gen, vd, c, r);
        // сверка
        if (c.size() != r.size()) {
            throw runtime_error("seed=" + to_string(seed) +
                " step=" + to_string(step) + " size mismatch");
        }
        for (size_t i = 0; i < r.size(); ++i) {
            if (!(c[i] == r[i])) {
                throw runtime_error("seed=" + to_string(seed) +
                    " step=" + to_string(step) + " diff at " + to_string(i));
            }
        }
        if (!r.empty()) {
            if (!(c.front() == r.front()) || !(c.back() == r.back()))
                throw runtime_error("seed=" + to_string(seed) +
                    " step=" + to_string(step) + " front/back mismatch");
        }
    }
}

void TestRandomVector() {
    for (int seed : {42, 12345, 2026}) {
        RunRandom<MyVector<int>, vector<int>>(seed,
        [](mt19937& g, uniform_int_distribution<int>& vd,
           MyVector<int>& v, vector<int>& r) {
            int op = uniform_int_distribution<int>(0, 9)(g);
            if (op == 0) { if (v.size() < 200) { int x = vd(g); v.push_back(x); r.push_back(x); } }
            else if (op == 1) { if (!v.empty()) { v.pop_back(); r.pop_back(); } }
            else if (op == 2) { if (!v.empty()) { size_t i = uniform_int_distribution<size_t>(0, v.size()-1)(g);
                                                   int x = vd(g); v[i] = x; r[i] = x; } }
            else if (op == 3) { v.clear(); r.clear(); }
            else if (op == 4) { if (!v.empty()) { size_t i = uniform_int_distribution<size_t>(0, v.size()-1)(g);
                                                   volatile int x = v[i]; (void)x; } }
            else if (op == 5) { size_t n = uniform_int_distribution<size_t>(0, 300)(g); v.reserve(n); r.reserve(n); }
            else if (op == 6) { size_t n = uniform_int_distribution<size_t>(0, 200)(g);
                                int x = vd(g); v.resize(n, x); r.resize(n, x); }
            else if (op == 7) { if (v.size() < 200) { size_t p = uniform_int_distribution<size_t>(0, v.size())(g);
                                                     int x = vd(g); v.insert(p, x); r.insert(r.begin()+p, x); } }
            else if (op == 8) { if (!v.empty()) { size_t p = uniform_int_distribution<size_t>(0, v.size()-1)(g);
                                                  v.erase(p); r.erase(r.begin()+p); } }
            else { if (!v.empty()) { volatile int f = v.front(), b = v.back(); (void)f; (void)b; } }
        });
    }
}

void TestRandomDeque() {
    for (int seed : {42, 12345, 2026}) {
        RunRandom<MyDeque<int>, deque<int>>(seed,
        [](mt19937& g, uniform_int_distribution<int>& vd,
           MyDeque<int>& d, deque<int>& r) {
            int op = uniform_int_distribution<int>(0, 7)(g);
            if (op == 0) { if (d.size() < 200) { int x = vd(g); d.push_back(x); r.push_back(x); } }
            else if (op == 1) { if (d.size() < 200) { int x = vd(g); d.push_front(x); r.push_front(x); } }
            else if (op == 2) { if (!d.empty()) { d.pop_back(); r.pop_back(); } }
            else if (op == 3) { if (!d.empty()) { d.pop_front(); r.pop_front(); } }
            else if (op == 4) { if (!d.empty()) { size_t i = uniform_int_distribution<size_t>(0, d.size()-1)(g);
                                                   int x = vd(g); d[i] = x; r[i] = x; } }
            else if (op == 5) { d.clear(); r.clear(); }
            else if (op == 6) { if (!d.empty()) { size_t i = uniform_int_distribution<size_t>(0, d.size()-1)(g);
                                                   volatile int x = d[i]; (void)x; } }
            else { if (!d.empty()) { volatile int f = d.front(), b = d.back(); (void)f; (void)b; } }
        });
    }
}

// main 

int main() {
    TestRunner tr;
    RUN_TEST(tr, TestVector);
    RUN_TEST(tr, TestVectorCopy);
    RUN_TEST(tr, TestDeque);
    RUN_TEST(tr, TestDequeCopy);
    RUN_TEST(tr, TestTypesReal);
    RUN_TEST(tr, TestMemory);
    RUN_TEST(tr, TestRandomVector);
    RUN_TEST(tr, TestRandomDeque);
    return 0;
}