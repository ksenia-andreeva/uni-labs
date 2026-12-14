#pragma once

#include "domain.hpp"
#include <string>
#include <unordered_map>
#include <vector>

// СПРАВОЧНИК

// вход - сырые данные из JSON 
// выход - объект TransportCatalogue транспортный каталог

class TransportCatalogue { // транспортный каталог
public:
    // чтение сырых данных, складывание со строками вместо ссылок
    void AddStop(std::string name, double lat, double lon, std::unordered_map<std::string, int> road_distances_by_name);
    void AddBus(std::string name, std::vector<std::string> stops, bool is_roundtrip);

    // сборка данных - разрешение ссылок, построение путей, посчет статистики
    void Finalize(); // вызов приватных методов сборки данных

    const Stop* FindStop(const std::string& name) const; // поиск остановки / автобуса по имени
    const Bus* FindBus (const std::string& name) const;

    // отсортированные по алфавиту списки для отрисовки карты и построения маршрутизатора
    const std::vector<const Stop*>& GetAllStops() const { return stops_sorted_; }
    const std::vector<const Bus*>&  GetAllBuses() const { return buses_sorted_; }

    // расстояние по дорогам между двумя остановками (сначала прямое, если нет - обратное, если нет - 0)
    int GetDistance(const Stop* from, const Stop* to) const; 

private: 
    void ResolveDistances(); // строковые имена соседей -> указатели на объекты, заполн distances в Stop
    void BuildFullRoutes(); // создание полного пути full_route, для двухстороннего маршрута - разворачивает список
    void BuildFlights(); // создание рейсов для маршрутизатора, двусторонний маршрут = два рейса
    void ComputeBusStats(); // сбор статистики: колво остановок, длина пути, геогр длину, извилистость
    void FillStopBuses(); // проход по автобусам, добавление их в списки остановок через которые проезжают, сортировка
    void AssignVertexIds(); // присвоение остановкам ид для работы с маршрутизатором
    void SortByName(); // заполнение и сорт stops_sorted_ и buses_sorted_ по алфавиту для рисовки карты

    std::unordered_map<std::string, Stop> stops_; // хэш-таблица всех остановок
    std::unordered_map<std::string, Bus> buses_; // хэш-таблица всех автобусов
    std::vector<const Stop*> stops_sorted_; // вектор указателей на остановки, отсортированный по имени
    std::vector<const Bus*> buses_sorted_; // вектор указателей на автобусы, отсортированный по номеру
};
