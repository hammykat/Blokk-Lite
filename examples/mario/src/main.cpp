// BlokkMario: a small Mario-style platformer written only against BlokkLite's public API.
//
//   Arrows / A D ... run          Space / Up / W / Z ... jump (hold for a higher jump)
//   Stomp the Grumps from above, collect every coin, reach the flag.
//   On a touch screen: on-screen buttons appear automatically.
//
// Developer options:   BlokkMario --autoplay            a bot plays the level
//                      BlokkMario --frames N            quit after N frames
//                      BlokkMario --screenshot out.bmp  save the last frame (use with --frames)
//                      BlokkMario --trace               print the player position twice a second
#include <BlokkLite.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace {

// ---- Tuning -------------------------------------------------------------------------------------------------------
constexpr int kTile = 16;
constexpr int kViewW = 400, kViewH = 225;       // logical resolution (the window shows it 3x bigger)
constexpr int kLevelW = 140, kLevelH = 14;      // in tiles
constexpr float kGravity = 1400.0f;
constexpr float kRunSpeed = 120.0f;
constexpr float kJumpSpeed = 440.0f;
constexpr float kGrumpSpeed = 28.0f;
constexpr int kStartLives = 3;

// Collision layers
constexpr uint8_t kLayerWorld = 0, kLayerPlayer = 1, kLayerEnemy = 2, kLayerPickup = 4;

std::filesystem::path AssetPath(const std::string& relative) {
#ifdef __ANDROID__
    return relative; // inside the APK; SDL reads it for us
#else
    static const std::filesystem::path base = [] {
        char* p = SDL_GetBasePath();
        std::filesystem::path b = p ? p : "./";
        if (p) SDL_free(p);
        return b / "assets";
    }();
    return base / relative;
#endif
}

// ---- Game objects -------------------------------------------------------------------------------------------------
enum class Kind { Block, Coin, Flag, Grump, Player };
enum class GrumpState { Walking, Squished };

struct Thing {
    Kind kind = Kind::Block;
    std::unique_ptr<GameObject<ObjectType::Static>> stat;
    std::unique_ptr<GameObject<ObjectType::Dynamic>> dyn;
    float dir = -1.0f;      // grumps: walking direction
    float timer = 0.0f;     // grumps: time left while squished
    GrumpState state = GrumpState::Walking;
    bool dead = false;      // removed at the end of the frame
};

enum class Mode { Playing, Dying, GameOver, Won };

struct Input {
    bool left = false, right = false, jumpHeld = false, jumpPressed = false, confirm = false;
};

class Game {
public:
    explicit Game(Engine& engine) : m_engine(engine) {
        LoadAssets();
        Reset();
    }

    void BeforeUpdate(float dt, const Input& in) {
        HandleContacts();
        switch (m_mode) {
        case Mode::Playing: UpdatePlayer(dt, in); UpdateEnemies(dt); break;
        case Mode::Dying:
            m_modeTimer -= dt;
            if (m_modeTimer <= 0.0f) { if (m_lives > 0) Respawn(); else m_mode = Mode::GameOver; }
            break;
        case Mode::GameOver:
        case Mode::Won:
            if (in.confirm) Reset();
            break;
        }
        UpdateCamera(dt);
        std::erase_if(m_things, [](const std::unique_ptr<Thing>& t) { return t->dead; });
    }

