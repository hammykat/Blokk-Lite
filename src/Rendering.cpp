#include "Engine.hpp"
#include "FileIO.hpp"

#include <spdlog/spdlog.h>
#include <stb_image.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <stdexcept>

// ==== Files and textures ===========================================================================================

bool ReadFileBytes(const std::filesystem::path& path, std::vector<uint8_t>& out, std::string* error)
{
	const auto u8 = path.u8string();
	const std::string utf8(u8.begin(), u8.end());
	SDL_IOStream* file = SDL_IOFromFile(utf8.c_str(), "rb");
	if (file == nullptr) { if (error) *error = std::format("cannot open '{}': {}", utf8, SDL_GetError()); return false; }

	out.clear();
	const Sint64 size = SDL_GetIOSize(file);
	if (size >= 0) {
		const size_t nSize = static_cast<size_t>(size);
		out.resize(nSize);
		const size_t got = size > 0 ? SDL_ReadIO(file, out.data(), nSize) : 0;
		out.resize(got);
	}
	else {
		uint8_t chunk[4096];
		size_t got = 0;
		while ((got = SDL_ReadIO(file, chunk, sizeof(chunk))) > 0) out.insert(out.end(), chunk, chunk + got);
	}
	SDL_CloseIO(file);
	return true;
}

Texture CreateTextureFromPixels(SDL_Renderer* renderer, const uint8_t* rgba, int width, int height, bool smooth)
{
	Texture result;
	if (renderer == nullptr || rgba == nullptr || width <= 0 || height <= 0) return result;
	SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(rgba), width * 4);
	if (surface == nullptr) return result;
	SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
	SDL_DestroySurface(surface);
	if (texture == nullptr) return result;
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
	SDL_SetTextureScaleMode(texture, smooth ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
	result.handle = texture; result.width = width; result.height = height;
	return result;
}

Texture LoadTextureFile(SDL_Renderer* renderer, const std::filesystem::path& path, std::string* error, bool smooth)
{
	std::vector<uint8_t> bytes;
	std::string readError;
	if (!ReadFileBytes(path, bytes, &readError)) { if (error) *error = readError; return Texture{}; }

	int w = 0, h = 0, channels = 0;
	stbi_uc* pixels = stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 4);
	if (pixels == nullptr) {
		if (error) *error = std::format("'{}' is not a readable image: {}", path.string(), stbi_failure_reason());
		return Texture{};
	}
	Texture texture = CreateTextureFromPixels(renderer, pixels, w, h, smooth);
	stbi_image_free(pixels);
	if (!texture.IsValid() && error) *error = std::format("could not create a texture for '{}': {}", path.string(), SDL_GetError());
	return texture;
}

void DestroyTexture(Texture& texture)
{
	if (texture.handle != nullptr) SDL_DestroyTexture(texture.handle);
	texture = Texture{};
}

namespace {
	Texture LoadFrame(SDL_Renderer* renderer, const std::filesystem::path& path, bool smooth)
	{
		std::string error;
		Texture texture = LoadTextureFile(renderer, path, &error, smooth);
		if (!texture.IsValid()) throw std::runtime_error(std::format("Blokk Error: Failed to load image: {}", error));
		return texture;
	}
} // namespace


// ==== Animations ===================================================================================================

void Engine::CreateAnimation(const std::vector<std::filesystem::path>& paths, const std::string& name, float fps, bool loop)
{
	if (m_AnimationNames.contains(name)) return;
	if (m_Renderer == nullptr) throw std::runtime_error(std::format("Blokk Error: Engine::CreateAnimation('{}') needs a renderer, but this Engine is headless", name));

	std::vector<Texture> frames;
	frames.reserve(paths.size());
	try {
		for (const std::filesystem::path& path : paths) frames.push_back(LoadFrame(m_Renderer, path, m_Config.smoothTextures));
	}
	catch (...) {
		for (Texture& frame : frames) DestroyTexture(frame);
		throw;
	}

	m_AnimationNames[name] = m_AnimationCount;
	const size_t frameCount = frames.size(); // read before the vector is moved from
	m_Animations.push_back(std::move(frames));
	m_AnimationSizes.push_back(static_cast<uint32_t>(frameCount));
	m_AnimationFPS.push_back(fps);
	m_AnimationLoop.push_back(loop ? 1 : 0);
	m_AnimationCount++;
}

