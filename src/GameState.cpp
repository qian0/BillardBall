#include "GameState.hpp"

#include <iomanip>
#include <sstream>
#include <vector>

#include "Table.hpp"

void GameState::reset()
{
    currentPlayer = 0;
    groups = {BallGroup::Unassigned, BallGroup::Unassigned};
    phase = TurnPhase::Aiming;
    winner = -1;
    statusMessage = "Break shot";
    pocketedBeforeShot_.fill(false);
}

void GameState::beginShot(const Physics &physics)
{
    for (int i = 0; i < 16; ++i) {
        pocketedBeforeShot_[i] = physics.balls[i].pocketed;
    }
    phase = TurnPhase::InMotion;
    statusMessage = "Balls in motion...";
}

int GameState::remainingInGroup(const Physics &physics, BallGroup group) const
{
    if (group == BallGroup::Unassigned) { return 7; }
    int count = 0;
    for (int i = 0; i < 16; ++i) {
        if (physics.balls[i].pocketed) { continue; }
        int n = ballNumbers[i];
        if (group == BallGroup::Solids && n >= 1 && n <= 7) { ++count; }
        if (group == BallGroup::Stripes && n >= 9 && n <= 15) { ++count; }
    }
    return count;
}

void GameState::resolveShot(Physics &physics)
{
    int cueIndex = 0;
    for (int i = 0; i < 16; ++i) {
        if (ballNumbers[i] == 0) { cueIndex = i; break; }
    }

    bool scratched = false;
    bool pottedEight = false;
    std::vector<int> pottedObjects;

    for (int i = 0; i < 16; ++i) {
        if (physics.balls[i].pocketed && !pocketedBeforeShot_[i]) {
            int n = ballNumbers[i];
            if (n == 0) {
                scratched = true;
            } else if (n == 8) {
                pottedEight = true;
            } else {
                pottedObjects.push_back(n);
            }
        }
    }

    // Re-spot cue ball on scratch.
    if (scratched) {
        auto &cb = physics.balls[cueIndex];
        cb.pocketed = false;
        cb.pos = glm::vec3(-Table::kLength * 0.25f, Table::kBallR, 0.0f);
        cb.vel = glm::vec3(0.0f);
        cb.angVel = glm::vec3(0.0f);
    }

    // 8-ball ends the game immediately.
    if (pottedEight) {
        BallGroup myGroup = groups[currentPlayer];
        bool clearedGroup = (myGroup != BallGroup::Unassigned)
                          && (remainingInGroup(physics, myGroup) == 0);
        if (clearedGroup && !scratched) {
            winner = currentPlayer;
            statusMessage = "Player " + std::to_string(winner + 1) + " wins!";
        } else {
            winner = 1 - currentPlayer;
            statusMessage = "Foul on 8-ball! Player " + std::to_string(winner + 1) + " wins!";
        }
        phase = TurnPhase::GameOver;
        return;
    }

    // Assign solids/stripes on the first legally potted object ball.
    bool assignedThisShot = false;
    if (groups[currentPlayer] == BallGroup::Unassigned && !pottedObjects.empty() && !scratched) {
        int first = pottedObjects.front();
        groups[currentPlayer] = (first >= 1 && first <= 7) ? BallGroup::Solids : BallGroup::Stripes;
        groups[1 - currentPlayer] = (groups[currentPlayer] == BallGroup::Solids)
                                  ? BallGroup::Stripes : BallGroup::Solids;
        assignedThisShot = true;
    }

    // Determine whether the shooter keeps the turn.
    bool pottedOwnGroup = false;
    BallGroup myGroup = groups[currentPlayer];
    for (int n : pottedObjects) {
        if (myGroup == BallGroup::Solids && n >= 1 && n <= 7) { pottedOwnGroup = true; }
        if (myGroup == BallGroup::Stripes && n >= 9 && n <= 15) { pottedOwnGroup = true; }
    }

    if (!scratched && (assignedThisShot || pottedOwnGroup)) {
        statusMessage = assignedThisShot
            ? ("Claimed " + std::string(groupName(myGroup)) + " — shoot again")
            : "Good shot — shoot again";
    } else {
        currentPlayer = 1 - currentPlayer;
        statusMessage = scratched ? "Scratch! Turn switched" : "Next player's turn";
    }
    phase = TurnPhase::Aiming;
}

const char *GameState::groupName(BallGroup group)
{
    switch (group) {
        case BallGroup::Solids:     return "Solids";
        case BallGroup::Stripes:    return "Stripes";
        case BallGroup::Unassigned: return "Open";
    }
    return "Open";
}

std::string GameState::windowTitle(float power, float spin) const
{
    std::ostringstream oss;
    oss << "BillardBall — ";
    if (phase == TurnPhase::GameOver) {
        oss << statusMessage << " [R=restart | Esc=quit]";
        return oss.str();
    }
    oss << "P" << (currentPlayer + 1)
        << " (" << groupName(groups[currentPlayer]) << ") | "
        << statusMessage;
    if (phase == TurnPhase::Aiming) {
        oss << std::fixed << std::setprecision(1)
            << " | pwr=" << power
            << std::setprecision(0)
            << " spin=" << (spin * 100.0f) << "%";
    }
    return oss.str();
}
