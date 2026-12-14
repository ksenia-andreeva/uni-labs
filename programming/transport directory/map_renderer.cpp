#include "map_renderer.hpp"
#include <algorithm>
#include <numeric>

// ОТРИСОВКА КАРТЫ 

// вход - корды и маршруты
// выход - XML-файл

MapRenderer::MapRenderer(RenderSettings settings) : settings_(std::move(settings)) {}

MapRenderer::Projection::Projection(double min_lat, double max_lat, double min_lon, double max_lon,
                                    double width, double height, double padding)
    : min_lon_(min_lon), max_lat_(max_lat), padding_(padding) {
    
    double d_lon = max_lon - min_lon; // дельта размах корд
    double d_lat = max_lat - min_lat;
    
    double kx = (d_lon > 0) ? (width - 2 * padding) / d_lon : -1.0; // масштаб по осям
    double ky = (d_lat > 0) ? (height - 2 * padding) / d_lat : -1.0; // доступное место/размах

    if (kx == -1.0 && ky == -1.0) { // выбор минимального масштаба 
        zoom_ = 0.0;
    } else if (kx == -1.0) { // чтобы без искажений влезало на холст
        zoom_ = ky;
    } else if (ky == -1.0) {
        zoom_ = kx;
    } else {
        zoom_ = std::min(kx, ky);
    }
}

std::pair<double, double> MapRenderer::Projection::operator()(double lat, double lon) const {
    double x = padding_ + (lon - min_lon_) * zoom_; // сдвиг отступа, умнож на масштаб 
    double y = padding_ + (max_lat_ - lat) * zoom_; // вычит - переворот оси для Севера наверху
    return {x, y};
}

Svg::Document MapRenderer::Render(const TransportCatalogue& catalogue) const {
    Svg::Document doc(settings_.width, settings_.height); // создание пустого документа
    if (catalogue.GetAllStops().empty()) { // остановок нет - пустой документ
        return doc;}

    double min_lat = 90.0, max_lat = -90.0, min_lon = 180.0, max_lon = -180.0;
    for (const Stop* stop : catalogue.GetAllStops()) { // мин и макс корды для всех остановок
        min_lat = std::min(min_lat, stop->latitude);
        max_lat = std::max(max_lat, stop->latitude);
        min_lon = std::min(min_lon, stop->longitude);
        max_lon = std::max(max_lon, stop->longitude);
    }

    // объект с границами и размерами холста
    Projection proj(min_lat, max_lat, min_lon, max_lon, settings_.width, settings_.height, settings_.padding);

    for (const std::string& layer : settings_.layers) { // отрисовка слоев в порядке настроек
        if (layer == "bus_lines") {
            DrawBusLines(doc, catalogue, proj);
        } else if (layer == "bus_labels") {
            DrawBusLabels(doc, catalogue, proj);
        } else if (layer == "stop_points") {
            DrawStopPoints(doc, catalogue, proj);
        } else if (layer == "stop_labels") {
            DrawStopLabels(doc, catalogue, proj);
        }
    }

    return doc;
}

Svg::Color MapRenderer::GetBusColor(const TransportCatalogue& catalogue, const std::string& bus_name) const {
    const auto& buses = catalogue.GetAllBuses(); // поиск автобуса в массиве, индекс 
    auto it = std::find_if(buses.begin(), buses.end(), [&bus_name](const Bus* b) { return b->name == bus_name; });
    size_t index = std::distance(buses.begin(), it); // цвет по индексу 
    return settings_.color_palette[index % settings_.color_palette.size()];
}

void MapRenderer::AddText(Svg::Document& doc, double x, double y, double dx, double dy, int font_size, 
                          const std::string& font_weight, Svg::Color color, const std::string& data) const {

    auto underlayer = std::make_shared<Svg::Text>(); // подложка для текста - обводка + кругл углы + цвет
    underlayer->SetPoint(x, y).SetOffset(dx, dy).SetFontSize(font_size)
        .SetFontFamily("Verdana").SetFill(settings_.underlayer_color)
        .SetStroke(settings_.underlayer_color).SetStrokeWidth(settings_.underlayer_width)
        .SetStrokeLineCap("round").SetStrokeLineJoin("round")
        .SetData(data); // добавл в документ
    if (!font_weight.empty()) underlayer->SetFontWeight(font_weight);
    doc.Add(underlayer);

    auto face = std::make_shared<Svg::Text>(); // лицевая надпись 
    face->SetPoint(x, y).SetOffset(dx, dy).SetFontSize(font_size)
        .SetFontFamily("Verdana").SetFill(color)
        .SetData(data);
    if (!font_weight.empty()) face->SetFontWeight(font_weight);
    doc.Add(face);
}

void MapRenderer::DrawBusLines(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const {
    for (const Bus* bus : catalogue.GetAllBuses()) { // перебор автобусов 
        auto polyline = std::make_shared<Svg::Polyline>(); // ломанная для каждого 
        for (const Stop* stop : bus->full_route) { // добавление точек остановок на ломанной
            auto [x, y] = proj(stop->latitude, stop->longitude);
            polyline->SetPoint(x, y);
        }
        polyline->SetFill(Svg::Color{std::string("none")}) // цвет + стили 
            .SetStroke(GetBusColor(catalogue, bus->name))
            .SetStrokeWidth(settings_.line_width)
            .SetStrokeLineCap("round").SetStrokeLineJoin("round");
        doc.Add(polyline);
    }
}

void MapRenderer::DrawBusLabels(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const {
    for (const Bus* bus : catalogue.GetAllBuses()) { // подписывает названия автобусов на конецнчх остановках
        if (bus->stop_names.empty()) continue;
        
        Svg::Color color = GetBusColor(catalogue, bus->name);
        const Stop* first_stop = catalogue.FindStop(bus->stop_names.front());
        auto [x1, y1] = proj(first_stop->latitude, first_stop->longitude);
        AddText(doc, x1, y1, settings_.bus_label_offset.first, settings_.bus_label_offset.second, 
                settings_.bus_label_font_size, "bold", color, bus->name);

        if (!bus->is_roundtrip) { // маршрут не кольцевой - ставит вторую подпись на последней остановке
            const Stop* last_stop = catalogue.FindStop(bus->stop_names.back());
            if (last_stop != first_stop) { // если не кольцо и не совпадают
                auto [x2, y2] = proj(last_stop->latitude, last_stop->longitude);
                AddText(doc, x2, y2, settings_.bus_label_offset.first, settings_.bus_label_offset.second, 
                        settings_.bus_label_font_size, "bold", color, bus->name);
            }
        }
    }
}

void MapRenderer::DrawStopPoints(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const {
    for (const Stop* stop : catalogue.GetAllStops()) { // перебор остановок, кружочки корды и белая заливка
        auto [x, y] = proj(stop->latitude, stop->longitude);
        auto circle = std::make_shared<Svg::Circle>();
        circle->SetCenter(x, y).SetRadius(settings_.stop_radius).SetFill(Svg::Color{std::string("white")});
        doc.Add(circle);
    }
}

void MapRenderer::DrawStopLabels(Svg::Document& doc, const TransportCatalogue& catalogue, const Projection& proj) const {
    for (const Stop* stop : catalogue.GetAllStops()) { // перебор остановок, текст жирный черный 
        auto [x, y] = proj(stop->latitude, stop->longitude);
        AddText(doc, x, y, settings_.stop_label_offset.first, settings_.stop_label_offset.second, 
                settings_.stop_label_font_size, "", Svg::Color{std::string("black")}, stop->name);
    }
}