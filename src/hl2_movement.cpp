// Half-Life 2's player for GTA VI on foot: first person with no body, and Source's movement: friction, ground
// and air acceleration (air strafing, bunny hopping), its jump and HL2's jump boost (accelerated back-hopping),
// with a speedometer.
//
// The game's own walking does not take a velocity from outside, so the mod moves the player itself, as Source
// moves Gordon: the ped is held still, and every frame the mod runs one frame of source_movement.hpp, traces the
// move against the world (rays: a hull of 0.8 m by 1.83 m, steps up to 18 units) and puts the ped where it ends.
//
// Needs VILoader and its gta6 game API. Keys as in HL2: WASD, Space jumps, Shift sprints, Alt walks; pad: left
// stick, A, left stick click. F1 or D-pad Left turns it on and off; the game starts with its own movement.
// Settings: mods\hl2_movement.ini.
//
// Build: build.bat
#define NOMINMAX
#include <windows.h>
#pragma comment(lib, "user32.lib")

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include "first_person.hpp"
#include "gta6.hpp"
#include "source_movement.hpp"

namespace {

using gta6::BOOL;
using gta6::Vector3;

// Natives run one by one under their own crash guard: one that crashes in this build is logged by name and
// not called again (the mod goes on without it), instead of the loader turning the whole mod off. Each
// native's first call is logged too.
std::set<const char*> called, broken;
#pragma warning(disable : 4324)  // padding for the 16-byte aligned slots is intended
struct NativeCall {
    uint64_t hash;
    alignas(16) uint64_t args[GTA6_MAX_SLOTS];
    uint32_t nargs;
    alignas(16) uint64_t ret[GTA6_MAX_SLOTS];
    uint32_t nret;
    int rc;
};
void run_native(void* p) {
    auto* c = static_cast<NativeCall*>(p);
    c->rc = gta6::invoke_raw(c->hash, c->args, c->nargs, c->ret, c->nret);
}
unsigned long guarded(void (*f)(void*), void* p) {
    __try {
        f(p);
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}
bool works(const char* name) { return !broken.count(name); }

uintptr_t handler_result = 0;
void run_handler(void* f) { handler_result = reinterpret_cast<uintptr_t (*)()>(f)(); }

template <typename R = void, typename... A>
R call(const char* name, uint64_t hash, const A&... a) {
    if (!works(name)) {
        if constexpr (std::is_void_v<R>) return;
        else return R{};
    }
    if (called.insert(name).second) vi::log(std::string("first call: ") + name);
    NativeCall c{};
    c.hash = hash;
    (gta6::detail::push(c.args, c.nargs, a), ...);
    if constexpr (!std::is_void_v<R>) c.nret = gta6::detail::slots<R>();
    if (unsigned long code = guarded(run_native, &c)) {
        broken.insert(name);
        char line[160];
        std::snprintf(line, sizeof line, "%s crashed (exception 0x%08lX): not called again", name, code);
        vi::log(line);
    } else if (c.rc == VI_E_CRASHED) {  // gta6 caught it and turned the native off: so does the mod
        broken.insert(name);
        vi::log(std::string(name) + " crashed in gta6: not called again");
    }
    if constexpr (!std::is_void_v<R>) {
        R r{};
        std::memcpy(&r, c.ret, sizeof r);
        return r;
    }
}
#define NATIVE(name) #name, name

// NativeDB 1.0.2.1 (ScriptHook VI, CC BY 4.0).
constexpr uint64_t PLAYER_PED_ID = 0x6471F11FF69D8A77;            // () -> Ped
constexpr uint64_t GET_ENTITY_COORDS = 0x6C660BB25792A0F9;        // (Entity, BOOL alive) -> Vector3
constexpr uint64_t SET_ENTITY_COORDS = 0xF9F5FD94F97BC258;        // (Entity, Vector3, BOOL, BOOL, BOOL, BOOL clear, float)
constexpr uint64_t SET_ENTITY_COORDS_NO_OFFSET = 0x53E25C7ADC65CCAE;  // (Entity, Vector3, BOOL, BOOL, BOOL, float)
constexpr uint64_t SET_ENTITY_VELOCITY = 0x91692E90E3664484;      // (Entity, Vector3)
constexpr uint64_t FREEZE_ENTITY_POSITION = 0x294E68AB82610485;   // (Entity, BOOL)
constexpr uint64_t SET_ENTITY_VISIBLE = 0x37B27ED0E86B4B03;       // (Entity, BOOL)
constexpr uint64_t GET_ENTITY_ROTATION = 0x3CD34B701F635079;      // (Entity, int order) -> Vector3
constexpr uint64_t SET_ENTITY_ROTATION = 0x0121BBE16337CEB2;      // (Entity, Vector3, int order, BOOL)
constexpr uint64_t GET_GAMEPLAY_CAM_ROT = 0xA7D6A859FDAD2D4A;     // (int order) -> Vector3
constexpr uint64_t IS_ENTITY_DEAD = 0x18AFB44582A4E077;           // (Entity) -> BOOL
constexpr uint64_t GET_FRAME_TIME = 0xEB31C3C7A18DFDD6;           // () -> float
constexpr uint64_t IS_PED_IN_ANY_VEHICLE = 0xE2DA35F466854298;    // (Ped, BOOL, BOOL, BOOL) -> BOOL
constexpr uint64_t IS_PED_SWIMMING = 0xED6A4B3D621CD89C;          // (Ped) -> BOOL
constexpr uint64_t IS_PED_RAGDOLL = 0xA7E3A4AAB81B1688;           // (Ped) -> BOOL
constexpr uint64_t DISABLE_CONTROL_ACTION = 0xF863094301664992;   // (int group, Hash control, BOOL)
constexpr uint64_t CREATE_CAMERA = 0x15B993B9A8320786;            // (Hash camHash, BOOL active) -> Cam
constexpr uint64_t DESTROY_CAM = 0x2802AEBAB1981F49;              // (Cam, BOOL)
constexpr uint64_t SET_CAM_ACTIVE = 0x9EC7FF3778D6A435;           // (Cam, BOOL)
constexpr uint64_t RENDER_SCRIPT_CAMS = 0x1B6BD1B0CCD7EE98;       // (BOOL render, BOOL ease, int time, BOOL, BOOL, int)
constexpr uint64_t SET_CAM_COORD = 0x611B6219061182BE;            // (Cam, Vector3, BOOL)
constexpr uint64_t SET_CAM_ROT = 0xF52878E69C20597E;              // (Cam, Vector3 rot in radians, int order, BOOL)
constexpr uint64_t SET_CAM_FOV = 0x77262BD6D89991A6;              // (Cam, float)
// A ray, answered at once; then its result: status, hit, end, normal, entity hit.
constexpr uint64_t SHAPE_TEST_LOS_PROBE_NOW = 0x5CE1AA79C886F927;  // (Vector3, Vector3, int flags, Entity, int) -> int
constexpr uint64_t GET_SHAPE_TEST_RESULT = 0xAEF704E212175383;     // (int, BOOL*, Vector3*, Vector3*, Entity*, BOOL) -> int

constexpr float M = 0.0254f;          // metres per Source unit (an inch)
constexpr float RADIUS = 16 * M;      // HL2's hull: 32 x 32 x 72 units
constexpr float HEIGHT = 72 * M;
constexpr float DUCK_HEIGHT = 36 * M; // ducked hull (the eyes drop as much: 64 -> 28)
constexpr float DUCK_DROP = HEIGHT - DUCK_HEIGHT;
constexpr float TIME_TO_DUCK = 0.4f, TIME_TO_UNDUCK = 0.2f;
constexpr float STEP = 18 * M;        // sv_stepsize
constexpr float NON_JUMP_VELOCITY = 140;  // faster up than this and the player is not on the ground
constexpr float MIN_FLOOR = 0.7f;     // a floor's normal points at least this much up

constexpr float EYE = 64 * M;         // VEC_VIEW: the eyes above the feet (ducked: 28 units)

constexpr int PAD_A = 0xC3, PAD_B = 0xC4, PAD_LS = 0xD1, PAD_DPAD_LEFT = 0xCD;

source::Settings settings;
std::atomic<bool> enabled{false};
std::atomic<bool> jump_pressed{false};  // set by a new press of the jump key, used by the next tick
uint32_t toggle_key = VK_F1;
bool hud = true, use_first_person = true, hide_body = true, have_first_person = false;
bool freeze = false;  // hold the ped with FREEZE_ENTITY_POSITION (off: the game turns it with the mouse in first person)
bool autobhop = true;        // holding jump jumps again on landing
// 0: the game's camera, turned 1:1 with the raw mouse by Vodka and Larp. 1: the mod's own camera at HL2's eye height
// with its own raw mouse (Vodka takes the mouse back from it). 2: the mod's camera at HL2's eye height and fov,
// turned by the game's camera (so by Vodka's or Larp's mouse).
int own_camera = 2;
float sensitivity = 3.0f;    // HL2's: degrees per mouse count = sensitivity * 0.022 (m_yaw, m_pitch)
float stick_speed = 200.0f;  // degrees per second at full right stick
float fov = 60.0f;           // vertical; HL2's 75 at 4:3
int trace_flags = 1;  // map only: a ray that hits an entity crashes in GET_SHAPE_TEST_RESULT (it makes the entity a script handle)

// The player as the mod moves them: feet in the world (metres), velocity in units/s.
bool held = false;        // the ped is ours: frozen, moved by us
Vector3 feet{};
Vector3 last_root{};  // where the ped was last put (the log says how far the game has it from there)
float root_above_feet = 1.0f;  // GET_ENTITY_COORDS' point above the feet

source::Vec3 vel{};
bool on_ground = true;
bool ducked = false;      // the hull is the ducked one
float duck_amount = 0;    // 0..1: how far the eyes are down
gta6::Ped held_ped{};
std::string problem;  // shown under the speedometer when the mod cannot move the player

float axis(int positive, int negative) { return (vi::key_down(positive) ? 1.0f : 0.0f) - (vi::key_down(negative) ? 1.0f : 0.0f); }

void load_settings() {
    enabled = vi::config("enabled", 0) != 0;
    hud = vi::config("hud", 1) != 0;
    use_first_person = vi::config("first_person", 1) != 0;
    hide_body = vi::config("hide_body", 1) != 0;
    freeze = vi::config("freeze", 0) != 0;
    trace_flags = static_cast<int>(vi::config("trace_flags", 1));
    toggle_key = static_cast<uint32_t>(vi::config("toggle_key", VK_F1));
    autobhop = vi::config("autobhop", 1) != 0;
    own_camera = static_cast<int>(vi::config("own_camera", 2));
    sensitivity = static_cast<float>(vi::config("sensitivity", 3.0));
    stick_speed = static_cast<float>(vi::config("stick_speed", 200.0));
    fov = static_cast<float>(vi::config("fov", 60.0));
    auto set = [](const char* key, float& v) { v = static_cast<float>(vi::config(key, v)); };
    set("sv_friction", settings.friction);
    set("sv_stopspeed", settings.stopspeed);
    set("sv_accelerate", settings.accelerate);
    set("sv_airaccelerate", settings.airaccelerate);
    set("sv_gravity", settings.gravity);
    set("hl2_walkspeed", settings.walk_speed);
    set("hl2_normspeed", settings.run_speed);
    set("hl2_sprintspeed", settings.sprint_speed);
    settings.speed_cap = vi::config("speed_cap", 0) != 0;
}

// --- traces ---

struct Trace {
    bool hit = false;
    float fraction = 1;  // how far along the ray it hit
    Vector3 end{}, normal{};
    int status = 0;
};

Vector3 add(Vector3 a, float x, float y, float z) { return Vector3{a.x + x, a.y + y, a.z + z}; }

// GET_SHAPE_TEST_RESULT reads the result with the game's own function, then makes a script handle of the entity
// the ray hit, and that crashes now and then (on some of the map's objects). The mod needs no handle: it calls
// that function itself and checks the hit as the native does, in the game's entity table.
// `push rsi..rbx; sub rsp,68h; mov rbx,rdx; lea rdx,[rsp+20h]; ...; call read; cmp eax,2; ...; mov rdx,[entities]`
constexpr const char* RESULT_NATIVE = "56 57 55 53 48 83 EC 68 48 89 D3 48 8D 54 24 20 C5 F8 57 C0 48 B8 00 00 00 00 FF FF "
                                      "FF FF 4C 89 CE 4C 89 C7 C5 FC 11 42 10 C5 FC 11 02 48 89 42 20 C5 F8 77 E8 ?? ?? ?? ?? "
                                      "83 F8 02 74 ?? 48 83 C4 68 5B 5D 5F 5E C3 48 8B 15";
using ReadResult = int (*)(int handle, void* out);
ReadResult read_result = nullptr;
uintptr_t entities_at = 0;  // the game's entity table holder: its +0x28 is 16-byte {entity, u16 generation} slots

struct RawResult {
    alignas(16) float end[4];
    alignas(16) float normal[4];
    uint64_t ref;  // the hit entity: slot in the low 16 bits, generation in the high 16
    uint8_t rest[0x28];
};
struct ReadCall {
    int handle, status;
    RawResult* out;
};
void run_read(void* p) {
    auto* c = static_cast<ReadCall*>(p);
    c->status = read_result(c->handle, c->out);
}

void find_result_reader() {
    auto at = vi::find(RESULT_NATIVE);
    if (!at) return vi::log("the game's ray result reader was not found: GET_SHAPE_TEST_RESULT is used (it can crash)");
    read_result = reinterpret_cast<ReadResult>(vi::rip_relative(*at + 0x34, 1, 5).value_or(0));
    entities_at = vi::rip_relative(*at + 0x47, 3, 7).value_or(0);
    if (!read_result || !entities_at) read_result = nullptr;
}

// Status 2 = done; `hit` as the native says it: the hit entity's slot is in use by that generation.
int read_ray(int handle, BOOL& hit, Vector3& end, Vector3& normal) {
    RawResult r{};
    r.ref = 0xFFFFFFFF00000000ull;
    ReadCall c{handle, 0, &r};
    if (guarded(run_read, &c)) {
        read_result = nullptr;
        vi::log("the game's ray result reader crashed: GET_SHAPE_TEST_RESULT is used from now on");
        return 0;
    }
    hit = 0;
    if (c.status != 2) return c.status;
    uint32_t ref = static_cast<uint32_t>(r.ref);
    auto table = vi::read<uintptr_t>(entities_at).value_or(0);
    auto slots = table ? vi::read<uintptr_t>(table + 0x28).value_or(0) : 0;
    uintptr_t slot = slots + static_cast<uintptr_t>(ref & 0xFFFF) * 16;
    if (slots && vi::read<uint16_t>(slot + 8).value_or(0xFFFF) == (ref >> 16) && vi::read<uintptr_t>(slot).value_or(0))
        hit = 1;
    end = Vector3{r.end[0], r.end[1], r.end[2]};
    normal = Vector3{r.normal[0], r.normal[1], r.normal[2]};
    return c.status;
}

Trace trace(gta6::Ped me, Vector3 from, Vector3 to) {
    Trace t;
    // As outside any game script: with one, the result makes a script handle of what the ray hit, and crashes on
    // the map.
    gta6::NoScript no_script;
    int handle = call<int>(NATIVE(SHAPE_TEST_LOS_PROBE_NOW), from, to, trace_flags, me, 7);
    if (handle == 0) return t;

    BOOL hit = 0;
    alignas(16) Vector3 end{}, normal{};
    alignas(16) uint64_t entity[4] = {};
    if (read_result) t.status = read_ray(handle, hit, end, normal);
    else t.status = call<int>(NATIVE(GET_SHAPE_TEST_RESULT), handle, &hit, &end, &normal, entity, BOOL{0});
    if (!hit) return t;
    float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
    float len = std::sqrt(dx * dx + dy * dy + dz * dz);
    float ex = end.x - from.x, ey = end.y - from.y, ez = end.z - from.z;
    t.hit = true;
    t.fraction = len > 0 ? std::sqrt(ex * ex + ey * ey + ez * ez) / len : 0;
    t.end = end;
    t.normal = normal;
    return t;
}

// The ground under the feet, looking from `above` down to `below` metres around them.
Trace ground(gta6::Ped me, Vector3 at, float above, float below) {
    return trace(me, add(at, 0, 0, above), add(at, 0, 0, -below));
}

// --- taking the ped and giving it back ---

void camera_off();

void release(gta6::Ped me, bool keep_speed) {
    camera_off();
    if (!held) return;
    held = false;
    if (freeze) call(NATIVE(FREEZE_ENTITY_POSITION), me, BOOL{0});
    call(NATIVE(SET_ENTITY_VISIBLE), me, BOOL{1});
    if (keep_speed) call(NATIVE(SET_ENTITY_VELOCITY), me, Vector3{vel.x * M, vel.y * M, vel.z * M});
}

// Takes the ped where it stands; false (and `problem` says why) if the world cannot be traced.
bool take(gta6::Ped me) {
    Vector3 root = call<Vector3>(NATIVE(GET_ENTITY_COORDS), me, BOOL{0});
    Trace down = ground(me, root, 0.2f, 3.0f);
    const char* no_ground = "no ground under the player yet";
    if (!down.hit && problem == no_ground) return false;  // tried again every frame, told once
    char line[200];
    std::snprintf(line, sizeof line, "take: at %.2f %.2f %.2f, ground ray status %d hit %d at z %.2f normal z %.2f",
                  root.x, root.y, root.z, down.status, down.hit ? 1 : 0, down.end.z, down.normal.z);
    vi::log(line);
    if (!down.hit) {
        problem = no_ground;
        return false;
    }
    problem.clear();
    root_above_feet = root.z - down.end.z;
    if (root_above_feet < 0.2f || root_above_feet > 2.0f) root_above_feet = 1.0f;
    feet = Vector3{root.x, root.y, down.end.z};
    vel = {};
    on_ground = true;
    ducked = false, duck_amount = 0;
    held = true;
    held_ped = me;
    if (freeze) call(NATIVE(FREEZE_ENTITY_POSITION), me, BOOL{1});
    return true;
}

// --- the mouse, read raw ---
// The mod's own mouse: raw counts (no smoothing, no acceleration) from a window of its own, while the mod's
// camera is on. Raw input goes to one window per process, so the game's (the launcher's) registration is saved and
// given back when the camera goes off.
std::atomic<long> mouse_dx{0}, mouse_dy{0};
HWND raw_window = nullptr;
std::vector<RAWINPUTDEVICE> saved_raw;
bool mouse_ours = false;

LRESULT CALLBACK raw_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INPUT) {
        RAWINPUT in;
        UINT size = sizeof in;
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &in, &size, sizeof(RAWINPUTHEADER)) != UINT(-1) &&
            in.header.dwType == RIM_TYPEMOUSE && !(in.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            mouse_dx += in.data.mouse.lLastX;
            mouse_dy += in.data.mouse.lLastY;
        }
    }
    return DefWindowProcA(w, msg, wp, lp);
}