    void DrawHud(bool showTouchButtons) {
        char line[64];
        std::snprintf(line, sizeof line, "COINS %d/%d", m_coins, m_totalCoins);
        m_engine.DrawText(m_font, line, 8, 6);
        std::snprintf(line, sizeof line, "LIVES %d", m_lives);
        m_engine.DrawText(m_font, line, kViewW - 8 - m_engine.MeasureText(m_font, line), 6);

        auto centered = [&](const char* text, float y, SDL_Color color) {
            m_engine.DrawText(m_font, text, std::round((kViewW - m_engine.MeasureText(m_font, text, 2.0f)) * 0.5f), y, 2.0f, color);
        };
        if (m_mode == Mode::Won) {
            centered("YOU WIN!", 80, SDL_Color{ 255, 230, 90, 255 });
            std::snprintf(line, sizeof line, "COINS %d/%d", m_coins, m_totalCoins);
            centered(line, 108, SDL_Color{ 255, 255, 255, 255 });
            m_engine.DrawText(m_font, "PRESS SPACE TO PLAY AGAIN", (kViewW - m_engine.MeasureText(m_font, "PRESS SPACE TO PLAY AGAIN")) * 0.5f, 140);
        }
        else if (m_mode == Mode::GameOver) {
            centered("GAME OVER", 80, SDL_Color{ 255, 110, 90, 255 });
            m_engine.DrawText(m_font, "PRESS SPACE TO TRY AGAIN", (kViewW - m_engine.MeasureText(m_font, "PRESS SPACE TO TRY AGAIN")) * 0.5f, 120);
        }
        if (showTouchButtons) {
            for (const Button& b : Buttons()) {
                m_engine.DrawRect(b.x, b.y, b.w, b.h, SDL_Color{ 255, 255, 255, 60 });
                m_engine.DrawRect(b.x, b.y, b.w, b.h, SDL_Color{ 255, 255, 255, 140 }, false);
                m_engine.DrawText(m_font, b.label, b.x + (b.w - m_engine.MeasureText(m_font, b.label, 2.0f)) * 0.5f, b.y + (b.h - 16.0f) * 0.5f, 2.0f);
            }
        }
    }

    // On-screen buttons for touch screens
    struct Button { float x, y, w, h; const char* label; };
    static std::vector<Button> Buttons() {
        return { { 8, kViewH - 52, 44, 44, "<" }, { 60, kViewH - 52, 44, 44, ">" }, { kViewW - 52, kViewH - 52, 44, 44, "^" } };
    }

    // For the autoplay bot and the tests
    [[nodiscard]] GameObject<ObjectType::Dynamic>* PlayerObject() const { return m_player ? m_player->dyn.get() : nullptr; }
    [[nodiscard]] Mode GetMode() const { return m_mode; }
    [[nodiscard]] int Coins() const { return m_coins; }
    [[nodiscard]] int TotalCoins() const { return m_totalCoins; }
    [[nodiscard]] int Lives() const { return m_lives; }
    [[nodiscard]] int Stomps() const { return m_stomps; }

private:
    // ---- setup ----------------------------------------------------------------------------------------------------
    void LoadAssets() {
        auto anim = [&](const char* name, std::initializer_list<const char*> files, float fps) {
            std::vector<std::filesystem::path> paths;
            for (const char* f : files) paths.push_back(AssetPath(std::string("sprites/") + f + ".png"));
            m_engine.CreateAnimation(paths, name, fps, true);
        };
        anim("PlayerIdle", { "player_idle" }, 1);
        anim("PlayerRun", { "player_run1", "player_run2" }, 10);
        anim("PlayerJump", { "player_jump" }, 1);
        anim("GrumpWalk", { "grump_walk1", "grump_walk2" }, 5);
        anim("GrumpSquish", { "grump_squish" }, 1);
        anim("Coin", { "coin0", "coin1", "coin2", "coin3" }, 8);
        anim("Flag", { "flag" }, 1);
        anim("Ground", { "ground" }, 1);
        anim("Brick", { "brick" }, 1);
        anim("Platform", { "platform" }, 1);

        for (const char* s : { "jump", "coin", "stomp", "die", "win" })
            m_engine.LoadSound(AssetPath(std::string("sounds/") + s + ".wav"), s, 3);

        m_engine.AddParallaxLayer(AssetPath("sprites/bg_sky.png"), vec2(0.1f, 0.0f), vec2(0, 0));
        m_engine.AddParallaxLayer(AssetPath("sprites/bg_hills.png"), vec2(0.35f, 0.0f), vec2(0, 30));
        m_font = m_engine.LoadBitmapFont(AssetPath("sprites/font.png"), 8, 8, 32);

        m_engine.SetClearColor(120, 180, 235);
        m_engine.SetGravity(kGravity);
        m_engine.SetTerminalVelocity(700.0f);
    }

