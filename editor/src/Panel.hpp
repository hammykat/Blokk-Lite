#pragma once
#include "Common.hpp"

#include <memory>

class EditorState;

// A dockable editor window. Each panel is a thin view over EditorState.
class Panel {
public:
    explicit Panel(const char* title) : m_title(title) {}
    virtual ~Panel() = default;
    virtual void Draw(EditorState& state) = 0;
    const char* Title() const { return m_title; }

    bool open = true;

protected:
    const char* m_title;
};

std::unique_ptr<Panel> MakeHierarchyPanel();
std::unique_ptr<Panel> MakeInspectorPanel();
std::unique_ptr<Panel> MakeSceneView();
std::unique_ptr<Panel> MakeGameView();
std::unique_ptr<Panel> MakeProjectPanel();
std::unique_ptr<Panel> MakeConsolePanel();
std::unique_ptr<Panel> MakeAnimationPanel();
