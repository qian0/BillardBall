#include "Audio.hpp"

#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio/miniaudio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <mutex>
#include <vector>

namespace
{
constexpr std::uint32_t kSampleRate = 48000;
constexpr std::uint32_t kChannels   = 2;
constexpr std::size_t   kMaxVoices  = 16;
constexpr float         kTwoPi      = 6.28318530717958647692f;

// Deterministic PRNG (xorshift32) for repeatable noise bursts without <random> overhead.
float nextNoise(std::uint32_t &state)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (static_cast<float>(state & 0xFFFFu) / 32767.5f) - 1.0f;
}

// Crisp short woody/phenolic click (~45 ms) for ball-ball impacts.
std::vector<float> synthBallBall()
{
    const std::size_t count = static_cast<std::size_t>(kSampleRate * 0.045f);
    std::vector<float> out(count, 0.0f);
    std::uint32_t rng = 0x13579BDFu;

    for (std::size_t i = 0; i < count; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        float envTone  = std::exp(-t * 95.0f);
        float envNoise = std::exp(-t * 320.0f);

        float body = 0.65f * std::sin(kTwoPi * 2400.0f * t)
                   + 0.35f * std::sin(kTwoPi * 4150.0f * t);
        float click = nextNoise(rng) * 0.45f * envNoise;

        out[i] = std::clamp((body * envTone + click) * 0.75f, -1.0f, 1.0f);
    }
    return out;
}

// Dull lower thud (~90 ms) for cushion reflections.
std::vector<float> synthBallCushion()
{
    const std::size_t count = static_cast<std::size_t>(kSampleRate * 0.090f);
    std::vector<float> out(count, 0.0f);
    float phase = 0.0f;

    for (std::size_t i = 0; i < count; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        float freq = 140.0f - 45.0f * (t / 0.090f);
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);

        float attack = std::min(1.0f, t / 0.002f);
        float decay  = std::exp(-t * 38.0f);
        float sample = 0.85f * std::sin(phase) + 0.15f * std::sin(phase * 2.0f);

        out[i] = std::clamp(sample * attack * decay * 0.8f, -1.0f, 1.0f);
    }
    return out;
}

// Hollow soft drop (~180 ms) for pocket captures.
std::vector<float> synthPocket()
{
    const std::size_t count = static_cast<std::size_t>(kSampleRate * 0.180f);
    std::vector<float> out(count, 0.0f);
    float phase = 0.0f;

    for (std::size_t i = 0; i < count; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        float norm = t / 0.180f;
        float freq = 320.0f - 210.0f * norm;
        phase += kTwoPi * freq / static_cast<float>(kSampleRate);

        float attack = std::min(1.0f, t / 0.006f);
        float decay  = std::exp(-t * 16.0f);
        float sample = 0.78f * std::sin(phase) + 0.22f * std::sin(phase * 1.5f);

        out[i] = std::clamp(sample * attack * decay * 0.7f, -1.0f, 1.0f);
    }
    return out;
}

struct Voice
{
    const float *samples = nullptr;
    std::size_t length   = 0;
    std::size_t cursor   = 0;
    float gain           = 0.0f;
    bool active          = false;
};
} // namespace

struct Audio::Impl
{
    ma_device device{};
    bool initialized = false;

    std::vector<float> ballBallPcm;
    std::vector<float> ballCushionPcm;
    std::vector<float> pocketPcm;

    std::mutex mutex;
    std::array<Voice, kMaxVoices> voices{};

    static void dataCallback(ma_device *pDevice, void *pOutput, const void * /*pInput*/, ma_uint32 frameCount)
    {
        auto *self = static_cast<Impl *>(pDevice->pUserData);
        auto *out  = static_cast<float *>(pOutput);
        if (!self || !out) { return; }

        std::lock_guard<std::mutex> lock(self->mutex);

        for (ma_uint32 f = 0; f < frameCount; ++f) {
            float mix = 0.0f;
            for (auto &v : self->voices) {
                if (!v.active) { continue; }
                mix += v.samples[v.cursor] * v.gain;
                ++v.cursor;
                if (v.cursor >= v.length) {
                    v.active = false;
                }
            }
            float clamped = std::clamp(mix, -1.0f, 1.0f);
            for (std::uint32_t c = 0; c < kChannels; ++c) {
                out[f * kChannels + c] = clamped;
            }
        }
    }
};

Audio::Audio()
    : m_impl(new Impl())
{
}

Audio::~Audio()
{
    shutdown();
    delete m_impl;
    m_impl = nullptr;
}

bool Audio::init()
{
    if (!m_impl || m_impl->initialized) { return m_impl && m_impl->initialized; }

    m_impl->ballBallPcm    = synthBallBall();
    m_impl->ballCushionPcm = synthBallCushion();
    m_impl->pocketPcm      = synthPocket();

    ma_device_config config  = ma_device_config_init(ma_device_type_playback);
    config.playback.format   = ma_format_f32;
    config.playback.channels = kChannels;
    config.sampleRate        = kSampleRate;
    config.dataCallback      = Impl::dataCallback;
    config.pUserData         = m_impl;

    if (ma_device_init(nullptr, &config, &m_impl->device) != MA_SUCCESS) {
        std::cerr << "[Audio] Failed to initialize playback device; continuing silently.\n";
        return false;
    }

    if (ma_device_start(&m_impl->device) != MA_SUCCESS) {
        std::cerr << "[Audio] Failed to start playback device; continuing silently.\n";
        ma_device_uninit(&m_impl->device);
        return false;
    }

    m_impl->initialized = true;
    return true;
}

void Audio::shutdown()
{
    if (!m_impl || !m_impl->initialized) { return; }
    ma_device_uninit(&m_impl->device);
    m_impl->initialized = false;
}

void Audio::playCollision(Physics::CollisionEvent event, float intensity)
{
    if (!m_impl || !m_impl->initialized) { return; }

    float clamped = std::clamp(intensity, 0.0f, 1.0f);
    if (clamped <= 0.0f) { return; }

    const std::vector<float> *buf = nullptr;
    switch (event) {
    case Physics::CollisionEvent::BallBall:    buf = &m_impl->ballBallPcm;    break;
    case Physics::CollisionEvent::BallCushion: buf = &m_impl->ballCushionPcm; break;
    case Physics::CollisionEvent::Pocket:      buf = &m_impl->pocketPcm;      break;
    }
    if (!buf || buf->empty()) { return; }

    std::lock_guard<std::mutex> lock(m_impl->mutex);

    Voice *slot = nullptr;
    for (auto &v : m_impl->voices) {
        if (!v.active) {
            slot = &v;
            break;
        }
    }
    // If all slots are busy, steal the furthest-along voice.
    if (!slot) {
        slot = &m_impl->voices[0];
        for (auto &v : m_impl->voices) {
            if (v.cursor > slot->cursor) {
                slot = &v;
            }
        }
    }

    slot->samples = buf->data();
    slot->length  = buf->size();
    slot->cursor  = 0;
    slot->gain    = clamped;
    slot->active  = true;
}
