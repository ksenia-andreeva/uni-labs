#include "catalogue.hpp"
#include "requests.hpp"
#include "routing.hpp"

#include <fstream>   // Добавлено для работы с файлами
#include <iostream>
#include <memory>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

using json = nlohmann::json;

// Программа: Транспортный справочник (Transport Catalogue)
//     Читает JSON с описанием остановок и автобусов из stdin или файла, 
//     строит модель транспортной сети и обрабатывает запросы.
//     Выводит JSON-массив ответов в stdout.
//     При запросе "Map" сохраняет карту в файл map_ID.svg.

//     Поддерживаемые запросы: (stat_requests): 
//     Bus (статистика), Stop (автобусы на остановке), 
//     Route (быстрый маршрут), Map (SVG-карта). 

//     ЗАПУСК:
//     ./transport_catalogue <file_in.json> [file_out.json]
//     ./transport_catalogue <input.json>
//     ЛИБО: 
//     после компиляции скормить ему JSON файл текстом

// ТОЧКА ВХОДА ПРОГРАММЫ 

// вход - JSON-файл / поток std::cin
// выход - JSON-массив с ответами в консоль / файл + .svg карта.

RoutingSettings ParseRoutingSettings(const json& j) { // парсинг настроек время ожидания и скорость 
    RoutingSettings settings;
    settings.bus_wait_time = j.at("bus_wait_time").get<int>();
    settings.bus_velocity = j.at("bus_velocity").get<double>();
    return settings;
}

Svg::Color ParseColor(const json& j) { 
    if (j.is_string()) { // строка -> Svg::Color (через std::variant)
        return Svg::Color{j.get<std::string>()};
    }
    if (j.is_array()) { // JSON-массив [r, g, b] или [r, g, b, a] -> объект Svg::Rgb или Svg::Rgba
        if (j.size() == 3) {
            return Svg::Color{Svg::Rgb{j[0].get<int>(), j[1].get<int>(), j[2].get<int>()}};
        } else if (j.size() == 4) {
            return Svg::Color{Svg::Rgba{j[0].get<int>(), j[1].get<int>(), j[2].get<int>(), j[3].get<double>()}};
        }
    }
    return Svg::Color{};
}

RenderSettings ParseRenderSettings(const json& j) { // чтение настроек для карты 
    RenderSettings settings;
    settings.width = j.at("width").get<double>();
    settings.height = j.at("height").get<double>();
    settings.padding = j.at("padding").get<double>();
    settings.line_width = j.at("line_width").get<double>();
    settings.stop_radius = j.at("stop_radius").get<double>();
    settings.bus_label_font_size = j.at("bus_label_font_size").get<int>();
    settings.bus_label_offset = {j.at("bus_label_offset")[0].get<double>(), j.at("bus_label_offset")[1].get<double>()};
    settings.stop_label_font_size = j.at("stop_label_font_size").get<int>();
    settings.stop_label_offset = {j.at("stop_label_offset")[0].get<double>(), j.at("stop_label_offset")[1].get<double>()};
    settings.underlayer_color = ParseColor(j.at("underlayer_color"));
    settings.underlayer_width = j.at("underlayer_width").get<double>();
    
    for (const auto& c : j.at("color_palette")) {
        settings.color_palette.push_back(ParseColor(c));
    }
    for (const auto& l : j.at("layers")) {
        settings.layers.push_back(l.get<std::string>());
    }
    return settings; 
}

