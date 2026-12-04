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
    assert(jumped && near(v.z, std::sqrt(2 * 600.0f * 21) - 3, 0.01f));  // 158.7 minus half a step of gravity
    assert(!source::move(v, false, 0, jump, dt));                         // no jump in the air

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

    std::puts("source movement: ok");
    return 0;
}
