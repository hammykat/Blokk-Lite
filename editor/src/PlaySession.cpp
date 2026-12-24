#include "PlaySession.hpp"
#include "Console.hpp"

#include <BlokkLite.hpp>

struct PlaySession::Impl {
    template <ObjectType T>
    struct Live { EntityId id; std::unique_ptr<GameObject<T>> object; };

    std::unique_ptr<Engine> engine;
    std::vector<Live<ObjectType::Static>> liveStatic;
    std::vector<Live<ObjectType::Dynamic>> liveDynamic;
};

PlaySession::PlaySession() : m_impl(std::make_unique<Impl>()) {}
PlaySession::~PlaySession() { Stop(); }

bool PlaySession::Active() const { return m_impl->engine != nullptr; }
size_t PlaySession::ObjectCount() const { return m_impl->liveStatic.size() + m_impl->liveDynamic.size(); }

namespace {
Rect ToRect(const HitBox& h) { return Rect{ static_cast<float>(h.x), static_cast<float>(h.y), static_cast<float>(h.w), static_cast<float>(h.h) }; }

template <ObjectType T>
void ConfigureCommon(GameObject<T>& obj, const Entity& e) {
    if (e.hasHitbox) {
        Rect r = ToRect(e.hitbox);
        obj.SetCollisionRect(r);
        obj.SetTrigger(e.trigger);
        obj.SetCollisionLayer(static_cast<uint8_t>(e.layer));
    }
    obj.SetFlipX(e.flipX);
    obj.SetDrawLayer(static_cast<uint8_t>(e.drawLayer));
}
} // namespace

bool PlaySession::Start(const Scene& scene, const Project& project, SDL_Renderer* renderer, std::string& err) {
    Stop();
    try {
        m_impl->engine = std::make_unique<Engine>(renderer, project.settings.width, project.settings.height);
        // The editor's scenes are authored with world (0,0) at the top-left, like the original engine; match that
        // by centering the camera on the middle of the game area instead of on world (0,0).
        m_impl->engine->SetCameraPosition(vec2(static_cast<float>(project.settings.width) * 0.5f, static_cast<float>(project.settings.height) * 0.5f));
        m_impl->engine->SetGravity(project.settings.gravity);
        m_impl->engine->SetTerminalVelocity(project.settings.terminalVelocity);

        for (const AnimationAsset& anim : project.animations) {
            std::vector<fs::path> frames;
            for (const std::string& f : anim.frames) frames.push_back(project.AssetsDir() / PathFromUtf8(f));
            try {
                m_impl->engine->CreateAnimation(frames, anim.name, anim.fps, anim.loop);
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
            if (e.body == BodyType::Dynamic) {
                auto object = std::make_unique<GameObject<ObjectType::Dynamic>>(data);
                object->SetGravityScale(e.gravityScale);
                ConfigureCommon(*object, e);
                m_impl->liveDynamic.push_back({ e.id, std::move(object) });
            } else {
                auto object = std::make_unique<GameObject<ObjectType::Static>>(data);
                object->SetOneWay(e.oneWay);
                ConfigureCommon(*object, e);
                m_impl->liveStatic.push_back({ e.id, std::move(object) });
            }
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
    m_impl->liveStatic.clear();
    m_impl->liveDynamic.clear();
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

void PlaySession::Render(SDL_Texture* target, Color clear) {
    if (!m_impl->engine) return;
    m_impl->engine->SetClearColor(clear.r, clear.g, clear.b, clear.a);
    try {
        m_impl->engine->RenderTo(target);
    } catch (const std::exception& e) {
        LogError(std::format("Render failed: {}", e.what()));
    }
}

bool PlaySession::LivePosition(EntityId id, V2& out) const {
    for (const auto& l : m_impl->liveDynamic) {
        if (l.id != id) continue;
        const vec2 p = l.object->GetPosition();
        out = { p.x, p.y };
        return true;
    }
    for (const auto& l : m_impl->liveStatic) {
        if (l.id != id) continue;
        const vec2 p = l.object->GetPosition();
        out = { p.x, p.y };
        return true;
    }
    return false;
}