int main(int argc, char* argv[]) { // int argc - количество аргументов, char* argv[] - сами аргументы
    #ifdef _WIN32
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
    #endif

    #ifdef _WIN32
        #include <filesystem>
        try { std::filesystem::create_directories("output"); } catch (...) {} // создание папки output, если её нет
    #endif

    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    json input;

    if (argc > 1 && (std::string(argv[1]) == "--help" || std::string(argv[1]) == "-h")) {
        std::cout << "=== Транспортный справочник v1.0 ===\n"
                  << "Использование:\n"
                  << "  ./transport_catalogue <input.json> [output.json]\n"
                  << "  ./transport_catalogue < input.json\n\n"
                  << "Флаги:\n"
                  << "  --help, -h    Показать эту справку\n";
        return 0;
    }

    try {
        if (argc > 1) { // передан хотя бы один аргумент (путь к файлу)
            std::ifstream file_in(argv[1]); // чтение файла 
            if (!file_in.is_open()) {
                std::cerr << "ОШИБКА: Не удалось открыть входной файл: " << argv[1] << "\n";
                return 1;}
            file_in >> input;
        } else { // аргументов нет - чтение из ввода
            std::cin >> input;
        }
    }
    catch (const json::parse_error& e) {
        std::cerr << "ОШИБКА: Неверный формат JSON. " << e.what() << "\n";
        return 1;
    } 
    catch (const std::exception& e) {
        std::cerr << "ОШИБКА при чтении данных: " << e.what() << "\n";
        return 1;
    }

    std::cerr << "[INFO] JSON успешно прочитан. Остановок: " << input["base_requests"].size() << "\n";

    TransportCatalogue catalogue; // пустой каталог 

    for (const auto& req : input.at("base_requests")) { // чтение остановок и автобусов
        const std::string type = req.at("type");
        if (type == "Stop") {
            catalogue.AddStop(
                req.at("name").get<std::string>(),
                req.at("latitude").get<double>(),
                req.at("longitude").get<double>(),
                req.at("road_distances").get<std::unordered_map<std::string, int>>()
            );
        } else if (type == "Bus") {
            catalogue.AddBus(
                req.at("name").get<std::string>(),
                req.at("stops").get<std::vector<std::string>>(),
                req.at("is_roundtrip").get<bool>()
            );
        }
    }

    std::cerr << "[INFO] Сборка справочника (построение путей и статистики)...\n";

    try {
        catalogue.Finalize(); // ссылки разрешаются, статистика посчитана, пути развернуты
    } catch (const std::exception& e) {
        std::cerr << "ОШИБКА сборки справочника: " << e.what() << "\n";
        return 1;
    }

    std::cerr << "[INFO] Справочник готов.\n";

    std::unique_ptr<TransportRouter> router; // инициализация маршрутизатора 
    if (input.contains("routing_settings")) {
        router = std::make_unique<TransportRouter>(catalogue, ParseRoutingSettings(input.at("routing_settings")));
    }

    std::unique_ptr<MapRenderer> map_renderer; // инициализация отрисовки карты 
    if (input.contains("render_settings")) {
        map_renderer = std::make_unique<MapRenderer>(ParseRenderSettings(input.at("render_settings")));
    }

    std::vector<json> answers; // массив для ответов на запросы

    std::cerr << "[INFO] Обработка запросов...\n";
    
    if (input.contains("stat_requests")) { // обработка запросов
        for (const auto& req : input.at("stat_requests")) {
            const std::string type = req.at("type");
            json answer;
            
            if (type == "Bus") { // автубосы
                answer = HandleBus(catalogue, req);
            } else if (type == "Stop") { // остановки
                answer = HandleStop(catalogue, req);
            } else if (type == "Route") { // маршруты 
                if (router) {
                    answer = HandleRoute(catalogue, *router, req);
                } else {
                    answer = {{"request_id", req.at("id")}, {"error_message", "routing not configured"}};
                }
            } else if (type == "Map") { // сохранение картинки
                if (map_renderer) {
                    answer = HandleMap(catalogue, *map_renderer, req);
                    
                    if (answer.contains("map")) {
                        std::string svg_content = answer["map"].get<std::string>();
                        std::string filename = "output/map_" + std::to_string(req.at("id").get<int>()) + ".svg";
                        
                        std::ofstream svg_file(filename);
                        if (svg_file.is_open()) {
                            svg_file << svg_content;
                            std::cerr << "УСПЕХ: Карта сохранена в " << filename << "\n";
                        } else {
                            std::cerr << "ОШИБКА: Не удалось создать файл " << filename << ". Проверьте, существует ли папка 'output'.\n";
                        }
                    } else {
                        std::cerr << "ОШИБКА: В ответе нет карты для сохранения.\n";
                    }
                } else {
                    answer = {{"request_id", req.at("id")}, {"error_message", "render settings not configured"}};
                }
            }
            answers.push_back(answer); // ответы в answers в порядке прихода
        }
    }

    if (argc > 2) { 
        std::ofstream file_out(argv[2]); // если есть второй аргумент - название файла, запись в него
        if (file_out.is_open()) {
            file_out << json(answers).dump(2) << "\n";
        } else {
            std::cerr << "ОШИБКА: Не удалось сохранить ответ в файл: " << argv[2] << "\n";
        }
    } else { // печать в консоль 
        std::cout << json(answers).dump(2) << "\n";
    }

    std::cerr << "[INFO] Работа завершена. Обработано запросов: " << answers.size() << "\n";

    return 0;
}