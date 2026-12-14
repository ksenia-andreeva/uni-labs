#pragma once

#include "catalogue.hpp"
#include "svg.hpp"
#include <string>
#include <utility>
#include <vector>

// ОТРИСОВКА КАРТЫ 

// вход - корды и маршруты
// выход - XML-файл

struct RenderSettings { // найстройки из JSON 
    double width = 0, height = 0, padding = 0;
    double line_width = 0, stop_radius = 0;
    int bus_label_font_size = 0;
    std::pair<double, double> bus_label_offset{0, 0};
    int stop_label_font_size = 0;
    std::pair<double, double> stop_label_offset{0, 0};
    Svg::Color underlayer_color;
    double underlayer_width = 0;
    std::vector<Svg::Color> color_palette;
    std::vector<std::string> layers;
};

class MapRenderer { // отрисовка карты 
public:
    explicit MapRenderer(RenderSettings settings);
    Svg::Document Render(const TransportCatalogue& catalogue) const;

private:
    RenderSettings settings_;

    class Projection { // градусы -> пиксели 
    public:
        Projection(double min_lat, double max_lat, double min_lon, double max_lon,
                   double width, double height, double padding);
        std::pair<double, double> operator()(double lat, double lon) const;

    private:
        double min_lon_, max_lat_, zoom_, padding_; // размах корд, мин из масштабов, заполнение
    };

    void DrawBusLines(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const;
    void DrawBusLabels(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const;
    void DrawStopPoints(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const;
    void DrawStopLabels(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const;
    
    // отрисовка текста подложка + лицевой слой
    void AddText(Svg::Document& doc, double x, double y, double dx, double dy, int font_size, 
                 const std::string& font_weight, Svg::Color color, const std::string& data) const;

    Svg::Color GetBusColor(const TransportCatalogue& catalogue, const std::string& bus_name) const; // цвет по индексу
};