void Engine::CreateEmptyAnimation(const std::string& name, float fps, bool loop)
{
	if (m_AnimationNames.contains(name)) return;
	m_AnimationNames[name] = m_AnimationCount;
	m_Animations.emplace_back();
	m_AnimationSizes.push_back(0);
	m_AnimationFPS.push_back(fps);
	m_AnimationLoop.push_back(loop ? 1 : 0);
	m_AnimationCount++;
}

void Engine::AddAnimationFrame(const std::string& name, const std::filesystem::path& path)
{
	auto it = m_AnimationNames.find(name);
	if (it == m_AnimationNames.end()) throw std::runtime_error(std::format("Animation '{}' does not exist in Engine::AddAnimationFrame()", name));
	if (m_Renderer == nullptr) throw std::runtime_error("Blokk Error: Engine::AddAnimationFrame() needs a renderer, but this Engine is headless");
	m_Animations[it->second].push_back(LoadFrame(m_Renderer, path, m_Config.smoothTextures));
	m_AnimationSizes[it->second]++;
}

void Engine::SetAnimationFPS(const std::string& name, float fps) { const uint32_t i = GetAnimationIndex(name); if (i != UINT32_MAX) m_AnimationFPS[i] = fps; }
void Engine::SetAnimationLoop(const std::string& name, bool loop) { const uint32_t i = GetAnimationIndex(name); if (i != UINT32_MAX) m_AnimationLoop[i] = loop ? 1 : 0; }

void Engine::ClearAnimations()
{
	for (auto& frames : m_Animations) for (Texture& frame : frames) DestroyTexture(frame);
	m_Animations.clear(); m_AnimationNames.clear(); m_AnimationSizes.clear(); m_AnimationFPS.clear(); m_AnimationLoop.clear();
	m_AnimationCount = 0;
}

uint32_t Engine::GetAnimationIndex(const std::string& name) const {
	auto it = m_AnimationNames.find(name);
	return it == m_AnimationNames.end() ? UINT32_MAX : it->second;
}
uint32_t Engine::GetAnimationFrameCount(uint32_t animationIndex) const {
	return animationIndex >= m_AnimationCount ? 0 : m_AnimationSizes[animationIndex];
}

// Advances animation timers. Animations play at their own frames-per-second, independent of display rate.
template <class D>
void Engine::TickAnimations(D& data, uint32_t count, float dt)
{
	for (uint32_t i = 0; i < count; ++i) {
		const uint32_t anim = data.AnimationNumbers[i];
		if (anim >= m_AnimationCount) continue; // no animation (UINT32_MAX) or one that no longer exists

		const uint32_t frames = m_AnimationSizes[anim];
		const float fps = m_AnimationFPS[anim];
		if (frames == 0 || fps <= 0.0f) continue;

		uint32_t& frame = data.FrameNumbers[i];
		if (frame >= frames) frame = 0;

		const bool loop = m_AnimationLoop[anim] != 0;
		if (!loop && frame + 1 >= frames) { data.Flags[i] |= ObjAnimDone; continue; }

		const float step = 1.0f / fps;
		float& timer = data.AnimTimers[i];
		timer += dt;
		while (timer >= step) {
			timer -= step;
			if (frame + 1 < frames) frame++;
			else if (loop) frame = 0;
			else { data.Flags[i] |= ObjAnimDone; timer = 0.0f; break; }
		}
	}
}

void Engine::UpdateAnimations(float dt)
{
	if (m_AnimationCount == 0) return;
	TickAnimations(m_StaticData, m_StaticObjectCount, dt);
	TickAnimations(m_DynamicData, m_DynamicObjectCount, dt);
}


// ==== Camera and drawing ===========================================================================================