    void Block(int tx, int ty, const char* animation, bool oneWay = false) {
        auto t = std::make_unique<Thing>();
        t->kind = Kind::Block;
        ObjectCreationData cd{ .position = { static_cast<float>(tx * kTile), static_cast<float>(ty * kTile) }, .animationName = animation };
        t->stat = std::make_unique<GameObject<ObjectType::Static>>(cd);
        t->stat->SetCollisionRect(Rect{ 0, 0, 16, oneWay ? 6.0f : 16.0f });
        t->stat->SetOneWay(oneWay);
        t->stat->SetCollisionLayer(kLayerWorld);
        t->stat->SetDrawLayer(2);
        t->stat->SetUserData(t.get());
        m_things.push_back(std::move(t));
    }

    void Coin(int tx, int ty) {
        auto t = std::make_unique<Thing>();
        t->kind = Kind::Coin;
        ObjectCreationData cd{ .position = { static_cast<float>(tx * kTile + 2), static_cast<float>(ty * kTile + 2) }, .animationName = "Coin" };
        t->stat = std::make_unique<GameObject<ObjectType::Static>>(cd);
        t->stat->SetCollisionRect(Rect{ 0, 0, 12, 12 });
        t->stat->SetTrigger(true);
        t->stat->SetCollisionLayer(kLayerPickup);
        t->stat->SetDrawLayer(3);
        t->stat->SetUserData(t.get());
        m_things.push_back(std::move(t));
        ++m_totalCoins;
    }

    void Flag(int tx, int groundRow) {
        auto t = std::make_unique<Thing>();
        t->kind = Kind::Flag;
        ObjectCreationData cd{ .position = { static_cast<float>(tx * kTile), static_cast<float>(groundRow * kTile - 48) }, .animationName = "Flag" };
        t->stat = std::make_unique<GameObject<ObjectType::Static>>(cd);
        t->stat->SetCollisionRect(Rect{ 3, 0, 10, 48 });
        t->stat->SetTrigger(true);
        t->stat->SetCollisionLayer(kLayerPickup);
        t->stat->SetDrawLayer(3);
        t->stat->SetUserData(t.get());
        m_things.push_back(std::move(t));
    }

    void Grump(int tx, int ty) {
        auto t = std::make_unique<Thing>();
        t->kind = Kind::Grump;
        t->dir = (tx % 2 == 0) ? -1.0f : 1.0f;
        ObjectCreationData cd{ .position = { static_cast<float>(tx * kTile), static_cast<float>(ty * kTile) }, .animationName = "GrumpWalk" };
        t->dyn = std::make_unique<GameObject<ObjectType::Dynamic>>(cd);
        t->dyn->SetCollisionRect(Rect{ 2, 4, 12, 12 });
        t->dyn->SetCollisionLayer(kLayerEnemy);
        t->dyn->SetPushable(false); // enemies and the player overlap (that's an event), they never shove each other
        t->dyn->SetDrawLayer(4);
        t->dyn->SetUserData(t.get());
        m_things.push_back(std::move(t));
    }

    void SpawnPlayer() {
        auto t = std::make_unique<Thing>();
        t->kind = Kind::Player;
        ObjectCreationData cd{ .position = { m_spawnX, m_spawnY }, .animationName = "PlayerIdle" };
        t->dyn = std::make_unique<GameObject<ObjectType::Dynamic>>(cd);
        t->dyn->SetCollisionRect(Rect{ 3, 2, 10, 22 });
        t->dyn->SetCollisionLayer(kLayerPlayer);
        t->dyn->SetPushable(false);
        t->dyn->SetDrawLayer(5);
        t->dyn->SetUserData(t.get());
        m_player = t.get();
        m_things.push_back(std::move(t));
    }