void start_raw_thread() {
    CreateThread(nullptr, 0, [](void*) -> DWORD {
        WNDCLASSA wc{};
        wc.lpfnWndProc = raw_proc;
        wc.hInstance = GetModuleHandleA(nullptr);
        wc.lpszClassName = "hl2_movement_mouse";
        RegisterClassA(&wc);
        raw_window = CreateWindowExA(0, wc.lpszClassName, "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
        MSG m;
        while (GetMessageA(&m, nullptr, 0, 0) > 0) DispatchMessageA(&m);
        return 0;
    }, nullptr, 0, nullptr);
}

void take_mouse(bool on) {
    if (on == mouse_ours || !raw_window) return;
    if (on) {
        UINT n = 0;
        GetRegisteredRawInputDevices(nullptr, &n, sizeof(RAWINPUTDEVICE));
        saved_raw.resize(n);
        if (n && GetRegisteredRawInputDevices(saved_raw.data(), &n, sizeof(RAWINPUTDEVICE)) == UINT(-1)) saved_raw.clear();
        RAWINPUTDEVICE mouse{1, 2, RIDEV_INPUTSINK, raw_window};  // generic desktop, mouse
        if (!RegisterRawInputDevices(&mouse, 1, sizeof mouse)) {
            vi::log("could not read the mouse raw: the camera turns with the pad only");
            return;
        }
        mouse_dx = mouse_dy = 0;
    } else {
        ClipCursor(nullptr);
        bool restored = false;
        for (auto& d : saved_raw)
            if (d.usUsagePage == 1 && d.usUsage == 2) restored = RegisterRawInputDevices(&d, 1, sizeof d);
        if (!restored) {
            RAWINPUTDEVICE none{1, 2, RIDEV_REMOVE, nullptr};
            RegisterRawInputDevices(&none, 1, sizeof none);
        }
    }
    mouse_ours = on;
}

// Each frame the camera is on: the cursor held in the bottom right corner of the game's window while it is in
// front, where it is (nearly) out of sight; the mouse is read raw, not from it.
void hold_cursor() {
    auto window = static_cast<HWND>(vi::api()->game_window());
    RECT r;
    if (!window || GetForegroundWindow() != window || !GetClientRect(window, &r)) return;
    POINT mid{r.right - 1, r.bottom - 1};
    ClientToScreen(window, &mid);
    RECT dot{mid.x, mid.y, mid.x + 1, mid.y + 1};
    ClipCursor(&dot);
}

// --- the mod's camera: HL2's view at the eyes, turned by the mouse with no limit ---
gta6::Cam cam = 0;

// The game's getter of the running script's handler, which a camera is given to: null outside a script with one
// (the native then crashes inside, holding the natives' lock). gta6 lends the ticks such a script when it can.
using HandlerFn = uintptr_t (*)();
HandlerFn script_handler = nullptr;
bool can_make_things() {
    handler_result = 0;
    return script_handler && guarded(run_handler, reinterpret_cast<void*>(script_handler)) == 0 && handler_result != 0;
}
float look_yaw = 0, look_pitch = 0;  // degrees: GTA's heading (counter-clockwise), pitch up positive

bool camera_on(float start_yaw, float start_pitch) {
    if (cam) return true;
    if (!own_camera || !works("CREATE_CAMERA")) return false;
    if (!can_make_things()) {
        static bool told = false;
        if (!told) told = true, vi::log("no game script to make the camera in yet: the game's camera until there is one");
        return false;
    }
    cam = call<gta6::Cam>(NATIVE(CREATE_CAMERA), gta6::joaat("DEFAULT_SCRIPTED_CAMERA"), BOOL{1});
    if (!cam) {
        vi::log("the game made no camera: the game's camera stays");
        broken.insert("CREATE_CAMERA");
        return false;
    }
    look_yaw = start_yaw, look_pitch = start_pitch;
    call(NATIVE(SET_CAM_ACTIVE), cam, BOOL{1});
    call(NATIVE(SET_CAM_FOV), cam, fov);
    call(NATIVE(RENDER_SCRIPT_CAMS), BOOL{1}, BOOL{0}, 0, BOOL{1}, BOOL{0}, 0);
    if (own_camera == 1) take_mouse(true);
    return true;
}

void camera_off() {
    take_mouse(false);
    if (!cam) return;
    if (!can_make_things()) {
        vi::log("no game script to take the camera down in: it stays until the next frame that has one");
        return;
    }
    call(NATIVE(RENDER_SCRIPT_CAMS), BOOL{0}, BOOL{0}, 0, BOOL{1}, BOOL{0}, 0);
    call(NATIVE(DESTROY_CAM), cam, BOOL{0});
    cam = 0;
}

float view_yaw(gta6::Ped me);

// The mouse's and the right stick's turn since the last frame; or (own_camera 2) the game camera's view.
void look(gta6::Ped me, float dt) {
    if (own_camera == 2) {
        look_yaw = view_yaw(me);
        look_pitch = std::clamp(call<Vector3>(NATIVE(GET_GAMEPLAY_CAM_ROT), 2).x * 57.29578f, -89.0f, 89.0f);
        return;
    }
    float k = sensitivity * 0.022f;
    look_yaw -= mouse_dx.exchange(0) * k;
    look_pitch -= mouse_dy.exchange(0) * k;
    if (auto pad = vi::pad(0)) {
        auto stick = [](int16_t v) { return std::abs(v) < 8689 ? 0.0f : v / 32767.0f; };  // XInput's right dead zone
        look_yaw -= stick(pad->thumb_rx) * stick_speed * dt;
        look_pitch += stick(pad->thumb_ry) * stick_speed * dt;
    }
    look_yaw = std::remainder(look_yaw, 360.0f);
    look_pitch = std::clamp(look_pitch, -89.0f, 89.0f);  // cl_pitchup, cl_pitchdown
    hold_cursor();
}

void place_camera() {
    if (!cam) return;
    Vector3 eye = add(feet, 0, 0, EYE - DUCK_DROP * duck_amount);
    call(NATIVE(SET_CAM_COORD), cam, eye, BOOL{0});
    constexpr float RAD = 3.14159265f / 180;  // this build's camera rotations are in radians (as GET_GAMEPLAY_CAM_ROT's)
    call(NATIVE(SET_CAM_ROT), cam, Vector3{look_pitch * RAD, 0, look_yaw * RAD}, 2, BOOL{0});
    if (!works("SET_CAM_COORD") || !works("SET_CAM_ROT")) camera_off(), own_camera = 0;
}

// --- one frame of Source's movement against the world ---

// Where the player looks, as a GTA heading in degrees (0 = +y, counter-clockwise). GET_GAMEPLAY_CAM_ROT gives
// radians in this build (the game's matrix-to-angles function has no degree conversion). The ped is turned to
// it too: the game's first-person camera turns only so far from the way the body faces, and the mod holds the
// body, so the game's own turning does not happen.
float last_yaw = 0;
float view_yaw(gta6::Ped me) {
    float cam_z = call<Vector3>(NATIVE(GET_GAMEPLAY_CAM_ROT), 2).z;
    last_yaw = cam_z * 57.29578f;
    Vector3 body = call<Vector3>(NATIVE(GET_ENTITY_ROTATION), me, 2);
    static bool body_in_degrees = false;  // in case the entity's rotation is in degrees after all
    if (std::fabs(body.x) > 6.3f || std::fabs(body.y) > 6.3f || std::fabs(body.z) > 6.3f) body_in_degrees = true;
    body.z = body_in_degrees ? last_yaw : cam_z;
    call(NATIVE(SET_ENTITY_ROTATION), me, body, 2, BOOL{0});
    return last_yaw;
}

// CGameMovement::TryPlayerMove, on the horizontal: up to four bumps, each sliding along what it hit.
void slide(gta6::Ped me, float dt) {
    float dx = vel.x * M * dt, dy = vel.y * M * dt;
    for (int bump = 0; bump < 4; ++bump) {
        float len = std::sqrt(dx * dx + dy * dy);
        if (len < 1e-5f) return;
        float ux = dx / len, uy = dy / len, reach = len + RADIUS;
        float best = 1;
        Vector3 normal{};
        float height = ducked ? DUCK_HEIGHT : HEIGHT;
        for (float h : {std::min(STEP + 0.05f, height * 0.5f), height * 0.5f, height - 0.1f}) {
            Vector3 from = add(feet, 0, 0, h);
            Trace t = trace(me, from, add(from, ux * reach, uy * reach, 0));
            if (!t.hit) continue;
            float f = (t.fraction * reach - RADIUS) / len;
            if (f < 0) f = 0;
            if (f < best) best = f, normal = t.normal;
        }
        feet = add(feet, dx * best, dy * best, 0);
        if (best >= 1) return;
        // ClipVelocity on the wall's horizontal normal.
        float nl = std::sqrt(normal.x * normal.x + normal.y * normal.y);
        if (nl < 1e-4f) return;
        float nx = normal.x / nl, ny = normal.y / nl;
        dx *= 1 - best, dy *= 1 - best;
        float into = dx * nx + dy * ny;
        dx -= nx * into, dy -= ny * into;
        float vin = vel.x * nx + vel.y * ny;
        if (vin < 0) vel.x -= nx * vin, vel.y -= ny * vin;
    }
}

// The hull's sides: rays from the middle out to its radius all round, at the knees and the eyes. The rays of
// slide() look only along the move, so a wall met at a slant could come right up to the eyes (and the camera
// see through it); the nearest one pushes the feet back out along its normal, a few times for corners.
void push_out(gta6::Ped me) {
    float height = ducked ? DUCK_HEIGHT : HEIGHT;
    for (int pass = 0; pass < 3; ++pass) {
        float deepest = 0, nx = 0, ny = 0;
        for (float h : {std::min(STEP + 0.05f, height * 0.5f), height - 0.1f}) {
            Vector3 from = add(feet, 0, 0, h);
            for (int i = 0; i < 8; ++i) {
                float a = i * 0.7853982f, ux = std::cos(a), uy = std::sin(a);
                Trace t = trace(me, from, add(from, ux * RADIUS, uy * RADIUS, 0));
                float nl = std::sqrt(t.normal.x * t.normal.x + t.normal.y * t.normal.y);
                if (!t.hit || t.normal.z >= MIN_FLOOR || nl < 1e-3f) continue;
                float wx = t.normal.x / nl, wy = t.normal.y / nl;
                float gap = t.fraction * RADIUS * -(ux * wx + uy * wy);  // from the middle to the wall's plane
                if (RADIUS - gap > deepest) deepest = RADIUS - gap, nx = wx, ny = wy;
            }
        }
        if (deepest < 0.005f) return;
        feet = add(feet, nx * deepest, ny * deepest, 0);
        float vin = vel.x * nx + vel.y * ny;
        if (vin < 0) vel.x -= nx * vin, vel.y -= ny * vin;
    }
}

// CGameMovement::Duck: on the ground the eyes go down over 0.4 s; in the air the legs come up at once (the
// eyes stay), which is the duck jump. Standing up needs room: above on the ground, below in the air.
void duck(gta6::Ped me, bool want, float dt) {
    if (want && !ducked) {
        ducked = true;
        if (!on_ground) feet.z += DUCK_DROP, duck_amount = 1;
    } else if (!want && ducked) {
        if (on_ground) {
            Vector3 head = add(feet, 0, 0, DUCK_HEIGHT - 0.05f);
            if (!trace(me, head, add(head, 0, 0, DUCK_DROP + 0.05f)).hit) ducked = false;
        } else if (!trace(me, add(feet, 0, 0, 0.02f), add(feet, 0, 0, -DUCK_DROP)).hit) {
            ducked = false, feet.z -= DUCK_DROP, duck_amount = 0;
        }
    }
    duck_amount = ducked ? std::min(1.0f, duck_amount + dt / TIME_TO_DUCK) : std::max(0.0f, duck_amount - dt / TIME_TO_UNDUCK);
}

void move(gta6::Ped me, source::Input in, bool want_duck, float dt) {
    float yaw = cam ? (last_yaw = look_yaw) : view_yaw(me);
    duck(me, want_duck, dt);
    in.ducked = ducked && duck_amount >= 1;
    if (source::move(vel, on_ground, yaw, in, dt, settings)) on_ground = false;  // jumped: rises this frame
    slide(me, dt);
    push_out(me);

    float dz = vel.z * M * dt;
    float was_z = feet.z;
    if (dz > 0) {  // the head against a ceiling
        Vector3 head = add(feet, 0, 0, (ducked ? DUCK_HEIGHT : HEIGHT) - 0.05f);
        Trace t = trace(me, head, add(head, 0, 0, dz + 0.05f));
        if (t.hit) dz = std::max(0.0f, t.fraction * (dz + 0.05f) - 0.05f), vel.z = 0;
    }
    if (!on_ground) feet.z += dz;

    // CategorizePosition and StayOnGround: a floor within a step below (or under the fall) holds the feet.
    float top = std::max(was_z, feet.z) - feet.z + STEP + 0.05f;
    float below = on_ground ? STEP : 0.02f;
    Trace t = ground(me, feet, top, below);
    if (t.hit && t.normal.z >= MIN_FLOOR && vel.z <= NON_JUMP_VELOCITY) {
        feet.z = t.end.z;
        on_ground = true;
        if (vel.z < 0) vel.z = 0;
    } else {
        on_ground = false;
    }
    source::finish_gravity(vel, on_ground, dt, settings);

    // The first way of placing the ped that works in this build; the game's own fall is taken out each frame.
    // NO_OFFSET puts the point GET_ENTITY_COORDS reads where it is told, so no height correction is needed.
    Vector3 root = add(feet, 0, 0, root_above_feet - DUCK_DROP * duck_amount);  // ducked: the ped (and the eyes) lower
    last_root = root;
    if (works("SET_ENTITY_COORDS_NO_OFFSET"))
        call(NATIVE(SET_ENTITY_COORDS_NO_OFFSET), me, root, BOOL{1}, BOOL{1}, BOOL{0}, 0.0f);  // keep tasks (0 cleared the turning every frame), keep IK, no warp
    else if (works("SET_ENTITY_COORDS"))
        call(NATIVE(SET_ENTITY_COORDS), me, root, BOOL{0}, BOOL{0}, BOOL{0}, BOOL{0}, 0.0f);
    if (!works("SET_ENTITY_COORDS") && !works("SET_ENTITY_COORDS_NO_OFFSET")) {
        problem = "the game crashed every way of placing the player (see viloader.log)";
        release(me, false);
        return;
    }
    if (!freeze) call(NATIVE(SET_ENTITY_VELOCITY), me, Vector3{});
    place_camera();
}

// --- the frame ---

void speedometer(float speed, const char* note) {
    if (!hud) return;
    char text[160];
    if (note && *note) std::snprintf(text, sizeof text, "%.0f u/s  (%s)", speed, note);
    else std::snprintf(text, sizeof text, "%.0f u/s", speed);
    float fill = speed / settings.sprint_speed;
    if (fill > 2) fill = 2;
    vi::Draw()
        .rect(0.42f, 0.90f, 0.16f, 0.045f, 0xA0101014)
        .line(0.43f, 0.935f, 0.43f + 0.07f * fill, 0.935f, 0.004f, speed > settings.sprint_speed ? 0xFFFF9A30 : 0xFFFFFFFF)
        .text(0.43f, 0.903f, 0.026f, 0xFFFFD040, text);
}

bool was_enabled = false;

void tick() {
    gta6::Ped me = gta6::invoke<gta6::Ped>(PLAYER_PED_ID);
    if (held && me != held_ped) held = false;  // a new player ped (death, a switch): the old one is not ours
    if (!enabled) {
        if (cam) camera_off();  // again, if it could not go down before
        if (was_enabled) {
            release(me, true);
            if (have_first_person) first_person::keep(false);
            vi::Draw clear;
            vi::log("off");
        }
        was_enabled = false;
        return;
    }
    if (!was_enabled) {
        vi::log("on");
        problem.clear();
    }
    was_enabled = true;
    bool jump = jump_pressed.exchange(false);
    if (have_first_person) first_person::keep(use_first_person);

    bool active = me.valid() && !call<BOOL>(NATIVE(IS_ENTITY_DEAD), me) &&
                  !call<BOOL>(NATIVE(IS_PED_IN_ANY_VEHICLE), me, BOOL{0}, BOOL{0}, BOOL{0}) &&
                  !call<BOOL>(NATIVE(IS_PED_SWIMMING), me) && !call<BOOL>(NATIVE(IS_PED_RAGDOLL), me);
    if (!active) {
        release(me, false);
        speedometer(0, "paused");
        return;
    }
    if (hide_body && problem.empty()) call(NATIVE(SET_ENTITY_VISIBLE), me, BOOL{0});
    for (const char* control : {"INPUT_JUMP", "INPUT_SPRINT", "INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_COVER", "INPUT_DUCK"})
        call(NATIVE(DISABLE_CONTROL_ACTION), 0, gta6::joaat(control), BOOL{1});
    if (cam && own_camera == 1)  // the game's camera turns only while it is the one shown
        for (const char* control : {"INPUT_LOOK_LR", "INPUT_LOOK_UD"})
            call(NATIVE(DISABLE_CONTROL_ACTION), 0, gta6::joaat(control), BOOL{1});
    if (!works("SHAPE_TEST_LOS_PROBE_NOW") || (!read_result && !works("GET_SHAPE_TEST_RESULT"))) {
        problem = "the game's rays crashed (see viloader.log)";
        release(me, false);
        speedometer(0, problem.c_str());
        return;
    }
    if (!held) take(me);  // every frame until it works: in the air or a cutscene there is no ground yet
    if (!held) {
        speedometer(0, problem.c_str());
        return;
    }
    float dt = gta6::invoke<float>(GET_FRAME_TIME);
    if (!(dt > 0)) return;
    if (dt > 0.05f) dt = 0.05f;
    if (!cam && own_camera) {
        Vector3 rot = call<Vector3>(NATIVE(GET_GAMEPLAY_CAM_ROT), 2);
        camera_on(rot.z * 57.29578f, rot.x * 57.29578f);
    }
    if (cam) look(me, dt);

    source::Input in;
    in.forward = axis('W', 'S');
    in.side = axis('D', 'A');
    if (auto pad = vi::pad(0)) {
        auto stick = [](int16_t v) { return std::abs(v) < 7849 ? 0.0f : v / 32767.0f; };  // XInput's dead zone
        if (in.forward == 0) in.forward = stick(pad->thumb_ly);
        if (in.side == 0) in.side = stick(pad->thumb_lx);
    }
    in.jump = jump || (autobhop && (vi::key_down(VK_SPACE) || vi::key_down(PAD_A)));  // held: jumps on landing
    in.sprint = vi::key_down(VK_SHIFT) || vi::key_down(PAD_LS);
    in.walk = vi::key_down(VK_MENU);
    move(me, in, vi::key_down(VK_CONTROL) || vi::key_down(PAD_B), dt);
    static float since_report = 0;  // once a second: what the mod reads and does, for the log
    if ((since_report += dt) >= 1) {
        since_report = 0;
        char line[240];
        Vector3 at = call<Vector3>(NATIVE(GET_ENTITY_COORDS), me, BOOL{0});
        float off = std::sqrt((at.x - last_root.x) * (at.x - last_root.x) + (at.y - last_root.y) * (at.y - last_root.y) +
                              (at.z - last_root.z) * (at.z - last_root.z));
        std::snprintf(line, sizeof line,
                      "input fwd %.2f side %.2f jump %d | cam yaw %.0f | feet %.1f %.1f %.1f | %.0f u/s %s%s | ped %.2f m off, cam %s",
                      in.forward, in.side, in.jump ? 1 : 0, last_yaw, feet.x, feet.y, feet.z, source::length2d(vel),
                      on_ground ? "ground" : "air", ducked ? " ducked" : "", off, cam ? "mod's" : "game's");
        vi::log(line);
    }
    speedometer(source::length2d(vel), nullptr);
}

}  // namespace

