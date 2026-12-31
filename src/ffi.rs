#![allow(non_snake_case)]
use std::ffi::{c_char, CStr, CString};
extern "C" {
    pub fn SetTraceLogLevel(i: i32);
    pub fn SetConfigFlags(flags: u32);
    pub fn InitWindow(w: i32, h: i32, n: *const c_char);
    pub fn SetWindowSize(w: i32, h: i32);
    pub fn SetExitKey(k: i32);
    pub fn CloseWindow();
    pub fn IsWindowReady() -> bool;
    pub fn WindowShouldClose() -> bool;
    pub fn IsWindowFocused() -> bool;
    pub fn IsWindowMinimized() -> bool;
    pub fn GetScreenWidth() -> i32;
    pub fn GetScreenHeight() -> i32;
    pub fn SetTargetFPS(f: i32);
    pub fn GetFPS() -> i32;
    pub fn GetTime() -> f64;
    pub fn GetMouseWheelMove() -> f32;
    pub fn asset(i: i32, p: *const u8, n: i32);
    pub fn ui_init();
    pub fn ui_free();
    pub fn ui_size(x: *mut f32, y: *mut f32);
    pub fn ui_shift(x: f32);
    pub fn block(x: f32, y: f32, w: f32, h: f32, r: f32, c: u32);
    pub fn grad(x: f32, y: f32, w: f32, h: f32, c: u32, d: u32, v: i32);
    pub fn rhomb(x: f32, y: f32, d: f32, c: u32);
    pub fn sprite(id: i32, x: f32, y: f32, w: f32, h: f32, angle: f32, tint: u32);
    pub fn backdrop(id: i32, z: f32, x: f32, y: f32, tint: u32);
    fn label(s: *const c_char, x: f32, y: f32, size: f32, m: f32, c: u32, f: i32, spacing: f32);
    pub fn ui_button() -> i32;
    pub fn ui_hit(i: i32) -> i32;
    pub fn down_mouse() -> i32;
    pub fn pad_button() -> i32;
    pub fn pad_hit(i: i32) -> i32;
    pub fn pad_axis(i: i32) -> f32;
    pub fn pad_ready() -> i32;
    pub fn ui_cursor(hand: i32);
    pub fn ui_dump(name: *const c_char);
    pub fn ui_shot_start();
    pub fn ui_end();
    pub fn ds_init();
    pub fn ds_count() -> i32;
    pub fn ds_desktop() -> i32;
    pub fn ds_width(i: i32) -> i32;
    pub fn ds_height(i: i32) -> i32;
    pub fn ds_hz(i: i32) -> i32;
    pub fn ds_monitor_count() -> i32;
    pub fn ds_monitor_current() -> i32;
    pub fn ds_select_monitor(index: i32) -> i32;
    fn ds_monitor_name(index: i32) -> *const c_char;
    fn ds_gl_version() -> *const c_char;
    fn ds_vendor() -> *const c_char;
    pub fn ds_max_texture() -> i32;
    pub fn GetRenderWidth() -> i32;
    pub fn GetRenderHeight() -> i32;
    pub fn ds_gpu() -> *const c_char;
    pub fn ds_sync(v: i32);
    pub fn ds_apply(m: i32, i: i32) -> i32;
    pub fn ds_show();
    pub fn mix_open(d: i32) -> i32;
    pub fn mix_close();
    pub fn mix_name(d: i32, p: *mut c_char, n: i32);
    pub fn mix_count() -> i32;
    pub fn mix_load(i: i32, p: *const u8, n: i32);
    pub fn mix_play(i: i32);
    pub fn mix_stop_voice();
    pub fn mix_levels(a: f32, m: f32, e: f32, v: f32, d: i32, r: i32);
    pub fn garden_rt(mode: i32);
    pub fn garden_init();
    pub fn garden_free();
    pub fn world_render(t: f32, w: i32, h: i32, p: *const i32) -> i32;
    pub fn world_present();
    pub fn world_free();
    pub fn world_width() -> i32;
    pub fn world_height() -> i32;
    pub fn world_limits() -> i32;
}
pub unsafe fn embed() {
    include!(concat!(env!("OUT_DIR"), "/assets.rs"));
}
pub fn gpu() -> String {
    unsafe {
        CStr::from_ptr(ds_gpu())
            .to_string_lossy()
            .split('/')
            .next()
            .unwrap_or("OpenGL")
            .to_string()
    }
}
pub fn monitor(n: i32) -> String {
    unsafe {
        CStr::from_ptr(ds_monitor_name(n))
            .to_string_lossy()
            .into_owned()
    }
}
pub fn driver() -> String {
    unsafe {
        format!(
            "{}  ·  OpenGL {}  ·  макс. текстура {} px",
            CStr::from_ptr(ds_vendor()).to_string_lossy(),
            CStr::from_ptr(ds_gl_version()).to_string_lossy(),
            ds_max_texture()
        )
    }
}
pub fn limits() -> String {
    let flags = unsafe { world_limits() };
    [
        (1, "снижен масштаб"),
        (2, "без свечения"),
        (4, "без постобработки"),
        (8, "упрощённый свет"),
    ]
    .into_iter()
    .filter_map(|(bit, s)| (flags & bit != 0).then_some(s))
    .collect::<Vec<_>>()
    .join(" · ")
}
pub fn device(n: i32) -> String {
    if n == 0 {
        return "По умолчанию".into();
    }
    unsafe {
        let mut b = [0; 256];
        mix_name(n, b.as_mut_ptr(), 256);
        CStr::from_ptr(b.as_ptr()).to_string_lossy().to_string()
    }
}
pub fn txt(s: &str, x: f32, y: f32, z: f32, w: f32, c: u32, f: i32) {
    spaced(s, x, y, z, w, c, f, 0.)
}
pub fn spaced(s: &str, x: f32, y: f32, z: f32, w: f32, c: u32, f: i32, k: f32) {
    if let Ok(t) = CString::new(s) {
        unsafe { label(t.as_ptr(), x, y, z, w, c, f, k) }
    }
}
pub fn hit(k: i32) -> bool {
    unsafe { ui_hit(k) != 0 }
}
pub fn pad(k: i32) -> bool {
    unsafe { pad_hit(k) != 0 }
}
pub fn now() -> f32 {
    unsafe { GetTime() as f32 }
}
pub fn rect(x: f32, y: f32, w: f32, h: f32, c: u32) {
    unsafe { block(x, y, w, h, 0., c) }
}
pub fn icon(i: i32, x: f32, y: f32, d: f32, c: u32) {
    unsafe { sprite(30 + i, x - d / 2., y - d / 2., d, d, 0., c) }
}
pub fn play(n: i32) {
    unsafe { mix_play(n) }
}
