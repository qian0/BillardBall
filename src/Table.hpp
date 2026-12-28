#pragma once

#include <array>

// Table dimensions and shared geometry constants used throughout the game.
struct Table
{
    struct Pocket { float x; float z; };

    static constexpr float kLength   = 9.00f; // playing surface length (X axis)
    static constexpr float kWidth    = 4.50f; // playing surface width (Z axis)
    static constexpr float kCushionH = 0.12f; // cushion height above felt surface
    static constexpr float kCushionT = 0.10f; // cushion depth outward from the playing surface edge
    static constexpr float kBallR    = 0.10f; // ball radius (~1/45 of table length, matches real scale)
    static constexpr float kPocketR  = 0.24f; // pocket capture radius (4 corners + 2 side pockets)

    static constexpr std::array<Pocket, 6> kPockets = {{
        {-kLength * 0.5f, -kWidth * 0.5f},
        { 0.0f,           -kWidth * 0.5f},
        { kLength * 0.5f, -kWidth * 0.5f},
        {-kLength * 0.5f,  kWidth * 0.5f},
        { 0.0f,            kWidth * 0.5f},
        { kLength * 0.5f,  kWidth * 0.5f},
    }};
};
