use std::{env, fs, path::PathBuf};

fn main() {
    let vendor =
        PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap()).join("vendor/raylib/src");
    let mut ray = cc::Build::new();
    ray.include(&vendor)
        .include(vendor.join("external/glfw/include"))
        .flag("/std:c11")
        .flag("/utf-8")
        .flag("/bigobj")
        .define("PLATFORM_DESKTOP", None)
        .define("GRAPHICS_API_OPENGL_33", None)
        .define("_CRT_SECURE_NO_WARNINGS", None)
        .warnings(false)
        .opt_level(2);
    for unit in [
        "rcore",
        "rglfw",
        "rshapes",
        "rtextures",
        "rtext",
        "rmodels",
        "utils",
    ] {
        ray.file(vendor.join(format!("{unit}.c")));
    }
    let mut c = cc::Build::new();
    c.include(&vendor)
        .flag("/std:c11")
        .flag("/utf-8")
        .opt_level(2);
    for unit in ["render", "display", "mixer", "garden", "post"] {
        c.file(format!("c/{unit}.c"));
    }
    c.compile("yozakura");
    ray.compile("raylib");
    for lib in [
        "opengl32", "winmm", "gdi32", "user32", "shell32", "ole32", "advapi32", "kernel32",
    ] {
        println!("cargo:rustc-link-lib={lib}");
    }
    for dir in ["c", "assets", "vendor/raylib"] {
        println!("cargo:rerun-if-changed={dir}");
    }
    winresource::WindowsResource::new()
        .set_icon("assets/app.ico")
        .set("ProductName", "Mission: Yozakura Family")
        .set("FileDescription", "Mission: Yozakura Family — PC")
        .set("OriginalFilename", "YozakuraPC.exe")
        .compile()
        .unwrap();
    let mut data = String::new();
    let mut embed = |api: &str, i: usize, name: String| {
        let path = PathBuf::from("assets")
            .join(name)
            .canonicalize()
            .expect("embedded asset");
        data.push_str(&format!(
            "{{let f=include_bytes!({path:?}); {api}({i},f.as_ptr(),f.len() as i32);}}\n"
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
        embed("asset", i, name.to_string());
    }
    for (i, name) in ["theme", "hover", "select", "back", "save", "start", "error"]
        .iter()
        .enumerate()
    {
        embed("mix_load", i, format!("sound/{name}.wav"));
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
            embed("mix_load", 7 + v * 17 + i, format!("voice/{sub}{name}.wav"));
        }
    }
    fs::write(
        PathBuf::from(env::var_os("OUT_DIR").unwrap()).join("assets.rs"),
        format!("{{{data}}}"),
    )
    .unwrap();
}
