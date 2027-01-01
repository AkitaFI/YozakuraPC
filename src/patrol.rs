use crate::{ffi::*, settings::Config};

pub fn hud_bindings(cfg: &Config, pad: bool) {
    for (slot, i) in [18, 23, 22, 17, 10, 11, 12, 13, 25, 26, 27, 28]
        .into_iter()
        .enumerate()
    {
        let key = crate::settings::BIND[i].0;
        let name = cfg.key(i, pad);
        let label = std::ffi::CString::new(name).unwrap();
        let code = cfg.v(&format!("{}_{key}", pad as i32));
        unsafe {
            night_hud_bind(slot as i32, label.as_ptr(), code, pad as i32);
        }
    }
}

fn ease(t: f32) -> f32 {
    let a = t.clamp(0., 1.);
    a * a * (3. - 2. * a)
}

// The timed runs only choreograph the same camera, sky and actors used by Walk.
pub fn render(t: f32, first: bool, motion: bool) -> i32 {
    let t = t.clamp(0., 12.);
    let talk = if !first {
        0
    } else if (5.2..7.5).contains(&t) {
        1
    } else if (8.1..10.4).contains(&t) {
        2
    } else {
        0
    };
    let (pose, sunset) = if first {
        let approach = if motion { 1. - ease(t / 4.9) } else { 0. };
        let turn = if motion { ease((t - 10.45) / 1.55) } else { 0. };
        let drift = if motion {
            approach * (t * 7.).sin()
        } else {
            0.
        };
        (
            [
                -0.21 * approach + 0.98 * turn,
                8.56 + 4.6 * approach + 0.55 * turn,
                0.05 * approach + turn * 0.73,
                -0.09 * approach + 0.015 * turn,
                1.555 + 0.018 * drift,
            ],
            0.,
        )
    } else {
        let progress = if motion { ease((t - 0.1) / 11.8) } else { 0.5 };
        let a = progress * 1.1 - 0.53;
        // Move along the pond, always aimed toward the arch and mansion.
        (
            [
                10.8 * a.sin() - 5.25,
                9.48 + 0.47 * a.cos(),
                0.46 - 0.61 * progress,
                0.012 - 0.063 * progress,
                1.65,
            ],
            1. - ease((t - 5.) / 2.),
        )
    };
    crate::roam::camera(pose, 0, sunset, if first { talk } else { -1 });
    if first {
        crate::action::View {
            distance: 3.05,
            npc: crate::action::Progress::default().guards(),
            ..Default::default()
        }
        .push();
    }
    unsafe { night_hud_pose(pose[0] / 29., pose[1] / 31., pose[2]) }
    talk
}
