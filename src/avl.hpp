#pragma once
#include "geometry.hpp"
#include <deque>

namespace spatial {
struct Node {
    int edge = -1;
    int left = 0, right = 0;
    int height = 0;
};

class PersistentAVL {
    // Узлы прошлых полос нельзя менять. Внутри одной группы событий
    // новый узел можно редактировать несколько раз без повторного копирования.
    int firstNew = 1;

    int writable(int id) {
        if (id >= firstNew) return id;
        nodes.push_back(nodes[id]);
        return int(nodes.size()) - 1;
    }

    int balance(int id) const {
        const Node& n = nodes[id];
        return nodes[n.left].height - nodes[n.right].height;
    }

    void updateHeight(int id) {
        Node& n = nodes[id];
        n.height = 1 + std::max(nodes[n.left].height, nodes[n.right].height);
    }

    int rotateRight(int id) {
        int pivot = writable(nodes[id].left);
        nodes[id].left = nodes[pivot].right;
        nodes[pivot].right = id;
        updateHeight(id);
        updateHeight(pivot);
        return pivot;
    }

    int rotateLeft(int id) {
        int pivot = writable(nodes[id].right);
        nodes[id].right = nodes[pivot].left;
        nodes[pivot].left = id;
        updateHeight(id);
        updateHeight(pivot);
        return pivot;
    }

    int restore(int id) {
        updateHeight(id);
        Node& n = nodes[id];
        if (balance(id) > 1) {
            if (balance(n.left) < 0) n.left = rotateLeft(writable(n.left));
            return rotateRight(id);
        }
        if (balance(id) < -1) {
            if (balance(n.right) > 0) n.right = rotateRight(writable(n.right));
            return rotateLeft(id);
        }
        return id;
    }

public:
    std::vector<Edge> edges;
    // Номер 0 зарезервирован для пустого дерева.
    // deque сохраняет ссылки на узлы при добавлении элементов в конец.
    std::deque<Node> nodes{Node{}};

    void beginColumn() { firstNew = int(nodes.size()); }

    int insert(int root, int e) {
        if (!root) {
            nodes.push_back({e, 0, 0, 1});
            return int(nodes.size()) - 1;
        }
        int id = writable(root);
        Node& n = nodes[id];
        if (below(edges[e], edges[n.edge])) n.left = insert(n.left, e);
        else n.right = insert(n.right, e);
        return restore(id);
    }

    int erase(int root, int e) {
        if (!root) throw std::runtime_error("Invalid edge order");
        const Node& old = nodes[root];
        if (e == old.edge) {
            if (!old.left) return old.right;
            if (!old.right) return old.left;
        }
        int id = writable(root);
        Node& n = nodes[id];
        if (e == n.edge) {
            // Два потомка. Берём следующее ребро по высоте.
            int next = n.right;
            while (nodes[next].left) next = nodes[next].left;
            n.edge = nodes[next].edge;
            n.right = erase(n.right, n.edge);
        } else if (below(edges[e], edges[n.edge])) {
            n.left = erase(n.left, e);
        } else {
            n.right = erase(n.right, e);
        }
        return restore(id);
    }
};
} // namespace spatial
