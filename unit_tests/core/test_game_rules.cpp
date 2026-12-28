// Headless unit tests for M7 pocket capture and 8-ball rules (no OpenGL/GLFW required).
#include <iostream>

#include "GameState.hpp"
#include "Physics.hpp"
#include "Table.hpp"

static int gFailures = 0;

static void check(bool cond, const char *msg, int line)
{
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << msg << '\n';
        ++gFailures;
    }
}

#define CHECK(cond) check((cond), #cond, __LINE__)

static Physics makeRackPhysics()
{
    Physics p;
    for (int i = 0; i < 16; ++i) {
        p.balls[i] = {
            glm::vec3(0.0f, Table::kBallR, 0.0f),
            glm::vec3(0.0f),
            glm::quat(1.0f, 0.0f, 0.0f, 0.0f),
            Table::kBallR,
            1.0f,
            false
        };
    }
    return p;
}

static void testCornerAndSidePocketCapture()
{
    Physics p = makeRackPhysics();
    for (auto &b : p.balls) { b.pocketed = true; }

    // Corner pocket
    p.balls[1].pocketed = false;
    p.balls[1].pos = glm::vec3(Table::kLength * 0.5f - 0.1f, Table::kBallR, Table::kWidth * 0.5f - 0.1f);

    // Side pocket
    p.balls[2].pocketed = false;
    p.balls[2].pos = glm::vec3(0.0f, Table::kBallR, -Table::kWidth * 0.5f + 0.1f);

    p.step();
    CHECK(p.balls[1].pocketed);
    CHECK(p.balls[2].pocketed);
}

static void testGroupAssignmentAndKeepTurn()
{
    Physics p = makeRackPhysics();
    GameState g;

    g.beginShot(p);
    p.balls[3].pocketed = true; // solid
    g.resolveShot(p);

    CHECK(g.phase == TurnPhase::Aiming);
    CHECK(g.currentPlayer == 0);
    CHECK(g.groups[0] == BallGroup::Solids);
    CHECK(g.groups[1] == BallGroup::Stripes);

    // Dry shot switches turn
    g.beginShot(p);
    g.resolveShot(p);
    CHECK(g.currentPlayer == 1);

    // Opponent potting their own stripe keeps turn
    g.beginShot(p);
    p.balls[10].pocketed = true;
    g.resolveShot(p);
    CHECK(g.currentPlayer == 1);

    // Potting opponent's solid switches turn
    g.beginShot(p);
    p.balls[2].pocketed = true;
    g.resolveShot(p);
    CHECK(g.currentPlayer == 0);
}

static void testScratchRespotsAndSwitchesTurn()
{
    Physics p = makeRackPhysics();
    GameState g;

    g.beginShot(p);
    p.balls[0].pocketed = true;
    g.resolveShot(p);

    CHECK(!p.balls[0].pocketed);
    CHECK(g.currentPlayer == 1);
    CHECK(g.phase == TurnPhase::BallInHand);
}

static void testBallInHandPlacementValidation()
{
    Physics p = makeRackPhysics();
    for (auto &b : p.balls) { b.pocketed = true; }
    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-Table::kLength * 0.25f, Table::kBallR, 0.0f);
    p.balls[1].pocketed = false;
    p.balls[1].pos = glm::vec3(1.0f, Table::kBallR, 0.0f);

    GameState g;
    g.phase = TurnPhase::BallInHand;

    // Out-of-bounds positions rejected
    CHECK(!g.isValidCuePlacement(p, glm::vec3(Table::kLength * 0.5f, Table::kBallR, 0.0f)));
    CHECK(!g.isValidCuePlacement(p, glm::vec3(-Table::kLength * 0.5f, Table::kBallR, 0.0f)));
    CHECK(!g.isValidCuePlacement(p, glm::vec3(0.0f, Table::kBallR, Table::kWidth * 0.5f)));
    CHECK(!g.isValidCuePlacement(p, glm::vec3(0.0f, Table::kBallR, -Table::kWidth * 0.5f)));

    // Overlapping another non-pocketed ball rejected
    CHECK(!g.isValidCuePlacement(p, glm::vec3(1.0f + Table::kBallR, Table::kBallR, 0.0f)));

    // Inside pocket radius rejected (corner and side)
    CHECK(!g.isValidCuePlacement(p, glm::vec3(Table::kLength * 0.5f - Table::kBallR, Table::kBallR,
                                              Table::kWidth * 0.5f - Table::kBallR)));
    CHECK(!g.isValidCuePlacement(p, glm::vec3(0.0f, Table::kBallR, -Table::kWidth * 0.5f + Table::kBallR)));

    // Invalid placeCueBall keeps BallInHand phase
    CHECK(!g.placeCueBall(p, glm::vec3(1.0f, Table::kBallR, 0.0f)));
    CHECK(g.phase == TurnPhase::BallInHand);

    // Valid position moves cue ball, clears velocity, and enters Aiming
    p.balls[0].vel = glm::vec3(1.0f, 0.0f, 0.0f);
    p.balls[0].angVel = glm::vec3(0.0f, 0.0f, 1.0f);
    const glm::vec3 validPos(-1.5f, Table::kBallR, 0.5f);
    CHECK(g.isValidCuePlacement(p, validPos));
    CHECK(g.placeCueBall(p, validPos));
    CHECK(g.phase == TurnPhase::Aiming);
    CHECK(p.balls[0].pos.x == validPos.x);
    CHECK(p.balls[0].pos.y == Table::kBallR);
    CHECK(p.balls[0].pos.z == validPos.z);
    CHECK(glm::length(p.balls[0].vel) == 0.0f);
    CHECK(glm::length(p.balls[0].angVel) == 0.0f);
}

