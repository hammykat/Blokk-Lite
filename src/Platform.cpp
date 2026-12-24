#include "Engine.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <thread>

// Reads window and input events. Returns false once the user asked to quit.
bool Engine::ProcessEvents()
{
	if (!m_OwnsRenderer || m_Renderer == nullptr) return !m_QuitRequested; // no window/events to read (editor, headless)

	SDL_Event e;
	while (SDL_PollEvent(&e)) {
		switch (e.type) {
		case SDL_QUIT:
			m_QuitRequested = true;
			break;
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_CLOSE) m_QuitRequested = true;
			break;
		case SDL_KEYDOWN:
			if (!e.key.repeat) SetKeyState(static_cast<SDL_Scancode>(e.key.keysym.scancode), true);
			break;
		case SDL_KEYUP:
			SetKeyState(static_cast<SDL_Scancode>(e.key.keysym.scancode), false);
			break;
		case SDL_MOUSEBUTTONDOWN:
			m_MouseDown |= SDL_BUTTON(e.button.button);
			m_MousePressed |= SDL_BUTTON(e.button.button);
			break;
		case SDL_MOUSEBUTTONUP:
			m_MouseDown &= ~SDL_BUTTON(e.button.button);
			m_MouseReleased |= SDL_BUTTON(e.button.button);
			break;
		case SDL_FINGERDOWN:
		case SDL_FINGERMOTION: {
			int winW = 1, winH = 1;
			SDL_GetWindowSize(m_Window, &winW, &winH);
			float vx = 0, vy = 0;
			SDL_RenderWindowToLogical(m_Renderer, static_cast<int>(e.tfinger.x * static_cast<float>(winW)), static_cast<int>(e.tfinger.y * static_cast<float>(winH)), &vx, &vy);
			auto it = std::find_if(m_Touches.begin(), m_Touches.end(), [&](const TouchPoint& t) { return t.id == e.tfinger.fingerId; });
			if (it == m_Touches.end()) m_Touches.push_back(TouchPoint{ e.tfinger.fingerId, vx, vy });
			else { it->x = vx; it->y = vy; }
			break;
		}
		case SDL_FINGERUP:
			std::erase_if(m_Touches, [&](const TouchPoint& t) { return t.id == e.tfinger.fingerId; });
			break;
		default:
			break;
		}
	}

	int mx = 0, my = 0;
	SDL_GetMouseState(&mx, &my);
	SDL_RenderWindowToLogical(m_Renderer, mx, my, &m_MouseX, &m_MouseY);
	return !m_QuitRequested;
}

void Engine::SetKeyState(SDL_Scancode key, bool down)
{
	if (key < 0 || key >= SDL_NUM_SCANCODES) return;
	if (down && !m_KeyDown[key]) m_KeyPressed[key] = 1;
	if (!down && m_KeyDown[key]) m_KeyReleased[key] = 1;
	m_KeyDown[key] = down ? 1 : 0;
}

void Engine::SetWindowTitle(const std::string& title) { if (m_Window) SDL_SetWindowTitle(m_Window, title.c_str()); }


bool Engine::ExecuteFrame(const std::function<void()>& drawHud, const std::function<void(float)>& beforeUpdate)
{
	if (!ProcessEvents()) return false;

	const auto now = std::chrono::steady_clock::now();
	double dt = 1.0 / 60.0;
	if (m_HasLastTime) dt = std::chrono::duration<double>(now - m_LastTime).count();
	m_LastTime = now;
	m_HasLastTime = true;
	dt = std::min(dt, 0.25); // caps a paused/stalled frame so it isn't one giant simulation step
	if (m_Config.fixedDeltaTime > 0.0f) dt = static_cast<double>(m_Config.fixedDeltaTime);
	if (dt > 0.0) m_Fps = m_Fps * 0.9f + static_cast<float>(1.0 / dt) * 0.1f;

	if (beforeUpdate) beforeUpdate(static_cast<float>(dt));
	Update(static_cast<float>(dt));

	if (m_Renderer != nullptr) {
		SDL_SetRenderDrawColor(m_Renderer, m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a);
		SDL_RenderClear(m_Renderer);
		Render();
		if (drawHud) drawHud();
		SDL_RenderPresent(m_Renderer);

		if (!m_Config.vsync && m_Config.targetFps > 0) {
			const auto frameEnd = m_LastTime + std::chrono::duration<double>(1.0 / static_cast<double>(m_Config.targetFps));
			std::this_thread::sleep_until(frameEnd);
		}
	}
	return true;
}
