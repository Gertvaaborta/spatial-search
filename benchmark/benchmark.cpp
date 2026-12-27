#include "../src/index.hpp"
#define BENCHMARK
#include "bvh.cpp" // Предыдущая реализация из коммита 3464c46.
#include <chrono>
#include <random>

using Timer = chrono::steady_clock;
double elapsed(Timer::time_point start) {
    return chrono::duration<double, milli>(Timer::now() - start).count();
}

double median(vector<double> times) {
    sort(times.begin(), times.end());
    return times[times.size()/2];
}

void run(int side, bool nested) {
    int count = side * side;
    spatial::Input input;
    vector<vector<Point>> oldInput;
    for (int i = 0; i < count; ++i) {
        int r = 1001+i;
        int x = nested ? -r : 30*(i % side);
        int y = nested ? -r : 30*(i / side);
        int d = nested ? 2*r : 20;
        input.polygons.push_back({{x,y},{x+d,y},{x+d,y+d},{x,y+d}});
        oldInput.push_back({{Real(x),Real(y)},{Real(x+d),Real(y)},
                            {Real(x+d),Real(y+d)},{Real(x),Real(y+d)}});
    }
    mt19937 gen(42);
    uniform_int_distribution<int> coord(nested ? -1000 : 0, nested ? 1000 : 30*side-1);
    const int q = 2000;
    vector<Point> points;
    vector<spatial::Point> exact;
    vector<int> expected;
    for (int i = 0; i < q; ++i) {
        int x = coord(gen), y = coord(gen);
        points.push_back({Real(x),Real(y)});
        exact.push_back({x,y});
        int cell = (y/30)*side + x/30;
        expected.push_back(nested ? 0 : (x%30 <= 20 && y%30 <= 20 ? cell : -1));
    }

    vector<double> buildOld, buildNew, queryOld, queryNew;
    for (int trial = 0; trial < 5; ++trial) {
        vector<int> answers(q);
        auto oldTrial = [&]() {
            auto data = oldInput;
            auto start = Timer::now();
            SpatialIndex bvh;
            bvh.polygons.resize(count);
            for (int i = 0; i < count; ++i) {
                bvh.polygons[i].id = i;
                bvh.polygons[i].prepare(move(data[i]));
            }
            bvh.bounds.resize(count);
            bvh.build(0, count);
            buildOld.push_back(elapsed(start));
            start = Timer::now();
            for (int i = 0; i < q; ++i) answers[i] = bvh.search(points[i]);
            queryOld.push_back(elapsed(start));
            if (answers != expected) throw runtime_error("BVH mismatch");
        };
        auto newTrial = [&]() {
            auto data = input;
            auto start = Timer::now();
            spatial::Index index(move(data));
            buildNew.push_back(elapsed(start));
            start = Timer::now();
            for (int i = 0; i < q; ++i) answers[i] = index.search(exact[i]);
            queryNew.push_back(elapsed(start));
            if (answers != expected) throw runtime_error("AVL mismatch");
        };
        if (trial % 2) { newTrial(); oldTrial(); }
        else { oldTrial(); newTrial(); }
    }
    cout << (nested ? "nested" : "grid") << ',' << count << ',' << q << ','
         << median(buildOld) << ',' << median(buildNew) << ','
         << median(queryOld) << ',' << median(queryNew) << endl;
}

int main() {
    cout << "case,n,q,bvh_build_ms,avl_build_ms,bvh_query_ms,avl_query_ms\n";
    for (bool nested : {false,true})
        for (int side : {8,16,32,64,128}) run(side,nested);
}