    // Builds the whole level. The level is described in code so it is easy to read and tweak.
    void BuildLevel() {
        const int groundRow = 12;
        auto isPit = [](int x) { return (x >= 28 && x < 31) || (x >= 58 && x < 62) || (x >= 90 && x < 93); };
        for (int x = 0; x < kLevelW; ++x) {
            if (isPit(x)) continue;
            Block(x, groundRow, "Ground");
            Block(x, groundRow + 1, "Ground");
        }
        // Floating bricks and one-way platforms (jump up through them, land on top)
        for (int x = 14; x < 18; ++x) Block(x, 9, "Brick");
        for (int x = 22; x < 27; ++x) Block(x, 8, "Platform", true);
        for (int x = 40; x < 45; ++x) Block(x, 9, "Brick");
        for (int x = 50; x < 55; ++x) Block(x, 8, "Platform", true);
        for (int x = 75; x < 80; ++x) Block(x, 8, "Platform", true);
        for (int x = 97; x < 101; ++x) Block(x, 9, "Brick");
        // Stairs up to the flag
        for (int step = 0; step < 4; ++step)
            for (int h = 0; h <= step; ++h) Block(112 + step, groundRow - 1 - h, "Brick");

        // Coins
        for (int x = 8; x < 13; ++x) Coin(x, 11);
        for (int x = 14; x < 18; ++x) Coin(x, 8);
        for (int x = 22; x < 27; ++x) Coin(x, 7);
        Coin(29, 9); Coin(30, 8);
        for (int x = 40; x < 45; ++x) Coin(x, 8);
        for (int x = 50; x < 55; ++x) Coin(x, 7);
        Coin(59, 9); Coin(60, 8);
        for (int x = 75; x < 80; ++x) Coin(x, 7);
        Coin(91, 9);
        for (int x = 97; x < 101; ++x) Coin(x, 8);

        // Enemies
        for (int x : { 20, 36, 47, 66, 82, 105 }) Grump(x, 11);

        Flag(128, groundRow);

        m_spawnX = 3.0f * kTile;
        m_spawnY = 11.0f * kTile - 8.0f;
    }

    void Reset() {
        m_player = nullptr;
        m_things.clear(); // destroys every GameObject, which removes it from the engine
        m_coins = 0; m_totalCoins = 0; m_stomps = 0;
        m_lives = kStartLives;
        m_mode = Mode::Playing;
        BuildLevel();
        SpawnPlayer();
        m_cameraX = m_spawnX;
        m_engine.SetCameraZoom(1.0f);
    }

    void Respawn() {
        m_player->dyn->SetPosition(vec2(m_spawnX, m_spawnY));
        m_player->dyn->SetVelocity(vec2(0, 0));
        m_player->dyn->SetCollisionMask(kAllLayers);
        m_invulnerable = 1.5f;
        m_mode = Mode::Playing;
    }

    // ---- gameplay ---------------------------------------------------------------------------------------------------
    void Sfx(const char* name) { m_engine.PlaySoundEffect(name, 80.0f); }

    void Kill() {
        if (m_mode != Mode::Playing) return;
        --m_lives;
        m_mode = Mode::Dying;
        m_modeTimer = 1.4f;
        m_player->dyn->SetVelocity(vec2(0, -300));
        m_player->dyn->SetCollisionMask(0); // ghost through the world and fall out of the level
        Sfx("die");
    }

