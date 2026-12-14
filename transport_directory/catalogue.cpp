#include "catalogue.hpp"
#include "geo.hpp"
#include <algorithm>
#include <set>


// СПРАВОЧНИК

// вход - сырые данные из JSON 
// выход - объект TransportCatalogue транспортный каталог

// чтение сырых данных остановок, складывание со строками вместо ссылок
void TransportCatalogue::AddStop(std::string name, double lat, double lon, std::unordered_map<std::string, int> road_distances_by_name) {
    Stop stop;
    stop.name = std::move(name);
    stop.latitude = lat;
    stop.longitude = lon;
    stop.road_distances_by_name = std::move(road_distances_by_name);
    stops_.emplace(stop.name, std::move(stop));
}

// чтение сырых данных автобусов, складывание со строками вместо ссылок
void TransportCatalogue::AddBus(std::string name, std::vector<std::string> stops, bool is_roundtrip) {
    Bus bus;
    bus.name = std::move(name);
    bus.stop_names = std::move(stops);
    bus.is_roundtrip = is_roundtrip;
    buses_.emplace(bus.name, std::move(bus));
}

const Stop* TransportCatalogue::FindStop(const std::string& name) const { // поиск остановки по имени
    auto it = stops_.find(name);
    return it == stops_.end() ? nullptr : &it->second;
}

const Bus* TransportCatalogue::FindBus(const std::string& name) const { // поиск автобуса по имени
    auto it = buses_.find(name);
    return it == buses_.end() ? nullptr : &it->second;
}

// расстояние по дорогам между двумя остановками (сначала прямое, если нет - обратное, если нет - 0)
int TransportCatalogue::GetDistance(const Stop* from, const Stop* to) const {
    auto it = from->distances.find(to);
    if (it != from->distances.end()) return it->second;
    it = to->distances.find(from);
    if (it != to->distances.end()) return it->second;
    return 0; 
}

void TransportCatalogue::Finalize() { // сборка данных - разрешение ссылок, построение путей, посчет статистики
    ResolveDistances(); 
    BuildFullRoutes();
    BuildFlights();
    ComputeBusStats();
    FillStopBuses();
    AssignVertexIds();
    SortByName();
}

void TransportCatalogue::ResolveDistances() { // строковые имена соседей -> указатели на объекты, заполн distances в Stop
    for (auto& [name, stop] : stops_) {
        for (const auto& [neighbor_name, dist] : stop.road_distances_by_name) {
            const Stop* neighbor = FindStop(neighbor_name);
            if (neighbor) {
                stop.distances[neighbor] = dist;}
        }
    }
}

void TransportCatalogue::BuildFullRoutes() { // создание полного пути full_route, для двухстороннего маршрута - разворачивает список
    for (auto& [name, bus] : buses_) {
        bus.full_route.clear();
        for (const auto& stop_name : bus.stop_names) {
            bus.full_route.push_back(FindStop(stop_name));
        }
        if (!bus.is_roundtrip) { // для двустороннего пути
            for (int i = static_cast<int>(bus.stop_names.size()) - 2; i >= 0; --i) {
                bus.full_route.push_back(FindStop(bus.stop_names[i]));
            }
        }
    }
}

void TransportCatalogue::BuildFlights() { // создание рейсов для маршрутизатора, двусторонний маршрут = два рейса
    for (auto& [name, bus] : buses_) {
        bus.flights.clear();
        
        std::vector<const Stop*> forward_flight; // один рейс туда или кольцо
        for (const auto& stop_name : bus.stop_names) {
            forward_flight.push_back(FindStop(stop_name));
        }
        bus.flights.push_back(forward_flight);
        
        if (!bus.is_roundtrip) { // маршрут не кольцевой + рейс обратно
            std::vector<const Stop*> backward_flight(forward_flight.rbegin(), forward_flight.rend());
            bus.flights.push_back(backward_flight);
        }
    }
}

void TransportCatalogue::ComputeBusStats() { // сбор статистики
    for (auto& [name, bus] : buses_) { // проход по автобусам 
        bus.stop_count = static_cast<int>(bus.full_route.size());
        
        std::set<const Stop*> unique_stops(bus.full_route.begin(), bus.full_route.end());
        bus.unique_stop_count = static_cast<int>(unique_stops.size());
        
        bus.route_length = 0;
        bus.geo_length = 0.0;
        
        for (size_t i = 1; i < bus.full_route.size(); ++i) { // расстояние между А и Б
            const Stop* from = bus.full_route[i - 1];
            const Stop* to = bus.full_route[i];
            
            bus.route_length += GetDistance(from, to);
            bus.geo_length += geo::Distance(from->latitude, from->longitude, to->latitude, to->longitude);
        }
        
        if (bus.geo_length > 0.0) { // извилистость 
            bus.curvature = bus.route_length / bus.geo_length;
        } else {
            bus.curvature = 0.0;
        }
    }
}

void TransportCatalogue::FillStopBuses() { // привязка автобусов к остановкам
    for (auto& [name, stop] : stops_) { // очистка на случай повторного Finalize
        stop.buses.clear();
    }
    
    for (const auto& [name, bus] : buses_) { // сборка уникальных остановок в список
        std::set<const Stop*> unique_stops(bus.full_route.begin(), bus.full_route.end());
        for (const Stop* stop : unique_stops) { 
            auto& mutable_stop = stops_.at(stop->name);
            mutable_stop.buses.push_back(&bus);
        }
    }
}

void TransportCatalogue::AssignVertexIds() { // присвоение остановкам ид для работы с маршрутизатором
    size_t id = 0;
    for (auto& [name, stop] : stops_) {
        stop.vertex_id = id++;
    }
}

void TransportCatalogue::SortByName() { // заполнение и сорт stops_sorted_ и buses_sorted_ по алфавиту для рисовки карты
    stops_sorted_.clear();
    for (const auto& [name, stop] : stops_) {
        stops_sorted_.push_back(&stop);
    }
    std::sort(stops_sorted_.begin(), stops_sorted_.end(), [](const Stop* a, const Stop* b) { return a->name < b->name; });

    buses_sorted_.clear();
    for (const auto& [name, bus] : buses_) {
        buses_sorted_.push_back(&bus);
    }
    std::sort(buses_sorted_.begin(), buses_sorted_.end(), [](const Bus* a, const Bus* b) { return a->name < b->name; });

    for (auto& [name, stop] : stops_) { // сорт списков автобусов внутри остановок
        std::sort(stop.buses.begin(), stop.buses.end(), 
                  [](const Bus* a, const Bus* b) { return a->name < b->name; });
    }
}