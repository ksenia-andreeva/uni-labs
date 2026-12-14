#pragma once

#include <string>
#include <vector>
#include "catalogue.hpp"
#include "routing.hpp"
#include "map_renderer.hpp" 
#include "json.hpp"

using json = nlohmann::json;

// ОБРАБОТЧИК ЗАПРОСОВ

// вход - JSON + ссылки на TransportCatalogue, TransportRouter, MapRenderer
// выход - готовый ответ JSON

json HandleBus  (const TransportCatalogue& catalogue, const json& request);
json HandleStop (const TransportCatalogue& catalogue, const json& request);
json HandleRoute(const TransportCatalogue& catalogue, const TransportRouter& router, const json& request);
json HandleMap  (const TransportCatalogue& catalogue, const MapRenderer& renderer, const json& request);