    // Reads what happened during the last Update()
    void HandleContacts() {
        if (!m_player || m_mode != Mode::Playing) return;
        const ObjectID playerId = m_player->dyn->GetID();
        for (const ContactEvent& c : m_engine.GetContactEvents()) {
            if (c.idA != playerId || c.solid) continue;
            if (c.typeB == ObjectType::Static) {
                auto* other = m_engine.GetStaticObject(c.idB);
                if (!other) continue;
                auto* thing = static_cast<Thing*>(other->GetUserData());
                if (!thing || thing->dead) continue;
                if (thing->kind == Kind::Coin) {
                    thing->dead = true;
                    ++m_coins;
                    Sfx("coin");
                }
                else if (thing->kind == Kind::Flag) {
                    m_mode = Mode::Won;
                    m_player->dyn->SetVelocity(vec2(0, 0));
                    Sfx("win");
                    return;
                }
            }
            else {
                auto* other = m_engine.GetDynamicObject(c.idB);
                if (!other) continue;
                auto* thing = static_cast<Thing*>(other->GetUserData());
                if (!thing || thing->kind != Kind::Grump || thing->state != GrumpState::Walking) continue;

                const vec2 pp = m_player->dyn->GetPosition();
                const vec2 ep = other->GetPosition();
                const float playerBottom = pp.y + 24.0f;
                const float grumpTop = ep.y + 4.0f;
                if (m_player->dyn->GetVelocity().y > 0.0f && playerBottom - grumpTop < 10.0f) {
                    // Stomped!
                    thing->state = GrumpState::Squished;
                    thing->timer = 0.5f;
                    other->SetAnimation("GrumpSquish");
                    other->SetVelocity(vec2(0, 0));
                    other->SetCollisionMask(0);
                    m_player->dyn->SetVelocity(vec2(m_player->dyn->GetVelocity().x, -260.0f));
                    ++m_stomps;
                    Sfx("stomp");
                }
                else if (m_invulnerable <= 0.0f) {
                    Kill();
                    return;
                }
            }
        }
    }

    void UpdatePlayer(float dt, const Input& in) {
        auto& p = *m_player->dyn;
        m_invulnerable = std::max(0.0f, m_invulnerable - dt);
        p.SetVisible(m_invulnerable <= 0.0f || static_cast<int>(m_invulnerable * 20.0f) % 2 == 0); // blink while invulnerable

        vec2 v = p.GetVelocity();
        const bool onGround = p.IsOnGround();

        // Horizontal movement with a little acceleration
        const float target = (in.right ? 1.0f : 0.0f) * kRunSpeed - (in.left ? 1.0f : 0.0f) * kRunSpeed;
        const float accel = (onGround ? 1100.0f : 700.0f) * dt;
        if (v.x < target) v.x = std::min(target, v.x + accel);
        else if (v.x > target) v.x = std::max(target, v.x - accel);
        if (in.right && !in.left) p.SetFlipX(false);
        if (in.left && !in.right) p.SetFlipX(true);

        // Jumping: a short grace period after leaving a ledge (coyote time) and for a press just before landing
        m_coyote = onGround ? 0.1f : m_coyote - dt;
        m_jumpBuffer = in.jumpPressed ? 0.1f : m_jumpBuffer - dt;
        if (m_jumpBuffer > 0.0f && m_coyote > 0.0f) {
            v.y = -kJumpSpeed;
            m_jumpBuffer = 0.0f;
            m_coyote = 0.0f;
            m_jumpCut = false;
            Sfx("jump");
        }
        // Letting go of the button early cuts the jump short
        if (!in.jumpHeld && v.y < -120.0f && !m_jumpCut) { v.y *= 0.5f; m_jumpCut = true; }

        p.SetVelocity(v);

        if (!onGround) p.SetAnimation("PlayerJump");
        else if (std::abs(v.x) > 8.0f) p.SetAnimation("PlayerRun");
        else p.SetAnimation("PlayerIdle");

        if (p.GetPosition().y > kLevelH * kTile + 40.0f) Kill(); // fell into a pit
    }

