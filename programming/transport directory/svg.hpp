#pragma once

#include <iomanip> 
#include <memory>
#include <optional>
#include <ostream>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

// БИБЛИОТЕКА ГРАФИКИ (КОМПОНОВЩИК)

// вход - данные TransportCatalogue
// выход - готовый текст XML

namespace Svg {

struct Rgb { // цвета безпрозрачности
    int r = 0;
    int g = 0;
    int b = 0;
};

struct Rgba { // цвета с прозрачностью
    int r = 0;
    int g = 0;
    int b = 0;
    double a = 1.0;
};

using Color = std::variant<std::monostate, std::string, Rgb, Rgba>; // хранит нет цвета/цвет/rgb/rgba

inline bool IsColorSet(const Color& color) { // задан ли цвет
    return !std::holds_alternative<std::monostate>(color);
}

inline std::string ColorToString(const Color& color) { // строковое задание цвета -> rgb/rgba
    return std::visit([](auto&& v) -> std::string { // проверка совпал ли тип
        using T = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<T, std::monostate>) { // цвет не задан - пустая строка
            return {};
        } else if constexpr (std::is_same_v<T, std::string>) { // строка как есть
            return v;
        } else if constexpr (std::is_same_v<T, Rgb>) { // склеивает строку
            return "rgb(" + std::to_string(v.r) + "," + std::to_string(v.g) + "," + std::to_string(v.b) + ")";
        } else if constexpr (std::is_same_v<T, Rgba>) { // через std::ostringstream склеивает
            std::ostringstream os;
            os << "rgba(" << v.r << "," << v.g << "," << v.b << ","; 
            std::ostringstream a; // альфа как double, без хвостовых нулей
            a << v.a;
            os << a.str() << ")";
            return os.str();
        } else { // цвет не задан - пустая строка
            return {};
        }
    }, color);
}

inline std::string FormatDouble(double v) { // строковый поток точность 15 знаков после запятой
    std::ostringstream os;
    os << std::setprecision(15) << v; //запись числа
    return os.str();
}

inline std::string EscapeXml(const std::string& s) { // экарнирование символов & < > " '
    std::string out;
    out.reserve(s.size());
    for (char c : s) { // по каждому символу строки
        switch (c) {
            case '&': out += "&amp;"; break;
            case '<': out += "&lt;"; break;
            case '>': out += "&gt;"; break;
            case '"': out += "&quot;"; break;
            case '\'': out += "&apos;"; break;
            default: out += c; break;
        }
    }
    return out;
}

// Object

class Object { // интерфейс для всех графических примитивов
public:
    virtual ~Object() = default;
    virtual void Render(std::ostream& out) const = 0;
};

// Polyline

class Polyline : public Object { // рисует ломанную линию
public:
    Polyline& SetPoint(double x, double y) { // сеттеры, ссылки на самого себя 
        points_.emplace_back(x, y);
        return *this; // для записи polyline.SetPoint(1,2).SetStroke(color).SetStrokeWidth(5)
    }
    Polyline& SetFill(Color c) { fill_ = std::move(c); return *this; }
    Polyline& SetStroke(Color c) { stroke_ = std::move(c); return *this; }
    Polyline& SetStrokeWidth(double w) { stroke_width_ = w; return *this; }
    Polyline& SetStrokeLineCap(std::string v) { stroke_linecap_ = std::move(v); return *this; }
    Polyline& SetStrokeLineJoin(std::string v){ stroke_linejoin_ = std::move(v);return *this; }

    void Render(std::ostream& out) const override { // вывод как рисовать
        out << "<polyline points=\"";
        for (std::size_t i = 0; i < points_.size(); ++i) { // точки разделяются побелом и запятой
            if (i > 0) out << ' ';
            out << FormatDouble(points_[i].first) << ',' << FormatDouble(points_[i].second);
        }
        out << '"'; // чего нет то не выводится
        if (IsColorSet(fill_)) out << " fill=\"" << ColorToString(fill_) << '"';
        if (IsColorSet(stroke_)) out << " stroke=\"" << ColorToString(stroke_) << '"';
        if (stroke_width_) out << " stroke-width=\""  << FormatDouble(*stroke_width_) << '"';
        if (stroke_linecap_) out << " stroke-linecap=\""<< *stroke_linecap_ << '"';
        if (stroke_linejoin_) out << " stroke-linejoin=\""<< *stroke_linejoin_ << '"';
        out << " />\n";
    }

private:
    std::vector<std::pair<double, double>> points_; // линии
    Color fill_; // заливка
    Color stroke_; // цвета
    std::optional<double> stroke_width_; // высота
    std::optional<std::string> stroke_linecap_; // заголовки
    std::optional<std::string> stroke_linejoin_; // соединения линий
};

// Circle

