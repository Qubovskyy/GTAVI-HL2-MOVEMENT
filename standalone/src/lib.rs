//! GTAVI-HL2-MOVEMENT with no loader to install: one DLL holding VILoader (embedded), its gta6 game API and the
//! mod. Put it in `mods\` beside `vodka.exe` (or in Larp's `bin\mods\`): Vodka and Larp load every DLL there
//! themselves, and VILoader inside starts gta6, then the mod, once the game runs.

use std::ffi::{c_int, c_void};

use vi_modapi::ViApi;
use winmm::Builtin;

unsafe extern "C" {
    fn hl2_mod_init(api: *const ViApi) -> c_int;
    fn hl2_mod_ready(api: *const ViApi);
}

static BUILTINS: [Builtin; 2] = [
    Builtin { name: "gta6", game_api: true, init: gta6::vi_mod_init, ready: None },
    Builtin { name: "hl2_movement", game_api: false, init: hl2_mod_init, ready: Some(hl2_mod_ready) },
];

#[unsafe(no_mangle)]
extern "system" fn DllMain(module: *mut c_void, reason: u32, reserved: *mut c_void) -> i32 {
    if reason == 1 {
        winmm::set_builtins(&BUILTINS); // DLL_PROCESS_ATTACH
    }
    winmm::dll_main(module, reason, reserved)
}
