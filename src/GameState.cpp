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
        phase = TurnPhase::Aiming;
    } else {
        currentPlayer = 1 - currentPlayer;
        if (scratched) {
            statusMessage = "Scratch! Place cue ball (click / Enter)";
            phase = TurnPhase::BallInHand;
        } else {
            statusMessage = "Next player's turn";
            phase = TurnPhase::Aiming;
        }
    }
}

bool GameState::isValidCuePlacement(const Physics &physics, glm::vec3 pos) const
{
    const float maxX = Table::kLength * 0.5f - Table::kBallR;
    const float maxZ = Table::kWidth  * 0.5f - Table::kBallR;
    if (pos.x < -maxX || pos.x > maxX || pos.z < -maxZ || pos.z > maxZ) {
        return false;
    }

    const float minPocketDist = Table::kPocketR + Table::kBallR;
    for (const auto &pocket : Table::kPockets) {
        float dx = pos.x - pocket.x;
        float dz = pos.z - pocket.z;
        if (dx * dx + dz * dz <= minPocketDist * minPocketDist) {
            return false;
        }
    }

    const float minBallDist = 2.0f * Table::kBallR;
    for (int i = 0; i < 16; ++i) {
        if (ballNumbers[i] == 0 || physics.balls[i].pocketed) { continue; }
        float dx = pos.x - physics.balls[i].pos.x;
        float dz = pos.z - physics.balls[i].pos.z;
        if (dx * dx + dz * dz < minBallDist * minBallDist) {
            return false;
        }
    }

    return true;
}

bool GameState::placeCueBall(Physics &physics, glm::vec3 pos)
{
    if (!isValidCuePlacement(physics, pos)) {
        return false;
    }

    int cueIndex = 0;
    for (int i = 0; i < 16; ++i) {
        if (ballNumbers[i] == 0) { cueIndex = i; break; }
    }

    auto &cb = physics.balls[cueIndex];
    cb.pocketed = false;
    cb.pos = glm::vec3(pos.x, Table::kBallR, pos.z);
    cb.vel = glm::vec3(0.0f);
    cb.angVel = glm::vec3(0.0f);

    phase = TurnPhase::Aiming;
    statusMessage = "Player " + std::to_string(currentPlayer + 1) + " to shoot";
    return true;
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
    } else if (phase == TurnPhase::BallInHand) {
        oss << " [move mouse | click/Enter=place]";
    }
    return oss.str();
}
