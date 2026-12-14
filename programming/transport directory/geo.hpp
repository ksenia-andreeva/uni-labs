#pragma once

#include <algorithm>
#include <cmath>

// МАТЕМАТИКА ЗЕМЛИ (формула гаверсинусов)

// вход - широта, долгота т1, широта, долгота т2
// выход - расстояние в метрах по поверхности Земли

namespace geo {

inline constexpr double EARTH_RADIUS_M = 6'371'000.0; // радиус Земли
inline constexpr double PI = 3.14159265358979323846;

inline double DegToRad(double deg) { // градусы в радианы 
    return deg * PI / 180.0;
}

inline double Distance(double lat1, double lon1, double lat2, double lon2) { // расстояние по поверх Земли
    const double phi1 = DegToRad(lat1); // широты/долготы в градусах -> радианы
    const double phi2 = DegToRad(lat2);
    const double dphi = DegToRad(lat2 - lat1); // разность широт
    const double dlambda = DegToRad(lon2 - lon1); // разность долгот

    const double sin_dphi = std::sin(dphi / 2);
    const double sin_dlambda = std::sin(dlambda / 2);

    double h = sin_dphi * sin_dphi + std::cos(phi1) * std::cos(phi2) * sin_dlambda * sin_dlambda; 

    h = std::clamp(h, 0.0, 1.0); // защита от выхода за [0, 1] из-за погрешностей округления (от NaN)

    return 2.0 * EARTH_RADIUS_M * std::asin(std::sqrt(h)); // результаты в метрах
}

} // namespace geo