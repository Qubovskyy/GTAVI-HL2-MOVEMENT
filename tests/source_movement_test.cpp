// The HL2 movement against what Source does.
//   build.bat builds and runs it.
#include <cassert>
#include <cmath>
#include <cstdio>

#include "source_movement.hpp"

using source::Input;
using source::Vec3;

static bool near(float a, float b, float eps = 0.05f) { return std::fabs(a - b) < eps; }

int main() {
    const float dt = 0.01f;  // 100 fps
    Vec3 v;
    Input w;
    w.forward = 1;
    for (int i = 0; i < 100; i++) source::move(v, true, 0, w, dt);
    assert(near(source::length2d(v), 190) && near(v.x, 0) && v.y > 0);  // runs at hl2_normspeed, facing +y
    Input sprint = w;
    sprint.sprint = true;
    for (int i = 0; i < 200; i++) source::move(v, true, 0, sprint, dt);
    assert(near(source::length2d(v), 320));

    for (int i = 0; i < 100; i++) source::move(v, true, 0, Input{}, dt);
    assert(source::length2d(v) == 0);  // friction stops within a second

    Input jump;
    jump.jump = true;
    bool jumped = source::move(v, true, 0, jump, dt);
    assert(jumped && near(v.z, std::sqrt(2 * 600.0f * 21) - 6, 0.01f));  // 158.7 minus Start- and the jump's FinishGravity
    assert(!source::move(v, false, 0, jump, dt));                         // no jump in the air

    // The jump's height, moved as the mod moves: Source's 21 units (GAMEMOVEMENT_JUMP_HEIGHT) less what the jump
    // frame's extra gravity takes, 20.2 at 100 fps as in Source (the mod's earlier order gave 19.4).
    Vec3 j;
    bool ground = true;
    float z = 0, peak = 0;
    for (int i = 0; i < 100; i++) {
        if (source::move(j, ground, 0, i == 0 ? jump : Input{}, dt)) ground = false;
        z += j.z * dt;
        if (z > peak) peak = z;
        if (z <= 0 && i > 0) ground = true, z = 0;
        source::finish_gravity(j, ground, dt);
    }
    assert(near(peak, 20.2f, 0.05f) && ground && j.z == 0);

    // HL2's jump boost while ducked is a tenth of the forward move (half when standing): 190 / 3 * 0.1, then air
    // acceleration up to the 30 cap.
    Vec3 dj;
    Input duck_jump = jump;
    duck_jump.forward = 1, duck_jump.ducked = true;
    source::move(dj, true, 0, duck_jump, dt);
    assert(near(dj.y, 190.0f / 3 * 0.1f * 2, 0.05f));

    // Air strafing: D held while turning right gains speed past the run speed.
    Vec3 a{0, 300, 0};
    Input d;
    d.side = 1;
    float yaw = 0;
    for (int i = 0; i < 100; i++) {
        yaw -= 1.5f;
        source::move(a, false, yaw, d, dt);
    }
    assert(source::length2d(a) > 330);

    // Accelerated back-hopping: facing against the travel at 400 u/s, a jump gives 2 * 400 - 285 = 515.
    Vec3 back{0, -400, 0};
    source::move(back, true, 0, jump, 0.0f);
    assert(near(source::length2d(back), 515));

    // Without the cap a jump keeps the speed (no boost when no forward move).
    source::Settings uncapped;
    uncapped.speed_cap = false;
    Vec3 fast{0, 400, 0};
    source::move(fast, true, 0, jump, 0.0f, uncapped);
    assert(near(source::length2d(fast), 400));

    std::puts("source movement: ok");
    return 0;
}
