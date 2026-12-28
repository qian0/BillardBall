#pragma once

#include "Physics.hpp"

// Procedural collision audio engine backed by vendored miniaudio.
// Synthesizes short click/thud/drop tones in memory and gracefully no-ops
// when no audio playback device is available.
class Audio
{
public:
    Audio();
    ~Audio();

    Audio(const Audio &) = delete;
    Audio &operator=(const Audio &) = delete;
    Audio(Audio &&) = delete;
    Audio &operator=(Audio &&) = delete;

    // Initializes the playback device and pre-synthesizes collision tones.
    // Returns false (and degrades to a no-op) if no audio device can be opened.
    bool init();

    // Stops and releases the playback device if initialized.
    void shutdown();

    // Triggers a collision sound scaled by intensity in [0, 1].
    void playCollision(Physics::CollisionEvent event, float intensity);

private:
    struct Impl;
    Impl *m_impl = nullptr;
};
