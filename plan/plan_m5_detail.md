# M5 — Cue Stick Input: Detailed Plan

## Goal
Player can aim by moving the mouse cursor over the table, see an aim line, and fire the cue ball
with Space. After balls come to rest the aiming state resets for the next shot.

---

## 1. State machine

Add a `Mode` enum to `AppContext`:

```cpp
enum class Mode { Aiming, InMotion };
```

Transitions:
- Start → `Aiming`
- Space pressed while `Aiming` → fire shot → `InMotion`
- `physics.allAtRest()` returns true while `InMotion` → `Aiming`

---

## 2. Aim direction — mouse-to-table ray cast

**Every `onCursorPos` event** (regardless of button state): compute the world point on the table
plane that the cursor points at, then derive the aim direction from cue ball to that point.

### Ray construction

```
NDC:       ndcX = (2*x/W) - 1,   ndcY = 1 - (2*y/H)
Eye space: eyeDir = vec4(invProj * vec4(ndcX, ndcY, -1, 1)); eyeDir.w = 0
World dir: worldDir = normalize(vec3(invView * eyeDir))
```

### Plane intersection

Table surface is `Y = kBallR`. Given ray origin `camera.position()` and direction `worldDir`:

```
t = (kBallR - origin.y) / worldDir.y          // valid only when worldDir.y < 0
tablePoint = origin + t * worldDir
aimDir = normalize(vec2(tablePoint.x - cueBall.pos.x,
                        tablePoint.z - cueBall.pos.z))
```

If the ray is parallel to the table (`|worldDir.y| < 0.001`) or the cursor points above the
horizon (`t <= 0`), keep the previous aim direction.

Store the result in `AppContext`:
```cpp
glm::vec2 aimDir = {1.0f, 0.0f};   // unit vector in XZ plane
```

The `projection` matrix is needed in the cursor callback. Add it to `AppContext` as a `const`
reference or copy — simplest is a pointer to a `glm::mat4 projection` that lives in `main`.

---

## 3. Power

```cpp
float power = 4.5f;   // impulse magnitude (m/s); same as the hardcoded M4 value
```

**Scroll wheel** adjusts power **only when `mode == Aiming`**; otherwise the existing camera zoom
runs. Clamp to `[0.5, 10.0]`. Update window title to show current power level.

```cpp
// in onScroll:
if (ctx->mode == Mode::Aiming) {
    ctx->power = glm::clamp(ctx->power + 0.5f * delta, 0.5f, 10.0f);
} else {
    ctx->camera->onScroll(delta);
}
```

---

## 4. Firing

In `onKey`, replace the hardcoded M4 impulse with:

```cpp
if (key == GLFW_KEY_SPACE && action == GLFW_PRESS && ctx->mode == Mode::Aiming) {
    auto& cb = ctx->physics->balls[0];
    cb.vel = glm::vec3(ctx->aimDir.x, 0.0f, ctx->aimDir.y) * ctx->power;
    ctx->mode = Mode::InMotion;
}
```

---

## 5. Aim line rendering

### 5a. New shader pair: `shaders/line.vert/frag`

Minimal color-only shaders — no normals, no texture, no lighting.

`line.vert`:
```glsl
#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uMVP;
void main() { gl_Position = uMVP * vec4(aPos, 1.0); }
```

`line.frag`:
```glsl
#version 330 core
uniform vec3 uColor;
out vec4 fragColor;
void main() { fragColor = vec4(uColor, 1.0); }
```

### 5b. New struct: `src/AimLine.hpp/cpp`

```cpp
struct AimLine {
    GLuint vao;
    GLuint vbo;      // dynamic — 2 × vec3, updated each frame

    static AimLine create();
    void update(glm::vec3 start, glm::vec3 end);
    void draw(Shader& shader, glm::mat4 vp) const;
    void destroy();
};
```

`update()` writes 2 vertices with `glBufferSubData(GL_ARRAY_BUFFER, 0, 6*sizeof(float), ...)`.
`draw()` calls `glDrawArrays(GL_LINES, 0, 2)` after setting `uMVP = vp` (model is identity).

### 5c. Aim line geometry

```
start = cueBall.pos (kBallR above table)
end   = start + vec3(aimDir.x, 0, aimDir.y) * power * 0.4f
```

The `* 0.4f` scale maps power=4.5 to ~1.8 world units — visible but not overdone.

### 5d. Draw call in main loop

After rendering the scene, if `mode == Aiming`:
```cpp
lineShader.use();
AimLine aimLine;          // created once at startup
aimLine.update(cueBallPos, lineEnd);
aimLine.draw(lineShader, projection * view);
```

---

## 6. InMotion → Aiming transition

In the main loop, after the physics accumulator:
```cpp
if (ctx.mode == Mode::InMotion && physics.allAtRest()) {
    ctx.mode = Mode::Aiming;
}
```

---

## 7. Window title

Update once per state change (or per frame, cheaply):
```cpp
// on entering Aiming:
glfwSetWindowTitle(window, "BillardBall — M5  [aim with mouse | scroll = power | Space = shoot]");
// on entering InMotion:
glfwSetWindowTitle(window, "BillardBall — M5  [balls in motion…]");
```

---

## 8. Files changed / added

| File | Change |
|------|--------|
| `src/main.cpp` | `Mode` enum, `aimDir`, `power` in `AppContext`; `projection` pointer in ctx; updated `onKey`, `onCursorPos`, `onScroll`; AimLine draw call; InMotion→Aiming transition |
| `src/AimLine.hpp` | New struct declaration |
| `src/AimLine.cpp` | `create`, `update`, `draw`, `destroy` |
| `shaders/line.vert` | New minimal vertex shader |
| `shaders/line.frag` | New minimal fragment shader |
| `CMakeLists.txt` | Add `AimLine.cpp` to source list |

`Physics.hpp/cpp` — **no changes needed**; `step()` and `allAtRest()` already exist.
`BallScene`, `TableScene`, `Camera` — **no changes**.

---

## 9. Unit test: `unit_tests/m5/m5_1_aimAndShoot.cpp`

- Full scene (BallScene + TableScene + AimLine) in Aiming mode at startup.
- Aim line visible pointing in initial direction.
- Space fires, balls scatter; aim line disappears while in motion.
- When balls rest, aim line reappears.
- Esc quits.
- Frozen shader copies in `unit_tests/m5/shaders/` (phong, flat, line).

---

## 10. Acceptance checklist

- [ ] Aim line points from cue ball toward mouse cursor on the table surface
- [ ] Aim line length scales visibly with power (scroll to adjust)
- [ ] Space fires the cue ball in the aimed direction
- [ ] Aim line hidden while balls are in motion
- [ ] Aim line reappears after all balls come to rest
- [ ] Camera orbit / pan / zoom still works in both modes
- [ ] No tunnelling or physics regression vs M4
