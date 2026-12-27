#define BENCHMARK
#include "../src/main.cpp"
#include <chrono>
#include <random>

using Timer = chrono::steady_clock;

double elapsed(Timer::time_point start) {
    return chrono::duration<double, milli>(Timer::now() - start).count();
}

double median(vector<double> times) {
    sort(times.begin(), times.end());
    return times[2];
}

int main() {
    mt19937 gen(42);
    cout << "n,build_ms,search_ms,scan_ms\n";
    for (int side : {8, 12, 16, 24, 32, 48, 64, 96, 128}) {
        vector<Polygon> data;
        for (int i = 0; i < side*side; ++i) {
            Real x = 3*(i%side), y = 3*(i/side);
            Polygon poly;
            poly.id = i;
            poly.prepare({{x,y},{x+2,y},{x+2,y+2},{x,y+2}});
            data.push_back(move(poly));
        }
        uniform_real_distribution<Real> coord(0, 3*side);
        vector<Point> points(2000);
        for (auto& p : points) p = {coord(gen), coord(gen)};
        vector<double> build, search, scan;
        for (int run = 0; run < 5; ++run) {
            SpatialIndex tree;
            tree.polygons = data;
            auto start = Timer::now();
            tree.bounds.resize(data.size());
            tree.build(0, int(data.size()));
            build.push_back(elapsed(start));

            vector<int> fast(points.size()), slow(points.size(), -1);
            start = Timer::now();
            for (size_t i = 0; i < points.size(); ++i)
                fast[i] = tree.search(points[i]);
            search.push_back(elapsed(start));

            start = Timer::now();
            for (size_t i = 0; i < points.size(); ++i) {
                Real area = numeric_limits<Real>::infinity();
                for (const auto& poly : data) {
                    if (poly.box.contains(points[i]) && poly.doubleArea < area &&
                        poly.contains(points[i])) {
                        area = poly.doubleArea;
                        slow[i] = poly.id;
                    }
                }
            }
            scan.push_back(elapsed(start));
            if (fast != slow) throw runtime_error("Answers differ");
        }
        cout << data.size() << ',' << median(build) << ',' << median(search)
             << ',' << median(scan) << endl;
    }
}

