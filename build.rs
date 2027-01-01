use std::{env, fs, path::PathBuf};

fn main() {
    let vendor =
        PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("vendor/raylib/src");
    let os = env::var("CARGO_CFG_TARGET_OS").unwrap();
    let mut ray = cc::Build::new();
    let mut game = cc::Build::new();
    for b in [&mut ray, &mut game] {
        b.include(&vendor)
            .include(vendor.join("external/glfw/include"))
            .define("PLATFORM_DESKTOP", None)
            .define("GRAPHICS_API_OPENGL_33", None)
            .opt_level(2);
        match os.as_str() {
            "windows" => {
                b.flag("/std:c11")
                    .flag("/utf-8")
                    .flag("/bigobj")
                    .define("_CRT_SECURE_NO_WARNINGS", None);
            }
            "macos" => {
                b.flag("-std=gnu11").define("GL_SILENCE_DEPRECATION", None);
            }
            "linux" => {
                b.flag("-std=gnu11").define("_GLFW_X11", None);
            }
            _ => panic!("Unsupported operating system: {os}"),
        }
    }
    ray.warnings(false);
    for unit in ["rcore", "rshapes", "rtextures", "rtext", "rmodels", "utils"] {
        ray.file(vendor.join(format!("{unit}.c")));
    }
    // GLFW embeds Cocoa code; only this translation unit needs Objective-C.
    if os == "macos" {
        ray.file("c/rglfw.m");
    } else {
        ray.file(vendor.join("rglfw.c"));
    }
    for unit in ["render", "display", "mixer", "post", "night_hud", "roam"] {
        game.file(format!("c/{unit}.c"));
    }
    game.compile("yozakura");
    ray.compile("raylib");
    let libs: &[&str] = match os.as_str() {
        "windows" => &[
            "opengl32", "winmm", "gdi32", "user32", "shell32", "ole32", "advapi32", "kernel32",
        ],
        "linux" => &["GL", "X11", "dl", "pthread", "m", "rt"],
        "macos" => &[
            "objc",
            "framework=Cocoa",
            "framework=OpenGL",
            "framework=CoreVideo",
            "framework=IOKit",
            "framework=CoreAudio",
            "framework=CoreFoundation",
            "framework=AudioToolbox",
            "framework=AudioUnit",
            "framework=CoreGraphics",
        ],
        _ => unreachable!(),
    };
    for lib in libs {
        println!("cargo:rustc-link-lib={lib}");
    }
    for dir in ["c", "assets", "vendor/raylib"] {
        println!("cargo:rerun-if-changed={dir}");
    }
    #[cfg(windows)]
    winresource::WindowsResource::new()
        .set_icon("assets/app.ico")
        .set("ProductName", "Mission: Yozakura Family")
        .set("FileDescription", "Mission: Yozakura Family — PC")
        .set("OriginalFilename", "YozakuraPC.exe")
        .compile()
        .unwrap();
    let mut data = String::new();
    let mut embed = |bus: &str, i: usize, name: String| {
        let path = PathBuf::from("assets")
            .join(name)
            .canonicalize()
            .expect("embedded asset");
        let load = if bus.is_empty() {
            format!("asset({i},")
        } else {
            format!("mix_load({i},Bus::{bus},")
        };
        data.push_str(&format!(
            "{{let f=include_bytes!({path:?}); {load}f.as_ptr(),f.len() as i32);}}\n"
        ));
    };
    for (i, name) in [
        "book.ttf",
        "bold.ttf",
        "emblem.png",
        "logo.png",
        "icons.png",
        "petal.png",
        "title.jpg",
        "dusk.jpg",
        "world.jpg",
        "concept.jpg",
        "estate.jpg",
        "map.jpg",
        "roof.jpg",
        "team.jpg",
        "file.jpg",
    ]
    .iter()
    .enumerate()
    {
        embed("", i, name.to_string());
    }
    for (i, (name, bus)) in [
        ("theme", "Music"),
        ("hover", "Ui"),
        ("select", "Interaction"),
        ("back", "Interaction"),
        ("save", "Fx"),
        ("start", "Fx"),
        ("error", "Fx"),
    ]
    .iter()
    .enumerate()
    {
        embed(bus, i, format!("sound/{name}.wav"));
    }
    for (v, sub) in ["", "dmitri/", "ekaterina/"].iter().enumerate() {
        for (i, name) in [
            "welcome",
            "play",
            "prefs",
            "keys",
            "gallery",
            "exit",
            "screen",
            "graphics",
            "performance",
            "sound",
            "input",
            "pad",
            "access",
            "saved",
            "check",
            "test",
            "resume",
        ]
        .iter()
        .enumerate()
        {
            embed(
                "MenuVoice",
                7 + v * 17 + i,
                format!("voice/{sub}{name}.wav"),
            );
        }
    }
    for (i, name) in ["ring", "garden", "bridge", "wind"].iter().enumerate() {
        embed("SceneVoice", 58 + i, format!("voice/preview/{name}.wav"));
    }
    embed("SceneVoice", 64, "voice/patrol/mutsumi.wav".into());
    embed("SceneVoice", 65, "voice/patrol/taiyo.wav".into());
    for (i, name) in ["step_stone", "step_wood", "step_grass", "seal", "door"]
        .iter()
        .enumerate()
    {
        embed(
            if i < 3 { "Fx" } else { "Interaction" },
            66 + i,
            format!("roam/{name}.wav"),
        );
    }
    for (i, number) in [1, 2, 3, 4, 6, 7, 8, 9].iter().enumerate() {
        embed("SceneVoice", 71 + i, format!("roam/voice/{number}.wav"));
    }
    for (i, name) in ["swipe", "impact", "pulse"].iter().enumerate() {
        embed("Fx", 79 + i, format!("roam/beta/{name}.wav"));
    }
    embed("Ambience", 62, "sound/breeze.wav".into());
    embed("Fx", 63, "sound/chime.wav".into());
    fs::write(
        PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("assets.rs"),
        format!("{{{data}}}"),
    )
    .unwrap();
}