VI_EXPORT int vi_mod_init(const ViApi* api) {
    if (!vi::init(api)) return 1;
    load_settings();
    have_first_person = first_person::init();
    start_raw_thread();
    find_result_reader();
    if (auto at = vi::find("56 48 83 EC 30 48 8D 74 24 2C 48 89 F1 E8 ?? ?? ?? ?? 8B 0E E8 ?? ?? ?? ?? 48 85 C0 74 0D 48 8B 80 ?? ?? ?? ?? 48 83 C4 30 5E C3"))
        script_handler = reinterpret_cast<HandlerFn>(*at);
    else
        vi::log("the game's script handler getter was not found: the game's camera stays");
    if (!have_first_person) vi::log("the first-person view was not found in this build: HL2 movement stays in the game's view");
    vi::on_key([](uint32_t vk, bool down) {
        if (!down) return;
        if (vk == VK_SPACE || vk == PAD_A) jump_pressed = true;
        if (vk == toggle_key || vk == PAD_DPAD_LEFT) enabled = !enabled;
    });
    return 0;
}

VI_EXPORT void vi_mod_ready(const ViApi*) {
    if (!gta6::init()) {
        vi::log("the gta6 mod is not loaded: HL2 movement cannot run");
        return;
    }
    gta6::on_tick(tick);
    vi::log("ready: F1 or D-pad Left toggles; WASD, Space, Shift, Alt, Ctrl");
}
