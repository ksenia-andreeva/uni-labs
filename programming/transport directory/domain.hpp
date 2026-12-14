#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

// ХРАНЕНИЕ ДАННЫХ

// вход - данные из JSON 
// выход - к готовым объектам можно обращаться и хранить в них

struct Bus; // forward declaration тк Stop и Bus взаимозависимы

struct Stop {
    std::string name; // имя остановки 
    double latitude  = 0.0; // широта
    double longitude = 0.0; // долгота

    std::unordered_map<std::string, int> road_distances_by_name; // из JSON: имя соседа - расстояние до него
    // типа гипотетическое тк остановка еще может быть не создана

    // Заполняется в TransportCatalogue::Finalize():
    std::unordered_map<const Stop*, int> distances; // указатели на сосед-расстояние (когда все остановки созданы)
    std::vector<const Bus*> buses; // список проезжающих через остановку автобусов (сорт по имени)
    std::size_t vertex_id = 0; // номер остановки в графе маршрутизатора 
};

struct Bus {
    std::string name; // имя автобуса
    std::vector<std::string> stop_names; // список остановок на которых останавливается
    bool is_roundtrip = false; // круговая поездка (цикл), в противном случае - возвращение в обратном порядке

    // Заполняется в Finalize():
    //   is_roundtrip=false: A -> B -> C -> B -> A
    //   is_roundtrip=true : A -> B -> C -> A
    std::vector<const Stop*> full_route; // полный путь автобуса (для статистики)

    // Рейсы «на чём можно ехать без выхода» для роутера:
    //   is_roundtrip=false: [A,B,C] и [C,B,A]
    //   is_roundtrip=true : [A,B,C,A]
    std::vector<std::vector<const Stop*>> flights; // рейсы автобуса (для роутера)

    // Предвычисленная статистика (заполняется ComputeBusStats в Finalize()):
    int stop_count = 0; // колво остановок
    int unique_stop_count = 0; // колво уникальных перестановок
    int route_length = 0; // длина маршрута
    double geo_length = 0.0; // географическая длина
    double curvature = 0.0; // длина дороги с извивами
};