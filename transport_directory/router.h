#pragma once 

#include "graph.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iterator>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

// ПОИСК КРАТЧАЙШЕГО ПУТИ 

// вход - ссылка на готовый граф, ид двух вершин между которыми ищут путь 
// выход - общая продлжительность пути в минутах, колво ребер в пути, ид ребер пути 

namespace Graph { // алгоритм Флойда-Уоршелла

  template <typename Weight>
  class Router { // класс маршрутизатора
  private:
    using Graph = DirectedWeightedGraph<Weight>; // использовать граф

  public:
    Router(const Graph& graph); // конструктор сразу выполняет предварительные вычисления

    using RouteId = uint64_t; // идентификатор построенного маршрута

    struct RouteInfo { 
      RouteId id; // ид маршрута
      Weight weight; // сум вес кратчайшего пути
      size_t edge_count; // колво ребер в маршруте
    };

    std::optional<RouteInfo> BuildRoute(VertexId from, VertexId to) const; // строит маршрут от фром до ту по матрице
    EdgeId GetRouteEdge(RouteId route_id, size_t edge_idx) const; // возврат ид ребра по ид маршрута и ид в маршруте
    void ReleaseRoute(RouteId route_id); // удаляет сохраненный расширенный маршрут из expanded_routes_cache_

  private:
    const Graph& graph_; // ссылка на граф

    struct RouteInternalData { // описывает путь между парой вершин
      Weight weight; // вес пути
      std::optional<EdgeId> prev_edge; // последнее ребро на пути 
    };
    using RoutesInternalData = std::vector<std::vector<std::optional<RouteInternalData>>>; // матрица путей

    using ExpandedRoute = std::vector<EdgeId>; // вектор ребер конкретного построенного маршрута
    mutable RouteId next_route_id_ = 0; // счетчик ид маршрутов
    mutable std::unordered_map<RouteId, ExpandedRoute> expanded_routes_cache_; // кэш восстановленных маршрутов

    void InitializeRoutesInternalData(const Graph& graph) { // заполнение начальной матрицы мин путями
      const size_t vertex_count = graph.GetVertexCount();
      for (VertexId vertex = 0; vertex < vertex_count; ++vertex) {
        routes_internal_data_[vertex][vertex] = RouteInternalData{0, std::nullopt};
        for (const EdgeId edge_id : graph.GetIncidentEdges(vertex)) {
          const auto& edge = graph.GetEdge(edge_id);
          assert(edge.weight >= 0);
          auto& route_internal_data = routes_internal_data_[vertex][edge.to];
          if (!route_internal_data || route_internal_data->weight > edge.weight) {
            route_internal_data = RouteInternalData{edge.weight, edge_id};
          }
        }
      }
    }

    void RelaxRoute(VertexId vertex_from, VertexId vertex_to, const RouteInternalData& 
          route_from, const RouteInternalData& route_to) { // попытка улучшить путь через известные пути
      auto& route_relaxing = routes_internal_data_[vertex_from][vertex_to];
      const Weight candidate_weight = route_from.weight + route_to.weight;
      if (!route_relaxing || candidate_weight < route_relaxing->weight) {
        route_relaxing = {
            candidate_weight,
            route_to.prev_edge
                ? route_to.prev_edge
                : route_from.prev_edge
        };
      }
    }

    void RelaxRoutesInternalDataThroughVertex(size_t vertex_count, VertexId vertex_through) { // шаг Флойда–Уоршелла
      for (VertexId vertex_from = 0; vertex_from < vertex_count; ++vertex_from) {
        if (const auto& route_from = routes_internal_data_[vertex_from][vertex_through]) {
          for (VertexId vertex_to = 0; vertex_to < vertex_count; ++vertex_to) {
            if (const auto& route_to = routes_internal_data_[vertex_through][vertex_to]) {
              RelaxRoute(vertex_from, vertex_to, *route_from, *route_to);
            }
          }
        }
      }
    }

    RoutesInternalData routes_internal_data_; // матрица кратчайших путей
  };


  template <typename Weight>
  Router<Weight>::Router(const Graph& graph) // конструктор
      : graph_(graph), routes_internal_data_(graph.GetVertexCount(), std::vector<std::optional<RouteInternalData>>(graph.GetVertexCount()))
  {
    InitializeRoutesInternalData(graph);

    const size_t vertex_count = graph.GetVertexCount();
    for (VertexId vertex_through = 0; vertex_through < vertex_count; ++vertex_through) {
      RelaxRoutesInternalDataThroughVertex(vertex_count, vertex_through);
    }
  }

  template <typename Weight>
  std::optional<typename Router<Weight>::RouteInfo> Router<Weight>::BuildRoute(VertexId from, VertexId to) const {
    const auto& route_internal_data = routes_internal_data_[from][to]; // строит маршрут от фром до ту по матрице
    if (!route_internal_data) {
      return std::nullopt;
    }
    const Weight weight = route_internal_data->weight;
    std::vector<EdgeId> edges;
    for (std::optional<EdgeId> edge_id = route_internal_data->prev_edge;
         edge_id;
         edge_id = routes_internal_data_[from][graph_.GetEdge(*edge_id).from]->prev_edge) {
      edges.push_back(*edge_id);
    }
    std::reverse(std::begin(edges), std::end(edges));

    const RouteId route_id = next_route_id_++;
    const size_t route_edge_count = edges.size();
    expanded_routes_cache_[route_id] = std::move(edges);
    return RouteInfo{route_id, weight, route_edge_count};
  }

  template <typename Weight>
  EdgeId Router<Weight>::GetRouteEdge(RouteId route_id, size_t edge_idx) const { // возврат ид ребра по ид маршрута и ид в маршруте
    return expanded_routes_cache_.at(route_id)[edge_idx];
  }

  template <typename Weight>
  void Router<Weight>::ReleaseRoute(RouteId route_id) { // удаляет сохраненный расширенный маршрут из expanded_routes_cache_
    expanded_routes_cache_.erase(route_id);
  }

}
