#pragma once
#include <robin_map.h>
#include <cmath>
#include <cstdint>
#include <vector>

// The collision world is split into square chunks of kSize units. Chunk coordinates are floor(position / size).
namespace Chunk {
inline constexpr int kShift = 9; // 2^9 = 512
inline constexpr int kSize = 1 << kShift;
inline int32_t Of(float v) { return static_cast<int32_t>(std::floor(v)) >> kShift; } // floor first: negative positions must round down, not toward zero
} // namespace Chunk

// Maps chunk coordinates to the list of object IDs inside. Clear() keeps allocated memory so rebuilding every
// frame does not allocate.
class SpatialGrid {
public:
    void Clear() {
        for (uint32_t i = 0; i < m_used; ++i) m_cells[i].ids.clear();
        m_used = 0;
        m_index.clear();
    }
    void Insert(int32_t cx, int32_t cy, uint32_t id) {
        const uint64_t key = Key(cx, cy);
        auto it = m_index.find(key);
        if (it == m_index.end()) {
            if (m_used == m_cells.size()) m_cells.emplace_back();
            m_cells[m_used].ids.clear();
            it = m_index.emplace(key, m_used++).first;
        }
        m_cells[it->second].ids.push_back(id);
    }
    [[nodiscard]] const std::vector<uint32_t>* Find(int32_t cx, int32_t cy) const {
        auto it = m_index.find(Key(cx, cy));
        return it == m_index.end() ? nullptr : &m_cells[it->second].ids;
    }
    template <class F>
    void ForEachCell(F&& f) const {
        for (const auto& [key, cell] : m_index)
            f(static_cast<int32_t>(static_cast<uint32_t>(key >> 32)), static_cast<int32_t>(static_cast<uint32_t>(key & 0xFFFFFFFFu)), m_cells[cell].ids);
    }
    [[nodiscard]] uint32_t CellCount() const { return m_used; }

private:
    struct Cell { std::vector<uint32_t> ids; };
    static uint64_t Key(int32_t cx, int32_t cy) { return (static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) | static_cast<uint32_t>(cy); }
    tsl::robin_map<uint64_t, uint32_t> m_index;
    std::vector<Cell> m_cells;
    uint32_t m_used = 0;
};