vec2 Engine::WorldToScreen(vec2 world) const {
	return vec2((world.x - m_CameraX) * m_CameraZoom + static_cast<float>(m_ViewWidth) * 0.5f,
		(world.y - m_CameraY) * m_CameraZoom + static_cast<float>(m_ViewHeight) * 0.5f);
}
vec2 Engine::ScreenToWorld(vec2 screen) const {
	return vec2((screen.x - static_cast<float>(m_ViewWidth) * 0.5f) / m_CameraZoom + m_CameraX,
		(screen.y - static_cast<float>(m_ViewHeight) * 0.5f) / m_CameraZoom + m_CameraY);
}

// A world rectangle as a screen rectangle. Both edges are rounded, so tiles that touch in the world touch on
// screen too (no hairline gaps at fractional zoom).
SDL_FRect Engine::ToScreen(float wx, float wy, float w, float h) const
{
	const float z = m_CameraZoom;
	const float x0 = std::round((wx - m_CameraX) * z + static_cast<float>(m_ViewWidth) * 0.5f);
	const float y0 = std::round((wy - m_CameraY) * z + static_cast<float>(m_ViewHeight) * 0.5f);
	const float x1 = std::round((wx + w - m_CameraX) * z + static_cast<float>(m_ViewWidth) * 0.5f);
	const float y1 = std::round((wy + h - m_CameraY) * z + static_cast<float>(m_ViewHeight) * 0.5f);
	return SDL_FRect{ x0, y0, x1 - x0, y1 - y0 };
}

bool Engine::IsOnScreen(float wx, float wy, float w, float h) const
{
	const float halfW = static_cast<float>(m_ViewWidth) * 0.5f / m_CameraZoom;
	const float halfH = static_cast<float>(m_ViewHeight) * 0.5f / m_CameraZoom;
	return wx + w >= m_CameraX - halfW && wx <= m_CameraX + halfW && wy + h >= m_CameraY - halfH && wy <= m_CameraY + halfH;
}

