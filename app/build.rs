use std::env;
use std::path::PathBuf;

fn main() {
    let manifest_dir = PathBuf::from(env::var("CARGO_MANIFEST_DIR").unwrap());
    let repo_root = manifest_dir.parent().unwrap();
    let core_dir = repo_root.join("x2d_menu/core");
    let web_emu_c = repo_root.join("x2d_menu/platform/web/hui_web_wasm.c");

    let sources = [
        core_dir.join("hui_gfx.c"),
        core_dir.join("hui_icons.c"),
        core_dir.join("hui_input.c"),
        core_dir.join("hui_render.c"),
        core_dir.join("hui_state.c"),
        web_emu_c,
    ];

    for p in &sources {
        println!("cargo:rerun-if-changed={}", p.display());
    }
    println!("cargo:rerun-if-changed={}", core_dir.display());

    let mut build = cc::Build::new();
    build.include(&core_dir);
    build.define("HUI_HOSTED_LIBC", "1");
    for p in &sources {
        build.file(p);
    }
    if build.get_compiler().is_like_msvc() {
        build.flag("/std:c11").flag("/O2");
    } else {
        build.flag("-std=c99").flag("-O2").flag("-Wno-unused-function");
    }
    build.compile("hui_core_desktop");

    #[cfg(target_os = "macos")]
    {
        let cam_m = manifest_dir.join("csrc/mac_webcam.m");
        println!("cargo:rerun-if-changed={}", cam_m.display());
        let mut ob = cc::Build::new();
        ob.file(&cam_m).flag("-fobjc-arc").flag("-O2");
        ob.compile("voidsony_mac_webcam");
        println!("cargo:rustc-link-lib=framework=AVFoundation");
        println!("cargo:rustc-link-lib=framework=CoreMedia");
        println!("cargo:rustc-link-lib=framework=CoreVideo");
        println!("cargo:rustc-link-arg=-Wl,-rpath,@executable_path/../Frameworks");
    }
}
