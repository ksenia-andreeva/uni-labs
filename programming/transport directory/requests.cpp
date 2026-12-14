#include "requests.hpp"

// ОБРАБОТЧИК ЗАПРОСОВ

// вход - JSON + ссылки на TransportCatalogue, TransportRouter, MapRenderer
// выход - готовый ответ JSON

json HandleBus(const TransportCatalogue& catalogue, const json& request) { // обработка запроса статистики по автобусу
    json result;
    result["request_id"] = request.at("id");
    
    const std::string name = request.at("name"); // имя 
    const Bus* bus = catalogue.FindBus(name); // он в каталоге 
    
    if (!bus) { // нет - явная ошибка 
        result["error_message"] = "not found";
        return result;
    }
    
    result["stop_count"] = bus->stop_count; // нашел - формирует ответ
    result["unique_stop_count"] = bus->unique_stop_count;
    result["route_length"] = bus->route_length;
    result["geo_length"] = bus->geo_length;
    result["curvature"] = bus->curvature;
    
    return result; // поля из структуры в в JSON
}

json HandleStop(const TransportCatalogue& catalogue, const json& request) { // спискок автобусов через остановку
    json result;
    result["request_id"] = request.at("id");
    
    const std::string name = request.at("name"); // имя остановки
    const Stop* stop = catalogue.FindStop(name);
    
    if (!stop) {
        result["error_message"] = "not found";
        return result;
    }
    
    std::vector<std::string> bus_names;
    for (const Bus* bus : stop->buses) {
        bus_names.push_back(bus->name);
    }
    
    result["buses"] = bus_names;
    return result;
}

json HandleRoute(const TransportCatalogue& catalogue, const TransportRouter& router, const json& request) {
    json result; // самый быстрый путь 
    result["request_id"] = request.at("id");
    
    const std::string from_name = request.at("from"); // имена
    const std::string to_name = request.at("to");
    
    const Stop* from = catalogue.FindStop(from_name);
    const Stop* to = catalogue.FindStop(to_name);
    
    if (!from || !to) {
        result["error_message"] = "not found";
        return result;
    }
    
    auto route_opt = router.FindRoute(from, to);
    if (!route_opt) { // пути нет - ошибка
        result["error_message"] = "not found";
        return result;
    }
    
    const auto& route = *route_opt;
    result["total_time"] = route.total_time;
    
    json items = json::array();
    for (const auto& item : route.items) {
        json j_item;
        if (item.type == RouteItem::Type::Wait) {
            j_item["type"] = "Wait";
            j_item["stop_name"] = item.stop_name;
            j_item["time"] = item.time;
        } else {
            j_item["type"] = "Bus";
            j_item["bus"] = item.bus_name;
            j_item["span_count"] = item.span_count;
            j_item["time"] = item.time;
        }
        items.push_back(j_item);
    }
    
    result["items"] = items;
    return result;
}

json HandleMap(const TransportCatalogue& catalogue, const MapRenderer& renderer, const json& request) {
    json result; // возвращает SVG карту строкой 
    result["request_id"] = request.at("id");
    
    Svg::Document doc = renderer.Render(catalogue);
    result["map"] = doc.ToString();
    
    return result; // кладет в JSON 
}