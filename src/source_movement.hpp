// The Source engine's player movement as Half-Life 2 has it (CGameMovement and HL2's jump boost, from the
// Source SDK 2013), on its own: no game here, units are Source's (inches, seconds). The mod feeds it the
// player's velocity, the view's yaw and the keys, and gives the game back the velocity it returns.
#pragma once
#include <cmath>

namespace source {

// HL2's convars and player speeds.
struct Settings {
    float friction = 4.0f;         // sv_friction
    float stopspeed = 100.0f;      // sv_stopspeed
    float accelerate = 10.0f;      // sv_accelerate
    float airaccelerate = 10.0f;   // sv_airaccelerate
    float gravity = 600.0f;        // sv_gravity
    float air_speed_cap = 30.0f;   // CGameMovement::GetAirSpeedCap
    float jump_height = 21.0f;     // GAMEMOVEMENT_JUMP_HEIGHT
    float walk_speed = 150.0f;     // hl2_walkspeed
    float run_speed = 190.0f;      // hl2_normspeed
    float sprint_speed = 320.0f;   // hl2_sprintspeed
    float move_speed = 450.0f;     // cl_forwardspeed, cl_sidespeed
    // HL2's jump boost also takes away speed past 1.5x maxspeed, along the view: bunny hops do not build speed
    // (backwards they do: accelerated back-hopping). Off: a jump never takes speed away.
    bool speed_cap = true;
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
};

// What the player asks for this frame.
struct Input {
    float forward = 0;  // -1..1 (W/S, or the stick)
    float side = 0;     // -1..1 (D/A)
    bool jump = false;  // pressed this frame (Source needs a new press for every jump)
    bool sprint = false;
    bool walk = false;
    bool ducked = false;  // fully ducked (FL_DUCKING): a third of the speed on the ground, no sprint
};

inline float length2d(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y); }

// Friction on the ground (CGameMovement::Friction).
inline void friction(Vec3& vel, float dt, const Settings& s) {
    float speed = std::sqrt(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
    if (speed < 0.1f) return;
    float control = speed < s.stopspeed ? s.stopspeed : speed;
    float newspeed = speed - control * s.friction * dt;
    if (newspeed < 0) newspeed = 0;
    float scale = newspeed / speed;
    vel.x *= scale, vel.y *= scale, vel.z *= scale;
}

// CGameMovement::Accelerate.
inline void accelerate(Vec3& vel, Vec3 wishdir, float wishspeed, float accel, float dt) {
    float current = vel.x * wishdir.x + vel.y * wishdir.y + vel.z * wishdir.z;
    float add = wishspeed - current;
    if (add <= 0) return;
    float speed = accel * dt * wishspeed;
    if (speed > add) speed = add;
    vel.x += speed * wishdir.x, vel.y += speed * wishdir.y, vel.z += speed * wishdir.z;
}

// CGameMovement::AirAccelerate: the wish speed is capped at 30 for the "is it faster" test but not for the
// acceleration itself, which is what lets strafing in the air turn and gain speed.
inline void air_accelerate(Vec3& vel, Vec3 wishdir, float wishspeed, float accel, float dt, const Settings& s) {
    float capped = wishspeed > s.air_speed_cap ? s.air_speed_cap : wishspeed;
    float current = vel.x * wishdir.x + vel.y * wishdir.y + vel.z * wishdir.z;
    float add = capped - current;
    if (add <= 0) return;
    float speed = accel * wishspeed * dt;
    if (speed > add) speed = add;
    vel.x += speed * wishdir.x, vel.y += speed * wishdir.y, vel.z += speed * wishdir.z;
}

// One frame of FullWalkMove up to the move itself. `yaw_deg` is the view's yaw (0 = +y, counter-clockwise, as
// GTA's headings); `on_ground` is last frame's. The result says whether the player jumped this frame (then they
// are in the air). The caller moves the player with the velocity it leaves, finds the ground, then calls
// finish_gravity: Source moves with half a frame's gravity taken (StartGravity) and takes the rest after.
inline bool move(Vec3& vel, bool on_ground, float yaw_deg, const Input& in, float dt, const Settings& s = {}) {
    vel.z -= s.gravity * 0.5f * dt;  // StartGravity
    float maxspeed = in.sprint && !in.ducked ? s.sprint_speed : in.walk ? s.walk_speed : s.run_speed;
    // CheckParameters: the keys' move, scaled down to maxspeed.
    float fmove = in.forward * s.move_speed, smove = in.side * s.move_speed;
    float spd = std::sqrt(fmove * fmove + smove * smove);
    if (spd > maxspeed) fmove *= maxspeed / spd, smove *= maxspeed / spd;
    if (in.ducked && on_ground) fmove *= 0.33333333f, smove *= 0.33333333f;  // HandleDuckingSpeedCrop

    float yaw = yaw_deg * 3.14159265f / 180.0f;
    Vec3 forward{-std::sin(yaw), std::cos(yaw), 0}, right{std::cos(yaw), std::sin(yaw), 0};
    Vec3 wishvel{forward.x * fmove + right.x * smove, forward.y * fmove + right.y * smove, 0};
    float wishspeed = length2d(wishvel);
    Vec3 wishdir{0, 0, 0};
    if (wishspeed > 0) wishdir = {wishvel.x / wishspeed, wishvel.y / wishspeed, 0};
    if (wishspeed > maxspeed) wishspeed = maxspeed;

    bool jumped = false;
    if (on_ground && in.jump) {  // CheckJumpButton
        jumped = true;
        on_ground = false;
        // HL2's jump boost (#ifdef HL2_DLL): half the forward move added along the view, up to 1.5x maxspeed;
        // backwards when moving backwards, which is accelerated back-hopping.
        float perc = !in.sprint && !in.ducked ? 0.5f : 0.1f;
        float addition = std::fabs(fmove * perc);
        float most = maxspeed + maxspeed * perc;
        float newspeed = addition + length2d(vel);
        if (newspeed > most) addition -= newspeed - most;
        if (!s.speed_cap && addition < 0) addition = 0;
        if (fmove < 0) addition = -addition;
        vel.x += forward.x * addition, vel.y += forward.y * addition;
        float up = std::sqrt(2.0f * s.gravity * s.jump_height);
        vel.z = in.ducked ? up : vel.z + up;  // ducked it is set, else added to StartGravity's
        vel.z -= s.gravity * 0.5f * dt;       // CheckJumpButton's own FinishGravity
    }
    if (on_ground) {
        vel.z = 0;
        friction(vel, dt, s);
        accelerate(vel, wishdir, wishspeed, s.accelerate, dt);  // WalkMove
        vel.z = 0;
        if (length2d(vel) < 1.0f) vel = {};
    } else {
        air_accelerate(vel, wishdir, wishspeed, s.airaccelerate, dt, s);  // AirMove
    }
    return jumped;
}

// FinishGravity, after the move and finding the ground: the other half of the frame's gravity; none on the ground.
inline void finish_gravity(Vec3& vel, bool on_ground, float dt, const Settings& s = {}) {
    vel.z -= s.gravity * 0.5f * dt;
    if (on_ground) vel.z = 0;
}

}  // namespace source