static void testBallInHandNonSequentialBallNumbers()
{
    Physics p = makeRackPhysics();
    for (auto &b : p.balls) { b.pocketed = true; }

    // Swap cue ball (number 0) to index 5 and ball 5 to index 0.
    GameState g;
    g.ballNumbers[0] = 5;
    g.ballNumbers[5] = 0;
    g.phase = TurnPhase::BallInHand;

    const glm::vec3 objectBallPos(1.0f, Table::kBallR, 0.0f);
    p.balls[0].pocketed = false;
    p.balls[0].pos = objectBallPos;

    p.balls[5].pocketed = false;
    p.balls[5].pos = glm::vec3(-1.0f, Table::kBallR, 0.0f);
    p.balls[5].vel = glm::vec3(2.0f, 0.0f, 0.0f);
    p.balls[5].angVel = glm::vec3(0.0f, 0.0f, 1.0f);

    // Overlapping the non-cue ball at index 0 must be rejected.
    CHECK(!g.isValidCuePlacement(p, objectBallPos));

    // Placing at a valid position moves index 5 (the cue ball), not index 0.
    const glm::vec3 target(-1.5f, Table::kBallR, 0.5f);
    CHECK(g.isValidCuePlacement(p, target));
    CHECK(g.placeCueBall(p, target));
    CHECK(g.phase == TurnPhase::Aiming);
    CHECK(p.balls[5].pos.x == target.x);
    CHECK(p.balls[5].pos.z == target.z);
    CHECK(glm::length(p.balls[5].vel) == 0.0f);
    CHECK(glm::length(p.balls[5].angVel) == 0.0f);
    CHECK(p.balls[0].pos.x == objectBallPos.x);
    CHECK(p.balls[0].pos.z == objectBallPos.z);
}

static void testBallInHandAllowsPocketedBallOldPosition()
{
    Physics p = makeRackPhysics();
    for (auto &b : p.balls) { b.pocketed = true; }

    p.balls[0].pocketed = false;
    p.balls[0].pos = glm::vec3(-1.0f, Table::kBallR, 0.0f);

    // Leave ball 3 marked pocketed at a valid in-bounds table position.
    const glm::vec3 oldPocketedPos(0.5f, Table::kBallR, 0.25f);
    p.balls[3].pocketed = true;
    p.balls[3].pos = oldPocketedPos;

    GameState g;
    g.phase = TurnPhase::BallInHand;

    CHECK(g.isValidCuePlacement(p, oldPocketedPos));
    CHECK(g.placeCueBall(p, oldPocketedPos));
    CHECK(g.phase == TurnPhase::Aiming);
    CHECK(p.balls[0].pos.x == oldPocketedPos.x);
    CHECK(p.balls[0].pos.z == oldPocketedPos.z);
}

static void testEarlyEightBallLoses()
{
    Physics p = makeRackPhysics();
    GameState g;

    g.beginShot(p);
    p.balls[8].pocketed = true;
    g.resolveShot(p);

    CHECK(g.phase == TurnPhase::GameOver);
    CHECK(g.winner == 1);
}

static void testClearedGroupEightBallWins()
{
    Physics p = makeRackPhysics();
    GameState g;
    g.groups = {BallGroup::Solids, BallGroup::Stripes};
    for (int i = 1; i <= 7; ++i) { p.balls[i].pocketed = true; }

    g.beginShot(p);
    p.balls[8].pocketed = true;
    g.resolveShot(p);

    CHECK(g.phase == TurnPhase::GameOver);
    CHECK(g.winner == 0);
}

static void testScratchOnEightBallLoses()
{
    Physics p = makeRackPhysics();
    GameState g;
    g.groups = {BallGroup::Solids, BallGroup::Stripes};
    for (int i = 1; i <= 7; ++i) { p.balls[i].pocketed = true; }

    g.beginShot(p);
    p.balls[0].pocketed = true;
    p.balls[8].pocketed = true;
    g.resolveShot(p);

    CHECK(g.phase == TurnPhase::GameOver);
    CHECK(g.winner == 1);
    CHECK(!p.balls[0].pocketed);
}

int main()
{
    testCornerAndSidePocketCapture();
    testGroupAssignmentAndKeepTurn();
    testScratchRespotsAndSwitchesTurn();
    testBallInHandPlacementValidation();
    testBallInHandNonSequentialBallNumbers();
    testBallInHandAllowsPocketedBallOldPosition();
    testEarlyEightBallLoses();
    testClearedGroupEightBallWins();
    testScratchOnEightBallLoses();

    if (gFailures == 0) {
        std::cout << "[PASS] All headless 8-ball game rules tests passed.\n";
        return 0;
    }
    std::cerr << "[FAIL] " << gFailures << " check(s) failed.\n";
    return 1;
}
