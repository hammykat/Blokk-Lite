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
        for (uint32_t i = 0; i < m_Used; ++i) m_Cells[i].ids.clear();
        m_Used = 0;
        m_Index.clear();
    }

    void Remove(int cx, int cy, uint32_t id) {
        std::vector<uint32_t>* ids_ptr = Find(cx, cy);
        if (ids_ptr == nullptr) return;
        auto& ids = *ids_ptr;

        uint32_t index = UINT32_MAX;
        uint32_t count = static_cast<uint32_t>(ids.size());

        for (uint32_t i = 0; i < count; i++) {
            if (ids[i] == id) {
                index = i;
                break;
            }
        }

        if (index != UINT32_MAX) {
            std::swap(ids[index], ids[count - 1]);
            ids.resize(count - 1);
        }
    }

    void Insert(int32_t cx, int32_t cy, uint32_t id) {
        const uint64_t key = Key(cx, cy);
        auto it = m_Index.find(key);
        if (it == m_Index.end()) {
            if (m_Used == m_Cells.size()) m_Cells.emplace_back();
            m_Cells[m_Used].ids.clear();
            it = m_Index.emplace(key, m_Used++).first;
        }
        m_Cells[it->second].ids.push_back(id);
    }

    [[nodiscard]] std::vector<uint32_t>* Find(int32_t cx, int32_t cy) {
        auto it = m_Index.find(Key(cx, cy));
        return (it == m_Index.end()) ? nullptr : &m_Cells[it->second].ids;
    }

    [[nodiscard]] const std::vector<uint32_t>* Find(int32_t cx, int32_t cy) const {
        auto it = m_Index.find(Key(cx, cy));
        return (it == m_Index.end()) ? nullptr : &m_Cells[it->second].ids;
    }

    template <class F>
    void ForEachCell(F&& f) const {
        for (const auto& [key, cell] : m_Index)
            f(static_cast<int32_t>(static_cast<uint32_t>(key >> 32)), static_cast<int32_t>(static_cast<uint32_t>(key & 0xFFFFFFFFu)), m_Cells[cell].ids);
    }

    [[nodiscard]] uint32_t CellCount() const { return m_Used; }

private:
    struct Cell { std::vector<uint32_t> ids; };
    static uint64_t Key(int32_t cx, int32_t cy) { return (static_cast<uint64_t>(static_cast<uint32_t>(cx)) << 32) | static_cast<uint32_t>(cy); }
    tsl::robin_map<uint64_t, uint32_t> m_Index;
    std::vector<Cell> m_Cells;
    uint32_t m_Used = 0;
};