void Engine::DrawSprite(const Texture& tex, float wx, float wy, bool flipX)
{
	if (!tex.IsValid() || !IsOnScreen(wx, wy, static_cast<float>(tex.width), static_cast<float>(tex.height))) return;
	const SDL_FRect dst = ToScreen(wx, wy, static_cast<float>(tex.width), static_cast<float>(tex.height));
	SDL_RenderTextureRotated(m_Renderer, tex.handle, nullptr, &dst, 0.0f, nullptr, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void Engine::Render() { if (m_Renderer == nullptr) return; RenderParallax(); RenderFrame(); }

void Engine::RenderTo(SDL_Texture* target)
{
	if (m_Renderer == nullptr) return;
	SDL_Texture* previous = SDL_GetRenderTarget(m_Renderer);
	SDL_SetRenderTarget(m_Renderer, target);
	SDL_SetRenderDrawColor(m_Renderer, m_ClearColor.r, m_ClearColor.g, m_ClearColor.b, m_ClearColor.a);
	SDL_RenderClear(m_Renderer);
	Render();
	SDL_SetRenderTarget(m_Renderer, previous);
}


// ==== Tile layers ===================================================================================================

uint32_t Engine::AddTileLayer(const std::filesystem::path& tilesetImage, int tileW, int tileH, int cols, int rows,
	std::vector<int16_t> tiles, vec2 origin, uint8_t drawLayer)
{
	if (m_Renderer == nullptr) throw std::runtime_error("Blokk Error: Engine::AddTileLayer() needs a renderer, but this Engine is headless");
	if (tileW <= 0 || tileH <= 0 || cols <= 0 || rows <= 0) throw std::runtime_error("Blokk Error: Engine::AddTileLayer() needs positive tile and map sizes");

	TileLayerData layer;
	layer.tileset = LoadFrame(m_Renderer, tilesetImage, m_Config.smoothTextures);
	layer.tileW = tileW; layer.tileH = tileH;
	layer.columns = std::max(1, layer.tileset.width / tileW);
	layer.cols = cols; layer.rows = rows;
	layer.originX = origin.x; layer.originY = origin.y;
	layer.drawLayer = std::min<uint8_t>(drawLayer, kDrawLayers - 1);
	layer.tiles = std::move(tiles);
	layer.tiles.resize(static_cast<size_t>(cols) * static_cast<size_t>(rows), int16_t(-1));
	m_TileLayers.push_back(std::move(layer));
	return static_cast<uint32_t>(m_TileLayers.size() - 1);
}

void Engine::SetTile(uint32_t layerIndex, int x, int y, int16_t tile)
{
	if (layerIndex >= m_TileLayers.size()) return;
	TileLayerData& layer = m_TileLayers[layerIndex];
	if (x < 0 || y < 0 || x >= layer.cols || y >= layer.rows) return;
	layer.tiles[static_cast<size_t>(y) * static_cast<size_t>(layer.cols) + static_cast<size_t>(x)] = tile;
}

void Engine::SetTileLayerVisible(uint32_t layerIndex, bool visible) { if (layerIndex < m_TileLayers.size()) m_TileLayers[layerIndex].visible = visible; }
void Engine::ClearTileLayers() { for (TileLayerData& layer : m_TileLayers) DestroyTexture(layer.tileset); m_TileLayers.clear(); }

void Engine::RenderTileLayers(int drawLayer)
{
	const float halfW = static_cast<float>(m_ViewWidth) * 0.5f / m_CameraZoom;
	const float halfH = static_cast<float>(m_ViewHeight) * 0.5f / m_CameraZoom;

	for (const TileLayerData& layer : m_TileLayers) {
		if (!layer.visible || layer.drawLayer != drawLayer) continue;
		const int x0 = std::max(0, static_cast<int>(std::floor((m_CameraX - halfW - layer.originX) / static_cast<float>(layer.tileW))));
		const int x1 = std::min(layer.cols - 1, static_cast<int>(std::floor((m_CameraX + halfW - layer.originX) / static_cast<float>(layer.tileW))));
		const int y0 = std::max(0, static_cast<int>(std::floor((m_CameraY - halfH - layer.originY) / static_cast<float>(layer.tileH))));
		const int y1 = std::min(layer.rows - 1, static_cast<int>(std::floor((m_CameraY + halfH - layer.originY) / static_cast<float>(layer.tileH))));
		for (int y = y0; y <= y1; ++y) {
			for (int x = x0; x <= x1; ++x) {
				const int16_t tile = layer.tiles[static_cast<size_t>(y) * static_cast<size_t>(layer.cols) + static_cast<size_t>(x)];
				if (tile < 0) continue;
				const SDL_FRect src{
					static_cast<float>((tile % layer.columns) * layer.tileW),
					static_cast<float>((tile / layer.columns) * layer.tileH),
					static_cast<float>(layer.tileW),
					static_cast<float>(layer.tileH)
				};
				const SDL_FRect dst = ToScreen(layer.originX + static_cast<float>(x * layer.tileW), layer.originY + static_cast<float>(y * layer.tileH),
					static_cast<float>(layer.tileW), static_cast<float>(layer.tileH));
				SDL_RenderTexture(m_Renderer, layer.tileset.handle, &src, &dst);
			}
		}
	}
}


// ==== Parallax backgrounds =========================================================================================

uint32_t Engine::AddParallaxLayer(const std::filesystem::path& image, vec2 scroll, vec2 offset, bool repeatX)
{
	if (m_Renderer == nullptr) throw std::runtime_error("Blokk Error: Engine::AddParallaxLayer() needs a renderer, but this Engine is headless");
	ParallaxData layer;
	layer.texture = LoadFrame(m_Renderer, image, m_Config.smoothTextures);
	layer.scrollX = scroll.x; layer.scrollY = scroll.y;
	layer.offsetX = offset.x; layer.offsetY = offset.y;
	layer.repeatX = repeatX;
	m_Parallax.push_back(std::move(layer));
	return static_cast<uint32_t>(m_Parallax.size() - 1);
}

void Engine::ClearParallaxLayers() { for (ParallaxData& layer : m_Parallax) DestroyTexture(layer.texture); m_Parallax.clear(); }

void Engine::RenderParallax()
{
	const float left = m_CameraX - static_cast<float>(m_ViewWidth) * 0.5f / m_CameraZoom;
	const float top = m_CameraY - static_cast<float>(m_ViewHeight) * 0.5f / m_CameraZoom;

	for (const ParallaxData& layer : m_Parallax) {
		const float w = static_cast<float>(layer.texture.width), h = static_cast<float>(layer.texture.height);
		const float x = layer.offsetX - left * layer.scrollX * m_CameraZoom;
		const float y = std::round(layer.offsetY - top * layer.scrollY * m_CameraZoom);

		if (layer.repeatX) {
			float start = std::fmod(x, w);
			if (start > 0.0f) start -= w;
			for (float px = std::round(start); px < static_cast<float>(m_ViewWidth); px += w) {
				const SDL_FRect dst{ px, y, w, h };
				SDL_RenderTexture(m_Renderer, layer.texture.handle, nullptr, &dst);
			}
		}
		else {
			const SDL_FRect dst{ std::round(x), y, w, h };
			SDL_RenderTexture(m_Renderer, layer.texture.handle, nullptr, &dst);
		}
	}
}


// ==== Screen-space drawing (HUD) ===================================================================================

void Engine::DrawRect(float x, float y, float w, float h, SDL_Color color, bool filled)
{
	if (m_Renderer == nullptr) return;
	SDL_SetRenderDrawColor(m_Renderer, color.r, color.g, color.b, color.a);
	const SDL_FRect rect{ x, y, w, h };
	if (filled) SDL_RenderFillRect(m_Renderer, &rect); else SDL_RenderRect(m_Renderer, &rect);
}

void Engine::DrawTextureScreen(const Texture& texture, float x, float y, float scale)
{
	if (m_Renderer == nullptr || !texture.IsValid()) return;
	const SDL_FRect dst{ x, y, static_cast<float>(texture.width) * scale, static_cast<float>(texture.height) * scale };
	SDL_RenderTexture(m_Renderer, texture.handle, nullptr, &dst);
}

uint32_t Engine::LoadBitmapFont(const std::filesystem::path& image, int glyphW, int glyphH, int firstChar)
{
	if (m_Renderer == nullptr) throw std::runtime_error("Blokk Error: Engine::LoadBitmapFont() needs a renderer, but this Engine is headless");
	BitmapFont font;
	font.texture = LoadFrame(m_Renderer, image, false);
	font.glyphW = glyphW; font.glyphH = glyphH;
	font.columns = std::max(1, font.texture.width / glyphW);
	font.firstChar = firstChar;
	m_Fonts.push_back(font);
	return static_cast<uint32_t>(m_Fonts.size() - 1);
}

float Engine::MeasureText(uint32_t fontIndex, const std::string& text, float scale) const {
	return fontIndex >= m_Fonts.size() ? 0.0f : static_cast<float>(text.size() * static_cast<size_t>(m_Fonts[fontIndex].glyphW)) * scale;
}

void Engine::DrawText(uint32_t fontIndex, const std::string& text, float x, float y, float scale, SDL_Color tint)
{
	if (m_Renderer == nullptr || fontIndex >= m_Fonts.size()) return;
	const BitmapFont& font = m_Fonts[fontIndex];
	SDL_SetTextureColorMod(font.texture.handle, tint.r, tint.g, tint.b);
	SDL_SetTextureAlphaMod(font.texture.handle, tint.a);
	const float gw = static_cast<float>(font.glyphW) * scale, gh = static_cast<float>(font.glyphH) * scale;
	float cursor = x;
	for (const char ch : text) {
		const int index = static_cast<unsigned char>(ch) - font.firstChar;
		if (index >= 0 && ch != ' ') {
			const SDL_FRect src{
				static_cast<float>((index % font.columns) * font.glyphW),
				static_cast<float>((index / font.columns) * font.glyphH),
				static_cast<float>(font.glyphW),
				static_cast<float>(font.glyphH)
			};
			if (src.y + src.h <= static_cast<float>(font.texture.height)) {
				const SDL_FRect dst{ std::round(cursor), std::round(y), gw, gh };
				SDL_RenderTexture(m_Renderer, font.texture.handle, &src, &dst);
			}
		}
		cursor += gw;
	}
}
