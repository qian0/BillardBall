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
    CHECK(g.phase == TurnPhase::Aiming);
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
