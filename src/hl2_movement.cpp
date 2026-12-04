// Half-Life 2 movement for GTA VI's player on foot: Source's friction, ground and air acceleration (air
// strafing, bunny hopping), its jump and HL2's jump boost (accelerated back-hopping), with a speedometer.
// The physics is source_movement.hpp; this file feeds it from the game and gives the velocity back.
//
// Needs VILoader and its gta6 game API. Keys as in HL2: WASD, Space jumps, Shift sprints, Alt walks; pad: left
// stick, A, left stick click. F6 or D-pad Left turns it on and off; the game starts with its own movement.
// Settings: mods\hl2_movement.ini.
//
// Build: build.bat
#include <atomic>
#include <cmath>
#include <cstdio>

#include "gta6.hpp"
#include "source_movement.hpp"

namespace {

// NativeDB 1.0.2.1 (ScriptHook VI, CC BY 4.0).
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77;            // () -> Ped
constexpr uint64_t GET_ENTITY_SPEED_VECTOR = 0x95BE623A0D24F67E;  // (Entity, BOOL relative) -> Vector3
constexpr uint64_t SET_ENTITY_VELOCITY = 0x91692E90E3664484;      // (Entity, Vector3)
constexpr uint64_t GET_GAMEPLAY_CAM_ROT = 0xA7D6A859FDAD2D4A;     // (int order) -> Vector3
constexpr uint64_t IS_ENTITY_IN_AIR = 0xB68DFF497791C813;         // (Entity) -> BOOL
constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077;           // (Entity) -> BOOL
constexpr uint64_t GET_FRAME_TIME = 0xEB31C3C7A18DFDD6;           // () -> float
constexpr uint64_t IS_PED_IN_ANY_VEHICLE = 0xE2DA35F466854298;    // (Ped, BOOL, BOOL, BOOL) -> BOOL
constexpr uint64_t IS_PED_SWIMMING = 0xED6A4B3D621CD89C;          // (Ped) -> BOOL
constexpr uint64_t IS_PED_RAGDOLL = 0xA7E3A4AAB81B1688;           // (Ped) -> BOOL
constexpr uint64_t IS_PED_CLIMBING = 0xB74019DCAC1734B0;          // (Ped) -> BOOL
constexpr uint64_t DISABLE_CONTROL_ACTION = 0xF863094301664992;   // (int group, Hash control, BOOL)

constexpr float METRES_PER_UNIT = 0.0254f;  // Source units are inches
constexpr int VK_SPACE = 0x20, VK_SHIFT = 0x10, VK_MENU = 0x12, VK_GAMEPAD_A = 0xC3, VK_GAMEPAD_LS = 0xD1,
              VK_GAMEPAD_DPAD_LEFT = 0xCD;

source::Settings settings;
std::atomic<bool> enabled{false};
std::atomic<bool> jump_pressed{false};  // set by a new press of the jump key, used by the next tick
uint32_t toggle_key = 0x75;             // F6
bool hud = true, take_controls = true;
float game_gravity = 9.81f;             // what the game adds between our frames, taken back in the air
float airborne_for = 0;                 // seconds left in which the player counts as in the air after a jump

float axis(int positive, int negative) { return (vi::key_down(positive) ? 1.0f : 0.0f) - (vi::key_down(negative) ? 1.0f : 0.0f); }

void load_settings() {
    enabled = vi::config("enabled", 0) != 0;
    hud = vi::config("hud", 1) != 0;
    take_controls = vi::config("take_controls", 1) != 0;
    toggle_key = static_cast<uint32_t>(vi::config("toggle_key", 0x75));
    game_gravity = static_cast<float>(vi::config("game_gravity", 9.81));
    auto set = [](const char* key, float& v) { v = static_cast<float>(vi::config(key, v)); };
    set("sv_friction", settings.friction);
    set("sv_stopspeed", settings.stopspeed);
    set("sv_accelerate", settings.accelerate);
    set("sv_airaccelerate", settings.airaccelerate);
    set("sv_gravity", settings.gravity);
    set("hl2_walkspeed", settings.walk_speed);
    set("hl2_normspeed", settings.run_speed);
    set("hl2_sprintspeed", settings.sprint_speed);
}

void speedometer(float speed, bool active) {
    if (!hud) return;
    char text[64];
    std::snprintf(text, sizeof text, active ? "%.0f u/s" : "%.0f u/s  (HL2 movement paused)", speed);
    float fill = speed / settings.sprint_speed;
    if (fill > 2) fill = 2;
    vi::Draw()
        .rect(0.42f, 0.90f, 0.16f, 0.045f, 0xA0101014)
        .line(0.43f, 0.935f, 0.43f + 0.07f * fill, 0.935f, 0.004f, speed > settings.sprint_speed ? 0xFFFF9A30 : 0xFFFFFFFF)
        .text(0.43f, 0.903f, 0.026f, 0xFFFFD040, text);
}

void tick() {
    if (!enabled) {
        vi::Draw clear;
        return;
    }
    bool jump = jump_pressed.exchange(false);
    gta6::Ped me = gta6::invoke<gta6::Ped>(PLAYER_PED_ID);
    gta6::Vector3 measured = gta6::invoke<gta6::Vector3>(GET_ENTITY_SPEED_VECTOR, me, gta6::BOOL{0});
    float speed = std::sqrt(measured.x * measured.x + measured.y * measured.y) / METRES_PER_UNIT;
    bool active = me.valid() && !gta6::invoke<gta6::BOOL>(IS_ENTITY_DEAD, me) &&
                  !gta6::invoke<gta6::BOOL>(IS_PED_IN_ANY_VEHICLE, me, gta6::BOOL{0}, gta6::BOOL{0}, gta6::BOOL{0}) &&
                  !gta6::invoke<gta6::BOOL>(IS_PED_SWIMMING, me) && !gta6::invoke<gta6::BOOL>(IS_PED_RAGDOLL, me) &&
                  !gta6::invoke<gta6::BOOL>(IS_PED_CLIMBING, me);
    speedometer(speed, active);
    if (!active) {
        airborne_for = 0;
        return;
    }
    if (take_controls) {  // the game's own walking and jumping off, so only this moves the player
        for (const char* control : {"INPUT_JUMP", "INPUT_SPRINT", "INPUT_MOVE_LR", "INPUT_MOVE_UD"})
            gta6::invoke(DISABLE_CONTROL_ACTION, 0, gta6::joaat(control), gta6::BOOL{1});
    }
    float dt = gta6::invoke<float>(GET_FRAME_TIME);
    if (!(dt > 0)) return;
    if (dt > 0.1f) dt = 0.1f;

    source::Input in;
    in.forward = axis('W', 'S');
    in.side = axis('D', 'A');
    if (auto pad = vi::pad(0)) {
        auto stick = [](int16_t v) { return std::abs(v) < 7849 ? 0.0f : v / 32767.0f; };  // XInput's dead zone
        if (in.forward == 0) in.forward = stick(pad->thumb_ly);
        if (in.side == 0) in.side = stick(pad->thumb_lx);
    }
    in.jump = jump;
    in.sprint = vi::key_down(VK_SHIFT) || vi::key_down(VK_GAMEPAD_LS);
    in.walk = vi::key_down(VK_MENU);

    airborne_for = airborne_for > dt ? airborne_for - dt : 0;
    bool on_ground = airborne_for == 0 && !gta6::invoke<gta6::BOOL>(IS_ENTITY_IN_AIR, me);
    source::Vec3 v{measured.x / METRES_PER_UNIT, measured.y / METRES_PER_UNIT,
                   (measured.z + (on_ground ? 0 : game_gravity * dt)) / METRES_PER_UNIT};
    float yaw = gta6::invoke<gta6::Vector3>(GET_GAMEPLAY_CAM_ROT, 2).z;
    if (source::move(v, on_ground, yaw, in, dt, settings)) airborne_for = 0.15f;  // until the game sees the jump

    // On the ground the game keeps its own vertical speed (slopes, stairs).
    gta6::Vector3 out{v.x * METRES_PER_UNIT, v.y * METRES_PER_UNIT, on_ground ? measured.z : v.z * METRES_PER_UNIT};
    gta6::invoke(SET_ENTITY_VELOCITY, me, out);
}

}  // namespace

VI_EXPORT int vi_mod_init(const ViApi* api) {
    if (!vi::init(api)) return 1;
    load_settings();
    vi::on_key([](uint32_t vk, bool down) {
        if (!down) return;
        if (vk == VK_SPACE || vk == VK_GAMEPAD_A) jump_pressed = true;
        if (vk == toggle_key || vk == VK_GAMEPAD_DPAD_LEFT) enabled = !enabled;
    });
    return 0;
}

VI_EXPORT void vi_mod_ready(const ViApi*) {
    if (!gta6::init()) {
        vi::log("the gta6 mod is not loaded: HL2 movement cannot run");
        vi::notify("HL2 movement: gta6.dll missing or not working", 10.0f);
        return;
    }
    gta6::on_tick(tick);
    vi::log("ready: F6 or D-pad Left toggles; WASD, Space, Shift, Alt");
}
