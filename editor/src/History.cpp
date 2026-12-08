#include "History.hpp"

namespace {
constexpr size_t kMaxSteps = 256;
}

void History::Reset(const Scene& s) {
    m_stack.clear();
    m_stack.push_back({ s.entities, s.nextId, "Initial State" });
    m_index = 0;
}

bool History::Commit(const Scene& s, const std::string& label) {
    if (m_stack.empty()) { Reset(s); return false; }
    const Snapshot& top = m_stack[m_index];
    if (top.nextId == s.nextId && top.entities == s.entities) return false;
    m_stack.resize(m_index + 1); // drop redo branch
    m_stack.push_back({ s.entities, s.nextId, label });
    ++m_index;
    if (m_stack.size() > kMaxSteps) {
        m_stack.erase(m_stack.begin());
        --m_index;
    }
    return true;
}

void History::Restore(const Snapshot& snap, Scene& s) {
    s.entities = snap.entities;
    s.nextId = snap.nextId;
}

bool History::Undo(Scene& s) {
    if (!CanUndo()) return false;
    --m_index;
    Restore(m_stack[m_index], s);
    return true;
}

bool History::Redo(Scene& s) {
    if (!CanRedo()) return false;
    ++m_index;
    Restore(m_stack[m_index], s);
    return true;
}
