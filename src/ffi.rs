#![allow(non_snake_case)]
use std::ffi::{c_char, CStr, CString};
// Order matches enum MixBus in c/mixer.h.
#[repr(i32)]
enum Bus {
    Music,
    Fx,
    Interaction,
    Ui,
    MenuVoice,
    SceneVoice,
    Ambience,
}
pub const BUS_COUNT: usize = Bus::Ambience as usize + 1;
pub const BREEZE: i32 = 62;
pub const CHIME: i32 = 63;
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
    pub fn GetFrameTime() -> f32;
    pub fn GetTime() -> f64;
    pub fn GetMouseWheelMove() -> f32;
    pub fn asset(i: i32, p: *const u8, n: i32);
    pub fn ui_init();
    pub fn wind_bell(t: f32);
    pub fn ui_free();
    pub fn ui_size(x: *mut f32, y: *mut f32);
    pub fn ui_shift(x: f32);
    pub fn block(x: f32, y: f32, w: f32, h: f32, r: f32, c: u32);
    pub fn grad(x: f32, y: f32, w: f32, h: f32, c: u32, d: u32, v: i32);
    pub fn rhomb(x: f32, y: f32, d: f32, c: u32);
    pub fn sprite(id: i32, x: f32, y: f32, w: f32, h: f32, angle: f32, tint: u32);
    pub fn backdrop(id: i32, z: f32, x: f32, y: f32, tint: u32);
    fn label_width(s: *const c_char, size: f32) -> f32;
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
    fn mix_load(i: i32, bus: Bus, p: *const u8, n: i32);
    pub fn mix_play(i: i32);
    pub fn mix_stop_voice();
    pub fn mix_stop_effect(slot: i32);
    pub fn mix_levels(master: f32, gains: *const [f32; BUS_COUNT], duck: i32, range: i32);
    #[cfg(test)]
    fn mix_render(out: *mut i16, frames: u32);
    pub fn garden_rt(mode: i32);
    pub fn night_hud_load(index: i32, data: *const u8, len: i32);
    pub fn night_hud_free();
    pub fn night_hud_bind(index: i32, label: *const c_char, code: i32, pad: i32);
    pub fn night_hud_pose(x: f32, z: f32, yaw: f32);
    pub fn night_hud_draw(
        t: f32,
        progress: f32,
        fps: i32,
        ms: f32,
        talk: i32,
        focus: i32,
        objective: *const c_char,
    );
    pub fn IsKeyDown(key: i32) -> bool;
    pub fn IsMouseButtonDown(key: i32) -> bool;
    pub fn IsGamepadButtonDown(pad: i32, key: i32) -> bool;
    pub fn patrol_mouse(x: *mut f32, y: *mut f32);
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
        (16, "не удалось отрисовать сад"),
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
pub fn text_width(s: &str, size: f32) -> f32 {
    CString::new(s).map_or(0., |s| unsafe { label_width(s.as_ptr(), size) })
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

// Run the actual PCM callback offline, with no window or device.
#[test]
fn isolated_audio_channels() {
    let render = |frames: usize| {
        let mut pcm = vec![0i16; frames * 2];
        unsafe {
            mix_render(pcm.as_mut_ptr(), frames as u32);
        }
        pcm.iter().any(|&s| s != 0)
    };
    let set = |master, gains: [f32; BUS_COUNT]| unsafe {
        mix_levels(master, &gains, 0, 0);
        render(441); // let the gain ramp finish
    };
    unsafe { embed() };
    for (slot, bus) in [
        (1, Bus::Ui),
        (2, Bus::Interaction),
        (5, Bus::Fx),
        (63, Bus::Fx),
        (7, Bus::MenuVoice),
        (58, Bus::SceneVoice),
        (64, Bus::SceneVoice),
        (65, Bus::SceneVoice),
        (66, Bus::Fx),
        (67, Bus::Fx),
        (68, Bus::Fx),
        (69, Bus::Interaction),
        (70, Bus::Interaction),
        (71, Bus::SceneVoice),
        (78, Bus::SceneVoice),
        (79, Bus::Fx),
        (80, Bus::Fx),
        (81, Bus::Fx),
        (0, Bus::Music),
        (62, Bus::Ambience),
    ] {
        let mut solo = [0.; BUS_COUNT];
        solo[bus as usize] = 1.;
        let mut muted = solo.map(|gain| 1. - gain);
        if slot == BREEZE {
            muted[Bus::Music as usize] = 0.;
        }
        unsafe { mix_stop_voice() }; // Story lines can last over six seconds.
        render(5 * 44100); // drain previous one-shots
        set(1., muted);
        play(slot);
        assert!(!render(11025), "slot {slot} leaked to a different channel");
        set(1., solo);
        play(slot);
        assert!(render(11025), "slot {slot} silent when soloed");
        if slot == CHIME {
            unsafe { mix_stop_effect(slot) }
            render(882);
            assert!(!render(4410), "chime leaked after leaving the preview");
        }
    }
    set(0., [1.; BUS_COUNT]);
    assert!(!render(4410), "master mute must silence both loops");
}