    void UpdateEnemies(float dt) {
        for (auto& t : m_things) {
            if (t->kind != Kind::Grump) continue;
            auto& g = *t->dyn;
            if (t->state == GrumpState::Squished) {
                t->timer -= dt;
                if (t->timer <= 0.0f) t->dead = true;
                continue;
            }
            const vec2 pos = g.GetPosition();
            const float left = pos.x + 2.0f, right = pos.x + 14.0f, bottom = pos.y + 16.0f;

            // Turn around at walls and at the edge of a ledge
            bool turn = (t->dir > 0.0f && (g.GetContacts() & ContactRight)) || (t->dir < 0.0f && (g.GetContacts() & ContactLeft));
            if (g.IsOnGround()) {
                const float probeX = t->dir > 0.0f ? right + 1.0f : left - 2.0f;
                if (!m_engine.OverlapsSolid(Rect{ probeX, bottom + 1.0f, 1.0f, 3.0f })) turn = true;
            }
            if (turn) t->dir = -t->dir;
            g.SetFlipX(t->dir > 0.0f);
            g.SetVelocity(vec2(t->dir * kGrumpSpeed, g.GetVelocity().y));
            if (pos.y > kLevelH * kTile + 80.0f) t->dead = true;
        }
    }

    void UpdateCamera(float dt) {
        if (!m_player) return;
        const float targetX = std::clamp(m_player->dyn->GetPosition().x + 8.0f, kViewW * 0.5f, kLevelW * kTile - kViewW * 0.5f);
        m_cameraX += (targetX - m_cameraX) * std::min(1.0f, dt * 8.0f);
        m_engine.SetCameraPosition(vec2(std::round(m_cameraX), kViewH * 0.5f));
    }

    Engine& m_engine;
    std::vector<std::unique_ptr<Thing>> m_things;
    Thing* m_player = nullptr;
    uint32_t m_font = 0;
    Mode m_mode = Mode::Playing;
    float m_modeTimer = 0.0f;
    int m_coins = 0, m_totalCoins = 0, m_lives = kStartLives, m_stomps = 0;
    float m_spawnX = 0, m_spawnY = 0, m_cameraX = 0;
    float m_coyote = 0, m_jumpBuffer = 0, m_invulnerable = 0;
    bool m_jumpCut = false;
};

// A tiny bot: runs right, jumps over pits, walls and Grumps. Used by --autoplay to prove the level can be finished.
void AutoplayBot(Engine& engine, Game& game) {
    auto* p = game.PlayerObject();
    if (!p) return;
    engine.SetKeyState(SDL_SCANCODE_RIGHT, true);
    if (game.GetMode() == Mode::Won || game.GetMode() == Mode::GameOver) {
        engine.SetKeyState(SDL_SCANCODE_SPACE, true);
        return;
    }
    const vec2 pos = p->GetPosition();
    const float feet = pos.y + 24.0f;
    bool jump = false;
    if (p->IsOnGround()) {
        const bool wall = engine.OverlapsSolid(Rect{ pos.x + 14.0f, pos.y + 4.0f, 6.0f, 16.0f });
        const bool pit = !engine.OverlapsSolid(Rect{ pos.x + 16.0f, feet + 1.0f, 2.0f, 4.0f }) && !engine.OverlapsSolid(Rect{ pos.x + 24.0f, feet + 1.0f, 2.0f, 4.0f });
        std::vector<GameObject<ObjectType::Dynamic>*> near;
        engine.QueryDynamic(Rect{ pos.x + 14.0f, pos.y, 34.0f, 24.0f }, 1u << kLayerEnemy, near);
        jump = wall || pit || !near.empty();
    }
    if (!p->IsOnGround() && p->GetVelocity().y < 0.0f) jump = true; // hold the button while rising, like a player: a short tap is a short hop
    engine.SetKeyState(SDL_SCANCODE_SPACE, jump);
}

bool SaveScreenshot(SDL_Renderer* renderer, const char* path) {
    int w = 0, h = 0;
    SDL_GetRendererOutputSize(renderer, &w, &h);
    SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surface) return false;
    SDL_RenderReadPixels(renderer, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch);
    const bool ok = SDL_SaveBMP(surface, path) == 0;
    SDL_FreeSurface(surface);
    return ok;
}

} // namespace

