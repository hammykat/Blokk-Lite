#include "Engine.hpp"
#include "FileIO.hpp"

#include <spdlog/spdlog.h>
#include <format>

void Engine::LoadSound(const std::filesystem::path& path, const std::string& name, uint32_t maxConcurrentInstances)
{
    if (m_SoundNames.contains(name) || maxConcurrentInstances == 0) return;
    if (!m_AudioOk) { spdlog::warn("Sound '{}' not loaded: there is no audio engine", name); return; }

    std::vector<uint8_t> bytes;
    std::string error;
    if (!ReadFileBytes(path, bytes, &error)) { spdlog::error("ERROR: Failed to load audio file: {}", error); return; }

    ma_decoder_config decoderConfig = ma_decoder_config_init(ma_format_f32, ma_engine_get_channels(&m_AudioEngine), ma_engine_get_sample_rate(&m_AudioEngine));
    ma_uint64 frames = 0;
    void* pcm = nullptr;
    if (ma_decode_memory(bytes.data(), bytes.size(), &decoderConfig, &frames, &pcm) != MA_SUCCESS || pcm == nullptr) {
        spdlog::error("ERROR: Failed to decode audio file at path: {}", path.string());
        return;
    }

    SoundPool pool;
    pool.pcm = pcm;
    pool.frames = frames;
    for (uint32_t i = 0; i < maxConcurrentInstances; i++) {
        auto buffer = std::make_unique<ma_audio_buffer>();
        ma_audio_buffer_config bufferConfig = ma_audio_buffer_config_init(ma_format_f32, ma_engine_get_channels(&m_AudioEngine), frames, pcm, nullptr);
        if (ma_audio_buffer_init(&bufferConfig, buffer.get()) != MA_SUCCESS) break;

        auto sound = std::make_unique<ma_sound>();
        if (ma_sound_init_from_data_source(&m_AudioEngine, buffer.get(), 0, nullptr, sound.get()) != MA_SUCCESS) {
            ma_audio_buffer_uninit(buffer.get());
            break;
        }
        pool.buffers.push_back(std::move(buffer));
        pool.instances.push_back(std::move(sound));
    }

    if (pool.instances.empty()) { ma_free(pcm, nullptr); spdlog::error("ERROR: Failed to create sound instances for '{}'", name); return; }

    const size_t created = pool.instances.size();
    m_SoundNames[name] = static_cast<uint32_t>(m_Sounds.size());
    m_Sounds.push_back(std::move(pool));
    spdlog::info("Successfully loaded sound '{}' with {} instances", name, created);
}


void Engine::PlaySoundEffect(const std::string& name, float volume)
{
    auto it = m_SoundNames.find(name);
    if (it == m_SoundNames.end()) { spdlog::error("ERROR: Sound '{}' does not exist in Engine::PlaySoundEffect()", name); return; }

    SoundPool& pool = m_Sounds[it->second];
    ma_sound* sound = pool.instances[pool.next].get();
    ma_sound_set_volume(sound, volume / 100.0f);
    ma_sound_stop(sound);
    ma_sound_seek_to_pcm_frame(sound, 0);
    ma_sound_start(sound);
    pool.next = (pool.next + 1) % static_cast<uint32_t>(pool.instances.size()); // next play uses the next instance
}


void Engine::StopSound(const std::string& name)
{
    auto it = m_SoundNames.find(name);
    if (it == m_SoundNames.end()) return;
    for (auto& sound : m_Sounds[it->second].instances) ma_sound_stop(sound.get());
}


void Engine::ClearSounds()
{
    for (SoundPool& pool : m_Sounds) {
        for (auto& sound : pool.instances) ma_sound_uninit(sound.get());
        for (auto& buffer : pool.buffers) ma_audio_buffer_uninit(buffer.get());
        if (pool.pcm) ma_free(pool.pcm, nullptr);
    }
    m_Sounds.clear();
    m_SoundNames.clear();
    spdlog::info("Successfully cleared loaded sounds");
}
