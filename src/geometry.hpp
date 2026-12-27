#pragma once
#include <boost/multiprecision/cpp_int.hpp>
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace spatial {
using Int = boost::multiprecision::cpp_int;

inline Int tenPower(unsigned n) {
    return boost::multiprecision::pow(Int(10), n);
}

// Число равно value / 10^places. Например, -0.003 = -3 / 10^3.
struct Decimal {
    Int value = 0;
    int places = 0;

    explicit Decimal(const std::string& s) {
        size_t i = 0;
        bool negative = s.at(0) == '-';
        if (negative || s[0] == '+') ++i;
        bool dot = false, digit = false;
        for (; i < s.size() && s[i] != 'e' && s[i] != 'E'; ++i) {
            if (s[i] == '.' && !dot) {
                dot = true;
                continue;
            }
            if (s[i] < '0' || s[i] > '9') throw std::runtime_error("Invalid coordinate");
            digit = true;
            value *= 10;
            value += s[i] - '0';
            if (dot) ++places;
        }
        if (!digit) throw std::runtime_error("Missing digits");
        if (negative) value = -value;
        if (i < s.size()) {
            size_t used;
            int exponent = std::stoi(s.substr(i+1), &used);
            if (i+1+used != s.size() || exponent < -100000 || exponent > 100000)
                throw std::runtime_error("Invalid decimal exponent");
            places -= exponent;
        }
    }

    Int scaled(int precision) const {
        if (places == precision) return value;
        return value * tenPower(precision - places);
    }
};

struct Point {
    Int x, y;
};

struct Edge {
    Point a, b; // Всегда слева направо.
    int polygon;
    bool lower;
};

// Знак положителен, когда p выше прямой ab.
// Если точность запроса выше точности индекса, координаты p делятся на scale.
inline Int side(const Edge& e, const Point& p, const Int& scale = 1) {
    return (e.b.x - e.a.x) * (p.y - e.a.y * scale)
         - (e.b.y - e.a.y) * (p.x - e.a.x * scale);
}

// Сравниваем только рёбра, одновременно активные в открытой полосе.
// Порядок задаётся высотой на левом конце их общей части по X.
inline bool below(const Edge& u, const Edge& v) {
    if (u.a.x < v.a.x) return side(u, v.a) > 0;
    if (u.a.x > v.a.x) return side(v, u.a) < 0;
    if (u.a.y != v.a.y) return u.a.y < v.a.y;
    // Из одной вершины выходят два луча. Ниже тот, у которого меньше наклон.
    return side(u, v.b) > 0;
}

struct Input {
    int precision = 0;
    std::vector<std::vector<Point>> polygons;
};

inline Input readPolygons(std::istream& in) {
    std::vector<std::vector<Decimal>> raw;
    Input data;
    while (in >> std::ws && in.peek() != EOF) {
        int n;
        if (!(in >> n) || n < 3) throw std::runtime_error("Invalid polygon size");
        raw.emplace_back();
        for (int i = 0; i < n; ++i) {
            for (int k = 0; k < 2; ++k) {
                std::string token;
                if (!(in >> token)) throw std::runtime_error("Missing vertex");
                raw.back().emplace_back(token);
                data.precision = std::max(data.precision, raw.back().back().places);
            }
        }
    }
    for (const auto& row : raw) {
        data.polygons.emplace_back();
        for (size_t i = 0; i < row.size(); i += 2)
            data.polygons.back().push_back({row[i].scaled(data.precision),
                                           row[i+1].scaled(data.precision)});
    }
    return data;
}
} // namespace spatial