int main(int argc, char** argv) {
    bool autoplay = false;
    int maxFrames = -1;
    const char* screenshot = nullptr;
    bool trace = false;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--autoplay")) autoplay = true;
        else if (!std::strcmp(argv[i], "--frames") && i + 1 < argc) maxFrames = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--trace")) trace = true;
        else if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) screenshot = argv[++i];
    }

    try {
        EngineConfig config;
        config.title = "Blokk Mario";
        config.width = kViewW;
        config.height = kViewH;
        config.windowWidth = kViewW * 3;
        config.windowHeight = kViewH * 3;
        if (autoplay || maxFrames >= 0) { config.fixedDeltaTime = 1.0f / 60.0f; config.vsync = false; } // deterministic
        Engine engine(config);
        Game game(engine);

        bool touchSeen = false;
        int frame = 0;
        while (true) {
            const bool running = engine.ExecuteFrame(
                [&] { game.DrawHud(touchSeen); },
                [&](float dt) {
                    if (autoplay) AutoplayBot(engine, game);

                    // Keyboard and touch both feed the same Input
                    Input in;
                    in.left = engine.IsKeyDown(SDL_SCANCODE_LEFT) || engine.IsKeyDown(SDL_SCANCODE_A);
                    in.right = engine.IsKeyDown(SDL_SCANCODE_RIGHT) || engine.IsKeyDown(SDL_SCANCODE_D);
                    in.jumpHeld = engine.IsKeyDown(SDL_SCANCODE_SPACE) || engine.IsKeyDown(SDL_SCANCODE_UP) || engine.IsKeyDown(SDL_SCANCODE_W) || engine.IsKeyDown(SDL_SCANCODE_Z);
                    in.jumpPressed = engine.IsKeyPressed(SDL_SCANCODE_SPACE) || engine.IsKeyPressed(SDL_SCANCODE_UP) || engine.IsKeyPressed(SDL_SCANCODE_W) || engine.IsKeyPressed(SDL_SCANCODE_Z);
                    in.confirm = engine.IsKeyPressed(SDL_SCANCODE_SPACE) || engine.IsKeyPressed(SDL_SCANCODE_RETURN);

                    static bool jumpWasTouched = false;
                    bool jumpTouched = false;
                    for (const TouchPoint& t : engine.GetTouches()) {
                        touchSeen = true;
                        const auto buttons = Game::Buttons();
                        for (size_t i = 0; i < buttons.size(); ++i) {
                            const auto& b = buttons[i];
                            if (t.x < b.x || t.x > b.x + b.w || t.y < b.y || t.y > b.y + b.h) continue;
                            if (i == 0) in.left = true;
                            if (i == 1) in.right = true;
                            if (i == 2) { in.jumpHeld = true; jumpTouched = true; }
                        }
                        in.confirm = true;
                    }
                    if (jumpTouched && !jumpWasTouched) in.jumpPressed = true;
                    jumpWasTouched = jumpTouched;

                    game.BeforeUpdate(dt, in);
                });
            if (!running) break;
            ++frame;
            if (autoplay && game.GetMode() == Mode::Won) break; // the bot finished the level
            if (trace && frame % 30 == 0 && game.PlayerObject()) {
                const vec2 p = game.PlayerObject()->GetPosition();
                std::printf("frame %d: x=%.1f y=%.1f coins=%d lives=%d mode=%d\n", frame, p.x, p.y, game.Coins(), game.Lives(), static_cast<int>(game.GetMode()));
            }
            if (maxFrames >= 0 && frame >= maxFrames) break;
        }

        if (screenshot && !SaveScreenshot(engine.GetRenderer(), screenshot)) std::fprintf(stderr, "could not save screenshot\n");
        if (autoplay) {
            std::printf("autoplay finished after %d frames (%.1f s): %s, coins=%d/%d, stomps=%d, lives=%d\n", frame, frame / 60.0, game.GetMode() == Mode::Won ? "LEVEL COMPLETE" : "not finished", game.Coins(), game.TotalCoins(), game.Stomps(), game.Lives());
            return game.GetMode() == Mode::Won ? 0 : 2;
        }
    }
    catch (const std::exception& e) {
        std::fprintf(stderr, "Fatal error: %s\n", e.what());
        return 1;
    }
    return 0;
}
