#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;
using Real = long double;

struct Point {
    Real x, y;
};

// Знак поворота от вектора AB к вектору AC.
int turn(Point a, Point b, Point c) {
    Real u = (b.x - a.x) * (c.y - a.y);
    Real v = (b.y - a.y) * (c.x - a.x);
    Real error = 8 * numeric_limits<Real>::epsilon() * (abs(u) + abs(v));
    if (abs(u - v) <= error) return 0;
    return u > v ? 1 : -1;
}

struct Box {
    Real left, bottom, right, top;

    void add(Point p) {
        left = min(left, p.x);
        right = max(right, p.x);
        bottom = min(bottom, p.y);
        top = max(top, p.y);
    }

    bool contains(Point p) const {
        return left <= p.x && p.x <= right && bottom <= p.y && p.y <= top;
    }
};

struct Polygon {
    int id;
    vector<Point> vertices;
    Box box;
    Real doubleArea = 0;

    // Убираем повторные и промежуточные точки на прямых сторонах.
    void prepare(vector<Point> points) {
        auto equal = [](Point a, Point b) { return a.x == b.x && a.y == b.y; };
        points.erase(unique(points.begin(), points.end(), equal), points.end());
        if (equal(points.front(), points.back())) points.pop_back();
        size_t n = points.size();
        for (size_t i = 0; i < n; ++i) {
            if (turn(points[(i+n-1)%n], points[i], points[(i+1)%n]) != 0)
                vertices.push_back(points[i]);
        }
        if (vertices.size() < 3) throw runtime_error("Degenerate polygon");

        auto& a = vertices;
        if (turn(a[0], a[1], a[2]) < 0) reverse(a.begin(), a.end());
        Point o = a[0];
        box = {o.x, o.y, o.x, o.y};
        for (Point p : a) box.add(p);
        for (size_t i = 1; i + 1 < a.size(); ++i) {
            Point b = a[i], c = a[i+1];
            doubleArea += (b.x-o.x)*(c.y-o.y) - (b.y-o.y)*(c.x-o.x);
        }
    }

    bool contains(Point p) const {
        const auto& a = vertices;
        // Точка должна лежать в угле при первой вершине.
        if (turn(a[0], a[1], p) < 0 || turn(a[0], a.back(), p) > 0)
            return false;

        // Ищем треугольник веера, в сектор которого попала точка.
        size_t l = 1, r = a.size() - 1;
        while (r - l > 1) {
            size_t mid = (l + r) / 2;
            if (turn(a[0], a[mid], p) >= 0) l = mid;
            else r = mid;
        }
        return turn(a[l], a[r], p) >= 0;
    }
};

struct SpatialIndex {
    vector<Polygon> polygons;
    vector<Box> bounds;

    // Дерево хранится в массиве. Корень отрезка [l, r) стоит посередине.
    void build(int l, int r) {
        if (l >= r) return;
        int mid = l + (r-l)/2;
        Box group = polygons[l].box;
        for (int i = l+1; i < r; ++i) {
            Box b = polygons[i].box;
            group.add({b.left, b.bottom});
            group.add({b.right, b.top});
        }
        bounds[mid] = group;

        // Делим группу по центрам прямоугольников вдоль длинной оси.
        bool byX = group.right - group.left >= group.top - group.bottom;
        auto center = [byX](Box b) {
            return byX ? b.left + b.right : b.bottom + b.top;
        };
        auto first = polygons.begin();
        nth_element(first+l, first+mid, first+r, [&](const Polygon& a, const Polygon& b) {
            return center(a.box) < center(b.box);
        });
        build(l, mid);
        build(mid+1, r);
    }

    void visit(int l, int r, Point p, const Polygon*& best) const {
        if (l >= r) return;
        int mid = l + (r-l)/2;
        if (!bounds[mid].contains(p)) return;

        const Polygon& candidate = polygons[mid];
        if ((!best || candidate.doubleArea < best->doubleArea) &&
            candidate.box.contains(p) && candidate.contains(p))
            best = &candidate;

        visit(l, mid, p, best);
        visit(mid+1, r, p, best);
    }

    int search(Point p) const {
        const Polygon* best = nullptr;
        visit(0, static_cast<int>(polygons.size()), p, best);
        return best ? best->id : -1;
    }

    void save(ostream& out) const {
        out << "SPATIAL1 " << polygons.size() << '\n';
        out << setprecision(numeric_limits<Real>::max_digits10);
        for (size_t i = 0; i < polygons.size(); ++i) {
            const Polygon& poly = polygons[i];
            Box b = bounds[i];
            out << b.left << ' ' << b.bottom << ' ' << b.right << ' ' << b.top
                << ' ' << poly.id << ' ' << poly.vertices.size();
            for (Point p : poly.vertices) out << ' ' << p.x << ' ' << p.y;
            out << '\n';
        }
    }
};

void readPolygons(istream& in, SpatialIndex& tree, bool fromIndex) {
    int count = 0;
    if (fromIndex) {
        string header;
        if (!(in >> header >> count) || header != "SPATIAL1" || count < 0)
            throw runtime_error("Invalid index header");
    }
    while (in >> ws && in.peek() != EOF) {
        Polygon poly;
        poly.id = static_cast<int>(tree.polygons.size());
        if (fromIndex) {
            Box b;
            if (!(in >> b.left >> b.bottom >> b.right >> b.top >> poly.id))
                throw runtime_error("Invalid index record");
            tree.bounds.push_back(b);
        }
        int n;
        if (!(in >> n) || n < 3) throw runtime_error("Invalid vertex count");
        vector<Point> points(n);
        for (Point& p : points)
            if (!(in >> p.x >> p.y)) throw runtime_error("Invalid vertex");
        poly.prepare(move(points));
        tree.polygons.push_back(move(poly));
    }
    if (fromIndex && tree.polygons.size() != static_cast<size_t>(count))
        throw runtime_error("Invalid index length");
}

#ifndef BENCHMARK
int main(int argc, char** argv) {
    try {
        if (argc < 2 || argc % 2 != 0) throw runtime_error("Expected mode and option pairs");
        string mode = argv[1];
        map<string, string> files;
        for (int i = 2; i < argc; i += 2) files[argv[i]] = argv[i+1];
        if (mode != "index" && mode != "search") throw runtime_error("Unknown mode");
        if (!files.count("--input") || !files.count("--output") ||
            (mode == "search" && !files.count("--index")))
            throw runtime_error("Missing file option");

        ifstream input(files["--input"]);
        if (!input) throw runtime_error("Cannot open input");
        SpatialIndex tree;
        if (mode == "index") {
            readPolygons(input, tree, false);
            tree.bounds.resize(tree.polygons.size());
            tree.build(0, static_cast<int>(tree.polygons.size()));
        } else {
            ifstream indexFile(files["--index"]);
            if (!indexFile) throw runtime_error("Cannot open index");
            readPolygons(indexFile, tree, true);
        }
        ofstream output(files["--output"]);
        if (!output) throw runtime_error("Cannot open output");
        if (mode == "index") tree.save(output);
        else {
            while (input >> ws && input.peek() != EOF) {
                Point p;
                if (!(input >> p.x >> p.y)) throw runtime_error("Invalid query");
                output << tree.search(p) << '\n';
            }
        }
        output.close();
        if (!output) throw runtime_error("Write error");
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
#endif
