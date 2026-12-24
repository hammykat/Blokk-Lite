#pragma once
#include "../../common/Scene.hpp"

// Snapshot-based undo/redo. Edits are committed when an interaction ends (drag released, field deactivated),
// so a whole drag is a single undo step.
class History {
public:
    void Reset(const Scene& s);
    bool Commit(const Scene& s, const std::string& label); // returns true if the scene differed from the last state
    bool CanUndo() const { return m_index > 0; }
    bool CanRedo() const { return m_index + 1 < m_stack.size(); }
    std::string UndoLabel() const { return CanUndo() ? m_stack[m_index].label : std::string(); }
    std::string RedoLabel() const { return CanRedo() ? m_stack[m_index + 1].label : std::string(); }
    bool Undo(Scene& s);
    bool Redo(Scene& s);

private:
    struct Snapshot {
        std::vector<Entity> entities;
        EntityId nextId = 1;
        std::string label;
    };
    static void Restore(const Snapshot& snap, Scene& s);

    std::vector<Snapshot> m_stack;
    size_t m_index = 0;
};
