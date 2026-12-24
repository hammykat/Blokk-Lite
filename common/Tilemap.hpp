#pragma once
#include "Scene.hpp"

#include <map>
#include <utility>

struct TileRect { int x, y, w, h; };

// Merge the filled cells of a layer into as few rectangles as possible. Fewer, larger colliders also avoid
// snagging on seams between tiles.
inline std::vector<TileRect> MergeTiles(const TileLayer& layer) {
    std::vector<TileRect> rects;
    std::map<std::pair<int, int>, size_t> open;
    for (int y = 0; y < layer.rows; ++y) {
        std::map<std::pair<int, int>, size_t> next;
        int x = 0;
        while (x < layer.cols) {
            if (layer.At(x, y) < 0) { ++x; continue; }
            int start = x;
            while (x < layer.cols && layer.At(x, y) >= 0) ++x;
            const std::pair<int, int> key{ start, x - start };
            auto it = open.find(key);
            if (it != open.end()) {
                rects[it->second].h += 1;
                next[key] = it->second;
            } else {
                rects.push_back(TileRect{ start, y, x - start, 1 });
                next[key] = rects.size() - 1;
            }
        }
        open = std::move(next);
    }
    return rects;
}
