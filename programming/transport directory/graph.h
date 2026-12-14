#pragma once 

#include <cstdlib>
#include <deque>
#include <vector>

// КАРТА ДОРОГ В ГРАФЕ

// вход - колво вершин (для создания), ребра-пути (при добавлении)
// выход - ид ребер, возможность запросить ребро по ид, узнать все ребра выходящие из вершины 

template <typename It>
class Range { // обертка над парой итераторов begin/end
public:
  using ValueType = typename std::iterator_traits<It>::value_type; // тип значения

  Range(It begin, It end) : begin_(begin), end_(end) {} // сохранение итераторов
  It begin() const { return begin_; } // возврат начального итератора
  It end() const { return end_; } // возврат конечного

private:
  It begin_; // хранит нач и конец итераторы
  It end_;
};

namespace Graph { // пространство имен Граф (карта города)

  using VertexId = size_t; // вершины как целые числа без знака
  using EdgeId = size_t; // ребра

  template <typename Weight>
  struct Edge { // ориентированное ребро
    VertexId from; // откуда едет
    VertexId to; // куда едет
    Weight weight; // время которое занимает
  };

  template <typename Weight>
  class DirectedWeightedGraph { // класс ориентированного взвешенного графа 
  private:
    using IncidenceList = std::vector<EdgeId>; // список ид ребер выходящих из одной вершины
    using IncidentEdgesRange = Range<typename IncidenceList::const_iterator>;

  public:
    DirectedWeightedGraph(size_t vertex_count); // создание графа с верщинами но без ребер
    EdgeId AddEdge(const Edge<Weight>& edge); // добавление ребра 

    size_t GetVertexCount() const; // возвращение числа вершин
    size_t GetEdgeCount() const; // возвращает число ребер
    const Edge<Weight>& GetEdge(EdgeId edge_id) const; // возврат ребра по ид (ссылка)
    IncidentEdgesRange GetIncidentEdges(VertexId vertex) const; // возврат диапазона ид исходящих из ребер

  private:
    std::vector<Edge<Weight>> edges_; // все ребра графа, ид - индекс в векторе
    std::vector<IncidenceList> incidence_lists_; // для каждой вершины список ид исходящих ребер
  };


  template <typename Weight>
  DirectedWeightedGraph<Weight>::DirectedWeightedGraph(size_t vertex_count) : incidence_lists_(vertex_count) {}

  template <typename Weight>
  EdgeId DirectedWeightedGraph<Weight>::AddEdge(const Edge<Weight>& edge) { // добавление ребра
    edges_.push_back(edge);
    const EdgeId id = edges_.size() - 1;
    incidence_lists_[edge.from].push_back(id);
    return id;
  }

  template <typename Weight>
  size_t DirectedWeightedGraph<Weight>::GetVertexCount() const { // возвращение числа вершин
    return incidence_lists_.size();
  }

  template <typename Weight>
  size_t DirectedWeightedGraph<Weight>::GetEdgeCount() const { // возвращает число ребер
    return edges_.size();
  }

  template <typename Weight>
  const Edge<Weight>& DirectedWeightedGraph<Weight>::GetEdge(EdgeId edge_id) const { // возврат ребра по ид (ссылка)
    return edges_[edge_id];
  }

  template <typename Weight>
  typename DirectedWeightedGraph<Weight>::IncidentEdgesRange
  DirectedWeightedGraph<Weight>::GetIncidentEdges(VertexId vertex) const { // возврат диапазона ид исходящих из ребер
    const auto& edges = incidence_lists_[vertex];
    return {std::begin(edges), std::end(edges)};
  }
}
