#pragma once

#include <array>
#include <string>

#include "Physics.hpp"

enum class BallGroup { Unassigned, Solids, Stripes };
enum class TurnPhase { Aiming, InMotion, GameOver };

// Pure C++ 8-ball rules engine (zero OpenGL/GLFW dependency).
class GameState
{
public:
    std::array<int, 16> ballNumbers = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    int currentPlayer = 0; // 0 = Player 1, 1 = Player 2
    std::array<BallGroup, 2> groups = {BallGroup::Unassigned, BallGroup::Unassigned};
    TurnPhase phase = TurnPhase::Aiming;
    int winner = -1; // 0 or 1 when GameOver
    std::string statusMessage = "Break shot";

    // Resets turn/group/winner state while keeping ballNumbers mapping.
    void reset();

    // Captures pocketed flags right before a shot begins.
    void beginShot(const Physics &physics);

    // Evaluates newly pocketed balls once physics.allAtRest() is true.
    void resolveShot(Physics &physics);

    // Returns how many non-pocketed balls remain for the given group.
    int remainingInGroup(const Physics &physics, BallGroup group) const;

    // Formats a concise window-title HUD string.
    std::string windowTitle(float power, float spin) const;

    static const char *groupName(BallGroup group);

private:
    std::array<bool, 16> pocketedBeforeShot_ = {};
};
