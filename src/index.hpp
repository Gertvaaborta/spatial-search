#pragma once
#include "avl.hpp"
#include <map>

namespace spatial {

// На крайней вертикали выпуклая фигура даёт отрезок или одну вершину.
struct Border {
    Int low, high;
    int polygon;
};

struct Events {
    std::vector<int> start, finish;
    std::vector<Border> borders;
    std::vector<int> newPolygons;
};

struct Column {
    Int x;
    int root; // Версия сразу справа от x.
    std::vector<Border> borders;
};

class Index {
    PersistentAVL tree;
    std::vector<int> parent;
    std::vector<Column> columns;
    int precision = 0;

    // Ищем ближайшее ребро снизу. Над нижней цепью мы внутри фигуры,
    // над верхней уже вышли в её непосредственного родителя.
    int locate(int root, const Point& p, const Int& scale) const {
        int answer = -1;
        while (root) {
            const Node& n = tree.nodes[root];
            const Edge& e = tree.edges[n.edge];
            Int d = side(e, p, scale);
            if (d == 0) return e.polygon;
            if (d < 0) {
                root = n.left;
            } else {
                answer = e.lower ? e.polygon : parent[e.polygon];
                root = n.right;
            }
        }
        return answer;
    }

    void addPolygon(std::vector<Point>& points, int id, std::map<Int, Events>& events) {
        Int area = 0;
        Int xmin = points.front().x, xmax = xmin;
        for (size_t i = 0; i < points.size(); ++i) {
            const Point& a = points[i];
            const Point& b = points[(i+1) % points.size()];
            area += a.x*b.y - a.y*b.x;
            xmin = std::min(xmin, a.x);
            xmax = std::max(xmax, a.x);
        }
        if (area == 0) throw std::runtime_error("Degenerate polygon");
        if (area < 0) std::reverse(points.begin(), points.end());

        for (const Int& x : {xmin, xmax}) {
            Border border{0, 0, id};
            bool first = true;
            for (const Point& p : points) {
                if (p.x != x) continue;
                if (first || p.y < border.low) border.low = p.y;
                if (first || p.y > border.high) border.high = p.y;
                first = false;
            }
            events[x].borders.push_back(border);
        }
        events[xmin].newPolygons.push_back(id);

        for (size_t i = 0; i < points.size(); ++i) {
            const Point& a = points[i];
            const Point& b = points[(i+1) % points.size()];
            if (a.x == b.x) continue; // Вертикаль или повтор точки.
            bool lower = a.x < b.x; // Обход против часовой стрелки.
            int e = int(tree.edges.size());
            tree.edges.push_back(lower ? Edge{a,b,id,true} : Edge{b,a,id,false});
            events[tree.edges.back().a.x].start.push_back(e);
            events[tree.edges.back().b.x].finish.push_back(e);
        }
    }

public:
    explicit Index(Input data) : parent(data.polygons.size(), -1), precision(data.precision) {
        std::map<Int, Events> events;
        for (int i = 0; i < int(parent.size()); ++i)
            addPolygon(data.polygons[i], i, events);

        int root = 0;
        for (auto& [x, batch] : events) {
            // До изменения дерева ищем родителя в версии слева.
            // Граница новой фигуры не касается других границ.
            for (int id : batch.newPolygons) {
                const auto& a = data.polygons[id];
                auto left = std::find_if(a.begin(), a.end(), [&](const Point& p) {
                    return p.x == x;
                });
                parent[id] = locate(root, *left, 1);
            }
            tree.beginColumn();
            for (int e : batch.finish) root = tree.erase(root, e);
            for (int e : batch.start) root = tree.insert(root, e);
            std::sort(batch.borders.begin(), batch.borders.end(),
                      [](const Border& a, const Border& b) { return a.low < b.low; });
            columns.push_back({x, root, std::move(batch.borders)});
        }
    }

    int search(const Point& p, const Int& scale = 1) const {
        auto it = std::upper_bound(columns.begin(), columns.end(), p.x,
            [&](const Int& x, const Column& c) { return x < c.x * scale; });
        if (it == columns.begin()) return -1;
        --it;
        if (it->x * scale == p.x) {
            const auto& borders = it->borders;
            auto b = std::upper_bound(borders.begin(), borders.end(), p.y,
                [&](const Int& y, const Border& t) { return y < t.low * scale; });
            if (b != borders.begin()) {
                --b;
                if (p.y <= b->high * scale) return b->polygon;
            }
        }
        return locate(it->root, p, scale);
    }

    int query(const Decimal& x, const Decimal& y) const {
        int digits = std::max({precision, x.places, y.places});
        return search({x.scaled(digits), y.scaled(digits)}, tenPower(digits-precision));
    }

    void save(std::ostream& out) const;
    explicit Index(std::istream& in);
};
} // namespace spatial
