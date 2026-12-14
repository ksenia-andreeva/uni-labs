#pragma once

#include "catalogue.hpp"
#include "graph.h"
#include "router.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

// САМА МАРШРУТИЗАЦИЯ (ЗАДАЧА -> МАТЕМАТИКА)

// вход - транспортный каталог TransportCatalogue, настройки маршрутизации RoutingSettings
// выход - транспортный маршрутизатор TransportRouter, по запросу находит маршрут между А и Б, возвращает RouteResult 

struct RoutingSettings { 
    int bus_wait_time = 0; // минуты время ожидания
    double bus_velocity = 0.0; // км/ч скорость автобуса
};

struct RouteItem { // одно дейсвтие пассажира 
    enum class Type { Wait, Bus } type; 
    std::string stop_name; // для Wait имя остановки
    std::string bus_name; // для Bus номер автобуса 
    int span_count = 0; // для Bus число перегонов
    double time = 0.0; // для Wait (ожидание), для Bus (время в пути)
};

struct RouteResult { // итог поиска
    double total_time = 0.0; // общее время
    std::vector<RouteItem> items; // список действий
};

class TransportRouter { // 
public:
    // конструктор инициализирует граф, заполняет массив вершин и запускает роутер
    TransportRouter(const TransportCatalogue& catalogue, RoutingSettings settings);
    // ищет кратчайший путь между двумя остановками и восстанавливает список действий
    std::optional<RouteResult> FindRoute(const Stop* from, const Stop* to) const;

private:
    struct EdgePayload { 
        std::string bus_name; // номер автобуса
        int span_count = 0; // число перегонов
    };

    void BuildGraph(); // построение ориентированного графа 
    double TravelMinutes(int meters) const; // расстояние в метрах -> время в минутах по ск автобуса

    const TransportCatalogue& catalogue_;
    RoutingSettings settings_;

    Graph::DirectedWeightedGraph<double> graph_;
    std::unique_ptr<Graph::Router<double>> router_;

    std::vector<EdgePayload> edge_payloads_; // по EdgeId
    std::vector<const Stop*> vertex_to_stop_; // по VertexId
};
