#include "../EditorState.hpp"
#include "../Panel.hpp"
#include "../Draw.hpp"
#include "../Renderer.hpp"
#include "../Theme.hpp"
#include "../Widgets.hpp"

namespace {

constexpr int kChunkSize = 512; // the engine's collision chunk size

struct ViewCam {
    float x = 0, y = 0, zoom = 1;
};

enum class Hit { None, MoveFree, MoveX, MoveY, HitHandle, HitBody };
struct GizmoHit {
    Hit kind = Hit::None;
    int handle = -1; // hitbox handle 0..7: TL, T, TR, R, BR, B, BL, L
};

class SceneView final : public Panel {
public:
    SceneView() : Panel("Scene") {}
    ~SceneView() override {
        if (m_rt.handle) DestroyTexture(m_rt);
    }

    void Draw(EditorState& st) override {
        if (!open) return;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        const bool visible = ImGui::Begin(m_title, &open, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        if (visible) {
            DrawStrip(st);
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const int w = static_cast<int>(avail.x), h = static_cast<int>(avail.y);
            if (w >= 16 && h >= 16) {
                EnsureTarget(st, w, h);
                m_origin = ImGui::GetCursorScreenPos();
                m_size = ImVec2(static_cast<float>(w), static_cast<float>(h));
                if (!m_camInit) { FitGame(st); m_camInit = true; }

                // Interaction first, so the texture below already reflects this frame's camera.
                ImGui::InvisibleButton("##viewport", m_size,
                    ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonMiddle | ImGuiButtonFlags_MouseButtonRight);
                ProcessRequests(st);
                HandleInput(st);

                RenderTarget(st, w, h);
                ImGui::SetCursorScreenPos(m_origin);
                ImGui::Image(reinterpret_cast<ImTextureID>(m_rt.handle), ImVec2(static_cast<float>(w), static_cast<float>(h)));
                HandleDrop(st);
                DrawOverlay(st);
            }
        }
        ImGui::End();
    }

private:
    // ---- coordinates -----------------------------------------------------------------------------
    ImVec2 WorldToScreen(float wx, float wy) const {
        return ImVec2(m_origin.x + m_size.x * 0.5f + (wx - m_cam.x) * m_cam.zoom,
                      m_origin.y + m_size.y * 0.5f + (wy - m_cam.y) * m_cam.zoom);
    }
    Vector2 ScreenToWorld(ImVec2 s) const {
        return Vector2{ (s.x - m_origin.x - m_size.x * 0.5f) / m_cam.zoom + m_cam.x,
                        (s.y - m_origin.y - m_size.y * 0.5f) / m_cam.zoom + m_cam.y };
    }

    void EnsureTarget(EditorState& st, int w, int h) {
        if (m_rt.handle && m_rt.width == w && m_rt.height == h) return;
        if (m_rt.handle) DestroyTexture(m_rt);
        SDL_Texture* handle = SDL_CreateTexture(st.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, w, h);
        m_rt = Texture{ handle, w, h };
    }

    // Texture-local point/rect: the same relation as WorldToScreen minus the ImGui window's own on-screen origin,
    // since the render target's (0,0) sits where the panel's widget begins.
    ImVec2 ToTargetPoint(float wx, float wy) const {
        const ImVec2 s = WorldToScreen(wx, wy);
        return ImVec2(s.x - m_origin.x, s.y - m_origin.y);
    }
    Rectangle ToTargetRect(Rectangle r) const {
        const ImVec2 a = ToTargetPoint(r.x, r.y);
        return Rectangle{ a.x, a.y, r.width * m_cam.zoom, r.height * m_cam.zoom };
    }

    void FitGame(const EditorState& st) {
        const float gw = static_cast<float>(st.project.settings.width), gh = static_cast<float>(st.project.settings.height);
        m_cam.x = gw * 0.5f;
        m_cam.y = gh * 0.5f;
        m_cam.zoom = std::clamp(std::min(m_size.x / (gw * 1.15f), m_size.y / (gh * 1.15f)), 0.05f, 8.0f);
    }

    void ProcessRequests(EditorState& st) {
        if (st.fitRequest) {
            FitGame(st);
            st.fitRequest = false;
        }
        if (st.frameRequest) {
            if (const Entity* e = st.scene.Find(st.frameRequest)) {
                const Rectangle b = Renderer::EntityBounds(st, *e);
                m_cam.x = b.x + b.width * 0.5f;
                m_cam.y = b.y + b.height * 0.5f;
            }
            st.frameRequest = 0;
        }
    }

    // ---- toolbar strip ---------------------------------------------------------------------------
    void DrawStrip(EditorState& st) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, Theme::V4(Theme::kToolbar));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Theme::S(8), Theme::S(4)));
        ImGui::BeginChild("##sceneStrip", ImVec2(0, Theme::S(28)), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();

        if (ImGui::Button("Gizmos")) ImGui::OpenPopup("##gizmos");
        if (ImGui::BeginPopup("##gizmos")) {
            ImGui::Checkbox("Grid", &st.view.grid);
            ImGui::Checkbox("Hitboxes", &st.view.hitboxes);
            ImGui::Checkbox("Game bounds", &st.view.gameBounds);
            ImGui::Checkbox("Collision chunks (512 px)", &st.view.chunks);
            ImGui::EndPopup();
        }
        ImGui::SameLine();
        ImGui::Checkbox("Snap", &st.view.snap);
        UI::Tooltip("Snap to grid. Hold Ctrl while dragging to toggle.");
        ImGui::SameLine();
        ImGui::SetNextItemWidth(Theme::S(72));
        if (ImGui::DragInt("##grid", &st.project.settings.gridSize, 0.5f, 1, 1024, "%d px")) {
            st.project.settings.gridSize = std::max(1, st.project.settings.gridSize);
            st.projectDirty = true;
        }
        UI::Tooltip("Grid size");

        const float fitW = ImGui::CalcTextSize("Fit").x + ImGui::GetStyle().FramePadding.x * 2.0f;
        ImGui::SameLine(ImGui::GetWindowWidth() - fitW - Theme::S(8));
        if (ImGui::Button("Fit")) st.fitRequest = true;
        UI::Tooltip("Frame the game area");
        ImGui::EndChild();
    }

    // ---- input -----------------------------------------------------------------------------------
    void HandleInput(EditorState& st) {
        ImGuiIO& io = ImGui::GetIO();
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        m_hovered = hovered;
        st.viewCenter = V2{ std::round(m_cam.x), std::round(m_cam.y) };

        if (hovered && io.MouseWheel != 0.0f) {
            const Vector2 before = ScreenToWorld(io.MousePos);
            m_cam.zoom = std::clamp(m_cam.zoom * std::pow(1.15f, io.MouseWheel), 0.05f, 40.0f);
            const Vector2 after = ScreenToWorld(io.MousePos);
            m_cam.x += before.x - after.x;
            m_cam.y += before.y - after.y;
        }

        const bool panModifier = io.KeyAlt || ImGui::IsKeyDown(ImGuiKey_Space);
        const bool leftDown = ImGui::IsMouseDown(ImGuiMouseButton_Left);
        const bool panning = active && (ImGui::IsMouseDown(ImGuiMouseButton_Middle) || ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
                                        (leftDown && (st.tool == Tool::Hand || panModifier)));
        if (panning) {
            m_cam.x -= io.MouseDelta.x / m_cam.zoom;
            m_cam.y -= io.MouseDelta.y / m_cam.zoom;
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }

        if (hovered && !io.WantTextInput && st.selected && ImGui::IsKeyPressed(ImGuiKey_F, false)) st.frameRequest = st.selected;

        const bool editable = st.IsEditable();
        if (hovered && editable && !panning && !panModifier && st.tool != Tool::Hand && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            BeginInteraction(st, io.MousePos);

        if (m_drag != Hit::None) {
            if (!active || !leftDown || !editable) m_drag = Hit::None;
            else UpdateDrag(st, io);
        } else if (hovered && editable && !panning && st.tool != Tool::Hand) {
            if (const Entity* e = st.Selected()) {
                const GizmoHit h = TestGizmo(st, *e, io.MousePos);
                if (h.kind == Hit::HitHandle) ImGui::SetMouseCursor(HandleCursor(h.handle));
                else if (h.kind != Hit::None && h.kind != Hit::HitBody) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
            }
        }
    }

    static ImGuiMouseCursor HandleCursor(int handle) {
        switch (handle) {
        case 0: case 4: return ImGuiMouseCursor_ResizeNWSE;
        case 2: case 6: return ImGuiMouseCursor_ResizeNESW;
        case 1: case 5: return ImGuiMouseCursor_ResizeNS;
        default: return ImGuiMouseCursor_ResizeEW;
        }
    }

    static bool PointInRect(Vector2 p, Rectangle r) { return p.x >= r.x && p.x <= r.x + r.width && p.y >= r.y && p.y <= r.y + r.height; }

    EntityId Pick(const EditorState& st, Vector2 world) const {
        for (size_t i = st.scene.entities.size(); i-- > 0;) {
            const Entity& e = st.scene.entities[i];
            if (PointInRect(world, Renderer::EntityBounds(st, e))) return e.id;
        }
        return 0;
    }

    // Screen-space rectangle of the selected entity's hitbox.
    void HitboxScreenRect(const Entity& e, ImVec2& a, ImVec2& b) const {
        a = WorldToScreen(e.position.x + static_cast<float>(e.hitbox.x), e.position.y + static_cast<float>(e.hitbox.y));
        b = WorldToScreen(e.position.x + static_cast<float>(e.hitbox.x + e.hitbox.w), e.position.y + static_cast<float>(e.hitbox.y + e.hitbox.h));
    }

    static ImVec2 HandlePoint(int i, ImVec2 a, ImVec2 b) {
        const float mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f;
        switch (i) {
        case 0: return ImVec2(a.x, a.y);
        case 1: return ImVec2(mx, a.y);
        case 2: return ImVec2(b.x, a.y);
        case 3: return ImVec2(b.x, my);
        case 4: return ImVec2(b.x, b.y);
        case 5: return ImVec2(mx, b.y);
        case 6: return ImVec2(a.x, b.y);
        default: return ImVec2(a.x, my);
        }
    }

    GizmoHit TestGizmo(const EditorState& st, const Entity& e, ImVec2 mouse) const {
        GizmoHit hit;
        if (st.tool == Tool::Move) {
            const ImVec2 p = WorldToScreen(e.position.x, e.position.y);
            const float dx = mouse.x - p.x, dy = mouse.y - p.y;
            const float len = Theme::S(64), tol = Theme::S(6);
            if (std::abs(dx) <= Theme::S(7) && std::abs(dy) <= Theme::S(7)) hit.kind = Hit::MoveFree;
            else if (dx >= Theme::S(8) && dx <= len + Theme::S(10) && std::abs(dy) <= tol) hit.kind = Hit::MoveX;
            else if (dy <= -Theme::S(8) && dy >= -(len + Theme::S(10)) && std::abs(dx) <= tol) hit.kind = Hit::MoveY; // arrow points up
        } else if (st.tool == Tool::Hitbox && e.hasHitbox) {
            ImVec2 a, b;
            HitboxScreenRect(e, a, b);
            for (int i = 0; i < 8; ++i) {
                const ImVec2 hp = HandlePoint(i, a, b);
                if (std::max(std::abs(mouse.x - hp.x), std::abs(mouse.y - hp.y)) <= Theme::S(7)) {
                    hit.kind = Hit::HitHandle;
                    hit.handle = i;
                    return hit;
                }
            }
            if (mouse.x >= a.x && mouse.x <= b.x && mouse.y >= a.y && mouse.y <= b.y) hit.kind = Hit::HitBody;
        }
        return hit;
    }

    void BeginInteraction(EditorState& st, ImVec2 mouse) {
        m_startMouse = ScreenToWorld(mouse);
        if (Entity* e = st.Selected()) {
            const GizmoHit h = TestGizmo(st, *e, mouse);
            if (h.kind != Hit::None) {
                m_drag = h.kind;
                m_handle = h.handle;
                m_startPos = e->position;
                m_startBox = e->hitbox;
                return;
            }
        }
        const EntityId hit = Pick(st, m_startMouse);
        st.selected = hit;
        if (hit && st.tool == Tool::Move) {
            m_drag = Hit::MoveFree;
            m_startPos = st.scene.Find(hit)->position;
        }
    }

    void UpdateDrag(EditorState& st, const ImGuiIO& io) {
        Entity* e = st.Selected();
        if (!e) { m_drag = Hit::None; return; }
        const Vector2 now = ScreenToWorld(io.MousePos);
        const float dx = now.x - m_startMouse.x, dy = now.y - m_startMouse.y;
        const bool snap = st.view.snap != io.KeyCtrl;
        const float g = static_cast<float>(std::max(1, st.project.settings.gridSize));
        auto sv = [&](float v) { return snap ? std::round(v / g) * g : v; };
        auto di = [&](float v) { return static_cast<int>(std::lround(snap ? std::round(v / g) * g : v)); };

        switch (m_drag) {
        case Hit::MoveFree:
            e->position = V2{ sv(m_startPos.x + dx), sv(m_startPos.y + dy) };
            st.MarkEdited("Move Entity");
            break;
        case Hit::MoveX:
            e->position.x = sv(m_startPos.x + dx);
            st.MarkEdited("Move Entity");
            break;
        case Hit::MoveY:
            e->position.y = sv(m_startPos.y + dy);
            st.MarkEdited("Move Entity");
            break;
        case Hit::HitBody:
            e->hitbox.x = m_startBox.x + di(dx);
            e->hitbox.y = m_startBox.y + di(dy);
            st.MarkEdited("Move Hitbox");
            break;
        case Hit::HitHandle: {
            HitBox b = m_startBox;
            const int ix = di(dx), iy = di(dy);
            const bool left = m_handle == 0 || m_handle == 6 || m_handle == 7;
            const bool right = m_handle == 2 || m_handle == 3 || m_handle == 4;
            const bool top = m_handle == 0 || m_handle == 1 || m_handle == 2;
            const bool bottom = m_handle == 4 || m_handle == 5 || m_handle == 6;
            if (left) { b.x += ix; b.w -= ix; }
            if (right) b.w += ix;
            if (top) { b.y += iy; b.h -= iy; }
            if (bottom) b.h += iy;
            if (b.w < 1) { if (left) b.x = m_startBox.x + m_startBox.w - 1; b.w = 1; }
            if (b.h < 1) { if (top) b.y = m_startBox.y + m_startBox.h - 1; b.h = 1; }
            e->hitbox = b;
            st.MarkEdited("Resize Hitbox");
            break;
        }
        default: break;
        }
    }

    void HandleDrop(EditorState& st) {
        if (!ImGui::BeginDragDropTarget()) return;
        if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("BLOKK_ASSET")) {
            const std::string rel(static_cast<const char*>(pl->Data));
            if (st.IsEditable() && AssetRegistry::Classify(PathFromUtf8(rel)) == AssetKind::Image) {
                const std::string anim = st.EnsureAnimationForImage(rel);
                const Vector2 w = ScreenToWorld(ImGui::GetIO().MousePos);
                float hw = 0, hh = 0;
                if (const Texture* t = st.assets.GetTexture(rel)) { hw = static_cast<float>(t->width) * 0.5f; hh = static_cast<float>(t->height) * 0.5f; }
                V2 pos{ w.x - hw, w.y - hh };
                if (st.view.snap) {
                    const float g = static_cast<float>(std::max(1, st.project.settings.gridSize));
                    pos = V2{ std::round(pos.x / g) * g, std::round(pos.y / g) * g };
                }
                Entity& e = st.CreateEntity(pos, PathFromUtf8(rel).stem().string());
                e.animation = anim;
            }
        }
        ImGui::EndDragDropTarget();
    }

    // ---- rendering -------------------------------------------------------------------------------
    void DrawGridLines(SDL_Renderer* renderer, float x0, float y0, float x1, float y1, float zoom, int grid) const {
        float step = static_cast<float>(std::max(1, grid));
        while (step * zoom < 10.0f) step *= 2.0f;
        const int ix0 = static_cast<int>(std::floor(x0 / step)), ix1 = static_cast<int>(std::ceil(x1 / step));
        const int iy0 = static_cast<int>(std::floor(y0 / step)), iy1 = static_cast<int>(std::ceil(y1 / step));
        if (ix1 - ix0 > 800 || iy1 - iy0 > 800) return;
        auto color = [](int i) {
            if (i == 0) return Color{ 255, 255, 255, 46 };
            return (((i % 4) + 4) % 4 == 0) ? Color{ 255, 255, 255, 24 } : Color{ 255, 255, 255, 11 };
        };
        for (int i = ix0; i <= ix1; ++i) {
            const ImVec2 a = ToTargetPoint(i * step, y0), b = ToTargetPoint(i * step, y1);
            SdlDraw::Line(renderer, a.x, a.y, b.x, b.y, color(i));
        }
        for (int i = iy0; i <= iy1; ++i) {
            const ImVec2 a = ToTargetPoint(x0, i * step), b = ToTargetPoint(x1, i * step);
            SdlDraw::Line(renderer, a.x, a.y, b.x, b.y, color(i));
        }
    }

    void RenderTarget(EditorState& st, int w, int h) {
        SDL_Renderer* renderer = st.renderer;
        const float px = 1.0f / m_cam.zoom;
        const float gw = static_cast<float>(st.project.settings.width), gh = static_cast<float>(st.project.settings.height);
        const float left = m_cam.x - static_cast<float>(w) * 0.5f * px, right = m_cam.x + static_cast<float>(w) * 0.5f * px;
        const float top = m_cam.y - static_cast<float>(h) * 0.5f * px, bottom = m_cam.y + static_cast<float>(h) * 0.5f * px;

        SDL_Texture* previousTarget = SDL_GetRenderTarget(renderer);
        SDL_SetRenderTarget(renderer, m_rt.handle);
        const Color bg = Theme::Rl(Theme::kSceneBg);
        SDL_SetRenderDrawColor(renderer, bg.r, bg.g, bg.b, 255);
        SDL_RenderClear(renderer);

        if (st.view.gameBounds) SdlDraw::FillRect(renderer, ToTargetRect(Rectangle{ 0, 0, gw, gh }), Renderer::ProjectBackground(st.project));
        if (st.view.grid) DrawGridLines(renderer, left, top, right, bottom, m_cam.zoom, st.project.settings.gridSize);
        if (st.view.gameBounds) SdlDraw::RectLines(renderer, ToTargetRect(Rectangle{ 0, 0, gw, gh }), Color{ 255, 255, 255, 70 });

        if (st.view.chunks) {
            const int cx0 = static_cast<int>(std::floor(left / kChunkSize)), cx1 = static_cast<int>(std::ceil(right / kChunkSize));
            const int cy0 = static_cast<int>(std::floor(top / kChunkSize)), cy1 = static_cast<int>(std::ceil(bottom / kChunkSize));
            if (cx1 - cx0 < 200 && cy1 - cy0 < 200) {
                const Color c{ 255, 170, 50, 110 };
                for (int i = cx0; i <= cx1; ++i) { const ImVec2 a = ToTargetPoint(static_cast<float>(i * kChunkSize), top), b = ToTargetPoint(static_cast<float>(i * kChunkSize), bottom); SdlDraw::Line(renderer, a.x, a.y, b.x, b.y, c); }
                for (int i = cy0; i <= cy1; ++i) { const ImVec2 a = ToTargetPoint(left, static_cast<float>(i * kChunkSize)), b = ToTargetPoint(right, static_cast<float>(i * kChunkSize)); SdlDraw::Line(renderer, a.x, a.y, b.x, b.y, c); }
            }
        }

        Renderer::DrawEntities(st, true, renderer, [&](Rectangle r) { return ToTargetRect(r); });

        if (st.view.hitboxes) {
            for (const Entity& e : st.scene.entities) {
                if (!e.hasHitbox) continue;
                const V2 p = Renderer::EffectivePosition(st, e);
                const Rectangle r = ToTargetRect(Rectangle{ p.x + static_cast<float>(e.hitbox.x), p.y + static_cast<float>(e.hitbox.y),
                                                            static_cast<float>(e.hitbox.w), static_cast<float>(e.hitbox.h) });
                if (e.id == st.selected) SdlDraw::FillRect(renderer, r, Theme::Rl(Theme::kHitbox, 28));
                SdlDraw::RectLines(renderer, r, Theme::Rl(Theme::kHitbox, e.active ? 210 : 90));
            }
        }

        if (const Entity* sel = st.Selected()) {
            Rectangle b = Renderer::EntityBounds(st, *sel);
            b.x -= px; b.y -= px; b.width += 2 * px; b.height += 2 * px;
            SdlDraw::RectLines(renderer, ToTargetRect(b), Theme::Rl(Theme::kAccent));
        }

        SDL_SetRenderTarget(renderer, previousTarget);
    }

    void DrawOverlay(EditorState& st) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PushClipRect(m_origin, ImVec2(m_origin.x + m_size.x, m_origin.y + m_size.y), true);
        const ImGuiIO& io = ImGui::GetIO();

        // Chunk coordinates
        if (st.view.chunks && static_cast<float>(kChunkSize) * m_cam.zoom > Theme::S(90)) {
            const Vector2 tl = ScreenToWorld(m_origin), br = ScreenToWorld(ImVec2(m_origin.x + m_size.x, m_origin.y + m_size.y));
            const int cx0 = static_cast<int>(std::floor(tl.x / kChunkSize)), cx1 = static_cast<int>(std::floor(br.x / kChunkSize));
            const int cy0 = static_cast<int>(std::floor(tl.y / kChunkSize)), cy1 = static_cast<int>(std::floor(br.y / kChunkSize));
            for (int cy = cy0; cy <= cy1 && cy - cy0 < 40; ++cy)
                for (int cx = cx0; cx <= cx1 && cx - cx0 < 40; ++cx) {
                    const ImVec2 s = WorldToScreen(static_cast<float>(cx * kChunkSize), static_cast<float>(cy * kChunkSize));
                    const std::string label = std::format("chunk {}, {}", cx, cy);
                    dl->AddText(ImVec2(s.x + Theme::S(6), s.y + Theme::S(4)), Theme::U32(0xFFAA32, 170), label.c_str());
                }
        }

        // Gizmos (edit mode only)
        if (st.IsEditable()) {
            if (const Entity* e = st.Selected()) {
                const GizmoHit hover = m_hovered && m_drag == Hit::None ? TestGizmo(st, *e, io.MousePos) : GizmoHit{};
                if (st.tool == Tool::Move) DrawMoveGizmo(dl, *e, hover);
                else if (st.tool == Tool::Hitbox && e->hasHitbox) DrawHitboxGizmo(dl, *e, hover);
                else if (st.tool == Tool::Hitbox) {
                    const char* msg = "This entity has no hitbox. Add one in the Inspector.";
                    dl->AddText(ImVec2(m_origin.x + Theme::S(10), m_origin.y + Theme::S(8)), Theme::U32(Theme::kTextDim), msg);
                }
            }
        }

        // Cursor readout
        const Vector2 mw = ScreenToWorld(io.MousePos);
        const std::string info = std::format("{:.0f}%   x {:.0f}  y {:.0f}", m_cam.zoom * 100.0f, mw.x, mw.y);
        dl->AddText(ImVec2(m_origin.x + Theme::S(10), m_origin.y + m_size.y - ImGui::GetFontSize() - Theme::S(8)), Theme::U32(Theme::kText, 150), info.c_str());

        if (st.mode != PlayMode::Stopped)
            dl->AddRect(m_origin, ImVec2(m_origin.x + m_size.x, m_origin.y + m_size.y), Theme::U32(Theme::kAccent, 200), 0.0f, 0, Theme::S(2));
        dl->PopClipRect();
    }

    void DrawMoveGizmo(ImDrawList* dl, const Entity& e, GizmoHit hover) const {
        const ImVec2 p = WorldToScreen(e.position.x, e.position.y);
        const float len = Theme::S(64), head = Theme::S(11), th = Theme::S(2);
        auto hot = [&](Hit k) { return m_drag == k || (m_drag == Hit::None && hover.kind == k); };
        const ImU32 cx = hot(Hit::MoveX) ? Theme::U32(Theme::kHot) : Theme::U32(Theme::kAxisX);
        const ImU32 cy = hot(Hit::MoveY) ? Theme::U32(Theme::kHot) : Theme::U32(Theme::kAxisY);
        const ImU32 cc = hot(Hit::MoveFree) ? Theme::U32(Theme::kHot) : Theme::U32(0xFFFFFF, 210);

        dl->AddLine(p, ImVec2(p.x + len, p.y), cx, th);
        dl->AddTriangleFilled(ImVec2(p.x + len + head, p.y), ImVec2(p.x + len, p.y - head * 0.42f), ImVec2(p.x + len, p.y + head * 0.42f), cx);
        // Y arrow points up (the conventional look). Note the engine's +Y is down, so dragging it up decreases Y.
        dl->AddLine(p, ImVec2(p.x, p.y - len), cy, th);
        dl->AddTriangleFilled(ImVec2(p.x, p.y - len - head), ImVec2(p.x - head * 0.42f, p.y - len), ImVec2(p.x + head * 0.42f, p.y - len), cy);
        const float s = Theme::S(5);
        dl->AddRectFilled(ImVec2(p.x - s, p.y - s), ImVec2(p.x + s, p.y + s), cc);
        dl->AddRect(ImVec2(p.x - s, p.y - s), ImVec2(p.x + s, p.y + s), Theme::U32(0x000000, 160));
    }

    void DrawHitboxGizmo(ImDrawList* dl, const Entity& e, GizmoHit hover) const {
        ImVec2 a, b;
        HitboxScreenRect(e, a, b);
        dl->AddRect(a, b, Theme::U32(Theme::kHitbox), 0.0f, 0, Theme::S(2));
        const float s = Theme::S(4);
        for (int i = 0; i < 8; ++i) {
            const ImVec2 hp = HandlePoint(i, a, b);
            const bool hot = (m_drag == Hit::HitHandle && m_handle == i) || (m_drag == Hit::None && hover.kind == Hit::HitHandle && hover.handle == i);
            dl->AddRectFilled(ImVec2(hp.x - s, hp.y - s), ImVec2(hp.x + s, hp.y + s), hot ? Theme::U32(Theme::kHot) : Theme::U32(0xFFFFFF));
            dl->AddRect(ImVec2(hp.x - s, hp.y - s), ImVec2(hp.x + s, hp.y + s), Theme::U32(0x000000, 170));
        }
    }

    Texture m_rt{};
    ViewCam m_cam;
    bool m_camInit = false;
    bool m_hovered = false;
    ImVec2 m_origin{ 0, 0 }, m_size{ 0, 0 };
    Hit m_drag = Hit::None;
    int m_handle = -1;
    Vector2 m_startMouse{ 0, 0 };
    V2 m_startPos;
    HitBox m_startBox;
};

} // namespace

std::unique_ptr<Panel> MakeSceneView() { return std::make_unique<SceneView>(); }
