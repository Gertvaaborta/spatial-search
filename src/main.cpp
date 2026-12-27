#include "index.hpp"
#include <fstream>
#include <iostream>

namespace spatial {
void Index::save(std::ostream& out) const {
    out << "SLABS1 " << precision << ' ' << parent.size() << ' ' << tree.edges.size()
        << ' ' << tree.nodes.size()-1 << ' ' << columns.size() << '\n';
    for (int id : parent) out << id << ' ';
    out << '\n';
    for (const Edge& e : tree.edges)
        out << e.a.x << ' ' << e.a.y << ' ' << e.b.x << ' ' << e.b.y
            << ' ' << e.polygon << ' ' << e.lower << '\n';
    for (size_t i = 1; i < tree.nodes.size(); ++i) {
        const Node& n = tree.nodes[i];
        out << n.edge << ' ' << n.left << ' ' << n.right << ' ' << n.height << '\n';
    }
    for (const Column& c : columns) {
        out << c.x << ' ' << c.root << ' ' << c.borders.size() << '\n';
        for (const Border& b : c.borders)
            out << b.low << ' ' << b.high << ' ' << b.polygon << '\n';
    }
}

Index::Index(std::istream& in) {
    auto require = [](bool ok) {
        if (!ok) throw std::runtime_error("Invalid index. Rebuild with index mode.");
    };
    std::string header;
    int polygons, edges, nodes, count;
    require(bool(in >> header >> precision >> polygons >> edges >> nodes >> count));
    require(header == "SLABS1" && precision >= 0 && polygons >= 0 &&
            edges >= 0 && nodes >= 0 && count >= 0);
    for (int i = 0; i < polygons; ++i) {
        int id;
        require(bool(in >> id) && id >= -1 && id < polygons);
        parent.push_back(id);
    }
    for (int i = 0; i < edges; ++i) {
        Edge e;
        require(bool(in >> e.a.x >> e.a.y >> e.b.x >> e.b.y >> e.polygon >> e.lower));
        require(e.a.x < e.b.x && e.polygon >= 0 && e.polygon < polygons);
        tree.edges.push_back(std::move(e));
    }
    for (int i = 0; i < nodes; ++i) {
        Node n;
        require(bool(in >> n.edge >> n.left >> n.right >> n.height));
        require(n.edge >= 0 && n.edge < edges && n.left >= 0 && n.left <= nodes &&
                n.right >= 0 && n.right <= nodes && n.height > 0 && n.height < 64);
        tree.nodes.push_back(n);
    }
    for (int i = 0; i < count; ++i) {
        Column c;
        int size;
        require(bool(in >> c.x >> c.root >> size) && size >= 0 &&
                c.root >= 0 && c.root <= nodes && (columns.empty() || columns.back().x < c.x));
        for (int j = 0; j < size; ++j) {
            Border b;
            require(bool(in >> b.low >> b.high >> b.polygon) && b.low <= b.high &&
                    b.polygon >= 0 && b.polygon < polygons);
            c.borders.push_back(std::move(b));
        }
        columns.push_back(std::move(c));
    }
    // Проверяем только достижимые узлы. Временные узлы обработки столбца
    // могут не войти в окончательную версию.
    std::vector<bool> seen(tree.nodes.size());
    std::vector<int> stack;
    for (const Column& c : columns) stack.push_back(c.root);
    while (!stack.empty()) {
        int id = stack.back();
        stack.pop_back();
        if (!id || seen[id]) continue;
        seen[id] = true;
        const Node& n = tree.nodes[id];
        int l = tree.nodes[n.left].height, r = tree.nodes[n.right].height;
        require(std::abs(l-r) <= 1 && n.height == 1 + std::max(l,r));
        stack.push_back(n.left);
        stack.push_back(n.right);
    }
}
} // namespace spatial

int main(int argc, char** argv) {
    using namespace std;
    using namespace spatial;
    try {
        if (argc < 2 || argc % 2 != 0) throw runtime_error("Expected mode and option pairs");
        string mode = argv[1];
        map<string, string> files;
        for (int i = 2; i < argc; i += 2)
            if (!files.emplace(argv[i], argv[i+1]).second) throw runtime_error("Duplicate option");
        if (mode != "index" && mode != "search") throw runtime_error("Unknown mode");
        if (!files.count("--input") || !files.count("--output") ||
            (mode == "search" && !files.count("--index")) ||
            files.size() != (mode == "index" ? 2u : 3u))
            throw runtime_error("Check --input, --output and --index options");

        ifstream input(files["--input"]);
        if (!input) throw runtime_error("Cannot open input");
        if (files["--output"] == files["--input"] ||
            (mode == "search" && files["--output"] == files["--index"]))
            throw runtime_error("Choose a separate output file");
        ofstream output;
        output.exceptions(ios::failbit | ios::badbit);
        if (mode == "index") {
            Index index(readPolygons(input));
            output.open(files["--output"]);
            index.save(output);
        } else {
            ifstream file(files["--index"]);
            if (!file) throw runtime_error("Cannot open index");
            Index index(file);
            output.open(files["--output"]);
            string x, y;
            while (input >> x) {
                if (!(input >> y)) throw runtime_error("Missing query coordinate");
                output << index.query(Decimal(x), Decimal(y)) << '\n';
            }
        }
        output.close();
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << '\n';
        return 1;
    }
}
