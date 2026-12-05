#pragma once
#include "Scene.hpp"

#include <memory>

// Runs the scene in a real Blokk Engine instance. The editor's scene is never touched: stopping simply
// destroys the engine and its objects.
class PlaySession {
public:
    PlaySession();
    ~PlaySession();
    PlaySession(const PlaySession&) = delete;
    PlaySession& operator=(const PlaySession&) = delete;

    bool Start(const Scene& scene, const Project& project, std::string& err);
    void Stop();
    bool Active() const;

    bool Step(float dt);                                   // false if the engine threw (session is stopped)
    void Render(RenderTexture2D target, Color clear);      // draws the engine's frame into 'target'
    bool LivePosition(EntityId id, V2& out) const;
    size_t ObjectCount() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
