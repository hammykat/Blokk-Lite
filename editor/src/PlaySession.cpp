#include "PlaySession.hpp"
#include "Console.hpp"

#include <BlokkLite.hpp>

struct PlaySession::Impl {
    struct Live {
        EntityId id;
        std::unique_ptr<GameObject> object;
    };
    std::unique_ptr<Engine> engine;
    std::vector<Live> live;
};

PlaySession::PlaySession() : m_impl(std::make_unique<Impl>()) {}
PlaySession::~PlaySession() { Stop(); }

bool PlaySession::Active() const { return m_impl->engine != nullptr; }
size_t PlaySession::ObjectCount() const { return m_impl->live.size(); }

bool PlaySession::Start(const Scene& scene, const Project& project, std::string& err) {
    Stop();
    try {
        m_impl->engine = std::make_unique<Engine>(); // sets up audio; throws if no device is available

        for (const AnimationAsset& anim : project.animations) {
            std::vector<fs::path> frames;
            for (const std::string& f : anim.frames) frames.push_back(project.AssetsDir() / PathFromUtf8(f));
            try {
                m_impl->engine->CreateAnimation(frames, anim.name);
            } catch (const std::exception& e) {
                LogWarn(std::format("Animation '{}' skipped: {}", anim.name, e.what()));
            }
        }

        for (const Entity& e : scene.entities) {
            if (!e.active) continue;
            ObjectCreationData data{
                .position = { e.position.x, e.position.y },
                .velocity = { e.velocity.x, e.velocity.y },
                .frameNumber = e.animation.empty() ? UINT32_MAX : static_cast<uint32_t>(std::max(0, e.frame)),
                .animationName = e.animation,
            };
            auto object = std::make_unique<GameObject>(data);
            if (e.hasHitbox) {
                Rect r{ e.hitbox.x, e.hitbox.y, e.hitbox.w, e.hitbox.h };
                object->SetCollisionRect(r);
            }
            m_impl->live.push_back({ e.id, std::move(object) });
        }
    } catch (const std::exception& e) {
        err = e.what();
        Stop();
        return false;
    }
    return true;
}

void PlaySession::Stop() {
    // Objects first (they point into the engine), then the engine itself.
    m_impl->live.clear();
    m_impl->engine.reset();
}

bool PlaySession::Step(float dt) {
    if (!m_impl->engine) return false;
    try {
        m_impl->engine->Update(std::min(dt, 0.1f));
    } catch (const std::exception& e) {
        LogError(std::format("Play mode stopped: {}", e.what()));
        Stop();
        return false;
    }
    return true;
}

void PlaySession::Render(RenderTexture2D target, Color clear) {
    if (!m_impl->engine) return;
    BeginTextureMode(target);
    ClearBackground(clear);
    try {
        m_impl->engine->Render();
    } catch (const std::exception& e) {
        LogError(std::format("Render failed: {}", e.what()));
    }
    EndTextureMode();
}

bool PlaySession::LivePosition(EntityId id, V2& out) const {
    for (const Impl::Live& l : m_impl->live) {
        if (l.id != id) continue;
        const vec2 p = l.object->GetPosition();
        out = { p.x, p.y };
        return true;
    }
    return false;
}