class Circle : public Object { // кружочки
public:
    Circle& SetCenter(double cx, double cy) { cx_ = cx; cy_ = cy; return *this; }
    Circle& SetRadius(double r) { r_ = r; return *this; }
    Circle& SetFill(Color c) { fill_ = std::move(c);return *this; }

    void Render(std::ostream& out) const override { // как рисовать 
        out << "<circle" << " cx=\"" << FormatDouble(cx_) << '"'
            << " cy=\"" << FormatDouble(cy_) << '"' << " r=\""  << FormatDouble(r_)  << '"';
        if (IsColorSet(fill_)) out << " fill=\"" << ColorToString(fill_) << '"';
        out << " />\n";
    }

private:
    double cx_ = 0.0; // центр х
    double cy_ = 0.0; // центри у
    double r_ = 0.0; // радиус
    Color fill_; // заливка
};

// Text

class Text : public Object { // текст
public:
    Text& SetPoint(double x, double y) { x_ = x; y_ = y; return *this; }
    Text& SetOffset(double dx, double dy) { dx_ = dx; dy_ = dy; return *this; }
    Text& SetFontSize(int size) { font_size_ = size; return *this; }
    Text& SetFontFamily(std::string v) { font_family_ = std::move(v); return *this; }
    Text& SetFontWeight(std::string v) { font_weight_ = std::move(v); return *this; }
    Text& SetFill(Color c) { fill_ = std::move(c); return *this; }
    Text& SetStroke(Color c) { stroke_ = std::move(c); return *this; }
    Text& SetStrokeWidth(double w) { stroke_width_ = w; return *this; }
    Text& SetStrokeLineCap(std::string v) { stroke_linecap_ = std::move(v); return *this; }
    Text& SetStrokeLineJoin(std::string v) { stroke_linejoin_ = std::move(v); return *this; }
    Text& SetData(std::string v) { data_ = std::move(v); return *this; }

    void Render(std::ostream& out) const override { // выводит все чо есть 
        out << "<text" << " x=\"" << FormatDouble(x_)  << '"' << " y=\""  << FormatDouble(y_)  << '"'
            << " dx=\"" << FormatDouble(dx_) << '"' << " dy=\"" << FormatDouble(dy_) << '"'
            << " font-size=\"" << font_size_ << '"';
        if (!font_family_.empty()) out << " font-family=\""  << font_family_ << '"';
        if (font_weight_) out << " font-weight=\""  << *font_weight_ << '"';
        if (IsColorSet(fill_)) out << " fill=\"" << ColorToString(fill_)   << '"';
        if (IsColorSet(stroke_)) out << " stroke=\"" << ColorToString(stroke_) << '"';
        if (stroke_width_) out << " stroke-width=\"" << FormatDouble(*stroke_width_) << '"';
        if (stroke_linecap_) out << " stroke-linecap=\""<< *stroke_linecap_   << '"';
        if (stroke_linejoin_) out << " stroke-linejoin=\""<< *stroke_linejoin_ << '"';
        out << ">" << EscapeXml(data_) << "</text>\n";
    }

private:
    double x_  = 0.0; // коорд х
    double y_  = 0.0; // коорд у
    double dx_ = 0.0; // смещение х
    double dy_ = 0.0; // смещение у
    int font_size_ = 0; // размер шрифта
    std::string font_family_; // семейство шрифтов
    std::optional<std::string> font_weight_; // жирность 
    Color fill_; // заливка
    Color stroke_; // цвета 
    std::optional<double> stroke_width_; // высота строки
    std::optional<std::string> stroke_linecap_; // заголовок
    std::optional<std::string> stroke_linejoin_; // соединения линий
    std::string data_; // сам текст
};

// Document

class Document { // конейнер для XML
public:
    Document() = default;
    Document(double width, double height) : width_(width), height_(height) {}

    Document& SetSize(double width, double height) {
        width_ = width;
        height_ = height;
        return *this;
    }

    void Add(std::shared_ptr<Object> obj) { // принимает указатель на вышние примитивы
        objects_.push_back(std::move(obj)); // складывает в objects_
    }

    void Render(std::ostream& out) const { // вывод заголовка
        out << "<svg xmlns=\"http://www.w3.org/2000/svg\" version=\"1.1\"";
        if (width_)  out << " width=\""  << FormatDouble(*width_)  << '"';
        if (height_) out << " height=\"" << FormatDouble(*height_) << '"';
        out << ">\n";
        for (const auto& obj : objects_) { // проход по объектам, вызов их рендера
            out << "  ";
            obj->Render(out);
        }
        out << "</svg>";
    }

    std::string ToString() const { // создает поток, вывывает Render(os), возврат строки
        std::ostringstream os;
        Render(os);
        return os.str(); // удобно для передачи в JSON 
    }

private:
    std::optional<double> width_; 
    std::optional<double> height_;
    std::vector<std::shared_ptr<Object>> objects_;
};

} // namespace Svg