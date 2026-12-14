#include "routing.hpp"
#include <memory>

// САМА МАРШРУТИЗАЦИЯ (ЗАДАЧА -> МАТЕМАТИКА)

// вход - транспортный каталог TransportCatalogue, настройки маршрутизации RoutingSettings
// выход - транспортный маршрутизатор TransportRouter, по запросу находит маршрут между А и Б, возвращает RouteResult 


// конструктор инициализирует граф, заполняет массив вершин и запускает роутер
TransportRouter::TransportRouter(const TransportCatalogue& catalogue, RoutingSettings settings)
    : catalogue_(catalogue), settings_(settings), graph_(0) {
    
    vertex_to_stop_.resize(catalogue_.GetAllStops().size()); // инициализирует массив сопоставления вершин и остановок
    for (const Stop* stop : catalogue_.GetAllStops()) {
        vertex_to_stop_[stop->vertex_id] = stop;
    }
    BuildGraph();
    router_ = std::make_unique<Graph::Router<double>>(graph_); // создание маршрутизатора (сразу вычисляет кратчайшие пути алгоритмом Флойда-Уоршелла)
}

double TransportRouter::TravelMinutes(int meters) const { // расстояние в метрах -> время в минутах по ск автобуса
    return (meters / 1000.0) / settings_.bus_velocity * 60.0;
}

void TransportRouter::BuildGraph() { // построение ориентированного графа 
    size_t vertex_count = vertex_to_stop_.size();
    graph_ = Graph::DirectedWeightedGraph<double>(vertex_count);

    for (const Bus* bus : catalogue_.GetAllBuses()) { 
        for (const auto& flight : bus->flights) { // для каждого рейса рассматривать все возможные поездки без пересадок
            for (size_t i = 0; i < flight.size(); ++i) {
                int accumulated_distance = 0;
                for (size_t j = i + 1; j < flight.size(); ++j) {
                    accumulated_distance += catalogue_.GetDistance(flight[j - 1], flight[j]);
                    
                    double weight = settings_.bus_wait_time + TravelMinutes(accumulated_distance); // вес ребра в минутах
                    Graph::VertexId from = flight[i]->vertex_id; // добавление ребра в граф
                    Graph::VertexId to = flight[j]->vertex_id;
                    
                    Graph::EdgeId edge_id = graph_.AddEdge({from, to, weight}); 
                    edge_payloads_.push_back({bus->name, static_cast<int>(j - i)}); // сохранение номера авт и числа перегонов
                }
            }
        }
    }
}

// ищет кратчайший путь между двумя остановками и восстанавливает список действий
std::optional<RouteResult> TransportRouter::FindRoute(const Stop* from, const Stop* to) const {
    if (from == to && from != nullptr) { // если остановки совпадают и не nullptr
        return RouteResult{0.0, {}};}
    
    auto route_info = router_->BuildRoute(from->vertex_id, to->vertex_id); // поиск маршрута в готовом графе
    if (!route_info) {return std::nullopt;}

    RouteResult result;
    result.total_time = route_info->weight;

    for (size_t i = 0; i < route_info->edge_count; ++i) { // восстановление пути по ребрам
        Graph::EdgeId edge_id = router_->GetRouteEdge(route_info->id, i);
        const auto& edge = graph_.GetEdge(edge_id);
        const auto& payload = edge_payloads_[edge_id];
        
        const Stop* stop_from = vertex_to_stop_[edge.from]; // ожидание автобуса на остановке
        result.items.push_back({
            RouteItem::Type::Wait,
            stop_from->name,
            "",
            0,
            static_cast<double>(settings_.bus_wait_time)
        });

        result.items.push_back({ // поездка на автобусе
            RouteItem::Type::Bus,
            "",
            payload.bus_name,
            payload.span_count,
            edge.weight - settings_.bus_wait_time // вычит время ожидания, только время движения
        });
    }

    router_->ReleaseRoute(route_info->id); // освобожд памяти - маршрут больше не нужен
    
    return result;
}