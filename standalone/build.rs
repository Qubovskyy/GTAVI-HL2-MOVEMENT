// The mod's C++ (the same source as the VILoader build), its entry points renamed so they are only ours.
fn main() {
    println!("cargo:rerun-if-changed=../src");
    println!("cargo:rerun-if-changed=../include");
    cc::Build::new()
        .cpp(true)
        .file("../src/hl2_movement.cpp")
        .include("../include")
        .include("../src")
        .define("vi_mod_init", "hl2_mod_init")
        .define("vi_mod_ready", "hl2_mod_ready")
        .flag("/std:c++17")
        .flag("/EHsc")
        .flag("/W4")
        .compile("hl2_movement");
    println!("cargo:rustc-link-lib=user32");
}
