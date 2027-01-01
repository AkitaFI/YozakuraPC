//! Capture separate in-engine evidence with a private --verify profile.
//! The fixed step drives playbacks only; measured frame times come from real runs.
use super::*;
use crate::roam::Walk;
use std::f32::consts::{FRAC_PI_2, PI, TAU};
const DT: f32 = 1. / 24.;
fn key(k: i32) -> Input {
    Input {
        k,
        ..Default::default()
    }
}
fn profile(app: &mut App, level: i32) {
    app.cfg.set("preset", level);
    app.cfg.apply_preset(level);
}
fn save(name: &str) {
    let path = CString::new(format!("review/{name}")).unwrap();
    unsafe { ui_dump(path.as_ptr()) }
}
fn frame(app: &mut App, input: &Input, clip: &str, n: usize, shot: &str) {
    app.enter = now() - n as f32 * DT;
    app.fade = 0.;
    app.until = 0.;
    app.capend = 0.;
    app.draw(input);
    if !shot.is_empty() {
        save(&format!("{shot}.png"));
    }
    save(&format!("frames/{clip}-{n:04}.jpg"));
    unsafe { ui_end() }
    assert_eq!(unsafe { world_limits() }, 0);
    assert!(matches!(app.page, Garden | Prefs));
}
pub(super) fn record(app: &mut App, input: &Input) {
    fs::create_dir_all("review/frames").unwrap();
    let old_walk = std::mem::take(&mut app.walk);
    let old_cfg = app.cfg.clone();
    app.cfg.set("motion", 1);
    app.cfg.set("scale", 100);
    app.cfg.set("counter", 0);
    app.cfg.set("fov", 55);
    profile(app, 2);
    app.walk = Walk::new_game();
    for (sunset, shot) in [(true, "K-1-Sunset.png"), (false, "K-2-Night.png")] {
        app.walk.sunset = sunset;
        app.enter = now() - 0.58;
        app.fade = 0.;
        app.until = 0.;
        app.capend = 0.;
        app.draw(input);
        save(shot);
        unsafe { ui_end() }
    }
    app.walk = Walk::new_game();
    for i in 0..144 {
        if i == 72 {
            app.walk = Walk::new_game();
            app.walk.sunset = false;
        }
        if i % 72 >= 12 {
            app.walk.replay_forward(&app.cfg, DT);
        }
        frame(app, input, "K-Path", i, "");
    }
    assert!(app.walk.pos.z < 17.);
    app.walk = Walk::at_bridge();
    app.garden_input(&key(67), DT);
    for (hero, prefix) in ["A-Taiyo", "B-Mutsumi"].iter().enumerate() {
        if hero != 0 {
            app.garden_input(&key(258), DT);
        }
        assert_eq!(app.walk.patrol.progress.hero, hero as u8);
        for (n, (angle, zoom, pose)) in [
            (0., 1., "Face"),
            (0., 0., "Front"),
            (FRAC_PI_2, 0., "Side"),
            (PI, 0., "Back"),
        ]
        .into_iter()
        .enumerate()
        {
            let view = app.inspection.as_mut().unwrap();
            view.angle = angle;
            view.zoom = zoom;
            app.enter = now() - 0.58;
            app.fade = 0.;
            app.until = 0.;
            app.capend = 0.;
            app.draw(input);
            save(&format!("{prefix}-{}-{pose}.png", n + 1));
            unsafe { ui_end() }
        }
        for i in 0..144 {
            let view = app.inspection.as_mut().unwrap();
            let u = (i as f32 / 105.).min(1.);
            view.angle = TAU * u * u * (3. - 2. * u);
            let q = ((i as f32 - 105.) / 31.).clamp(0., 1.);
            view.zoom = q * q * (3. - 2. * q);
            frame(app, input, prefix, i, "");
        }
    }
    app.garden_input(&key(80), DT);
    assert!(app.inspection.as_ref().unwrap().pair);
    app.enter = now() - 0.58;
    app.draw(input);
    save("C-4-Pair.png");
    unsafe { ui_end() }
    app.inspection.as_mut().unwrap().zoom = 0.;
    app.draw(input);
    save("C-5-Standing.png");
    unsafe { ui_end() }
    for i in 0..168 {
        let u = i as f32 / 167.;
        let view = app.inspection.as_mut().unwrap();
        view.angle = TAU * u * u * (3. - 2. * u);
        view.zoom = 1. - 0.92 * (u * PI).sin();
        frame(
            app,
            input,
            "K-Orbit",
            i,
            match i {
                32 => "K-3-Quarter",
                84 => "K-4-Rear",
                _ => "",
            },
        );
    }
    app.garden_input(&key(82), DT);
    let reset = app.inspection.as_ref().unwrap();
    assert!(reset.pair && reset.angle == 0. && reset.zoom == 1.);
    app.garden_input(&key(67), DT);
    app.walk = Walk::at_bridge();
    // Front view via normal orbit: leave both actors' transforms untouched.
    app.walk.pos.yaw = PI;
    app.enter = now() - 0.58;
    app.draw(input);
    save("C-3-Reverse.png");
    unsafe { ui_end() }
    app.walk.pos.yaw = 0.;
    for i in 0..108 {
        if i == 48 {
            app.walk = Walk::default();
            app.walk.sunset = true;
            app.walk.pos.z = 7.38;
            app.garden_input(&key(70), DT);
            assert_eq!(app.walk.story.dialog().unwrap().0, "Муцуми");
        }
        frame(
            app,
            input,
            "C-Bridge",
            i,
            match i {
                15 => "C-1-Bridge",
                62 => "C-2-Dialogue",
                _ => "",
            },
        );
    }
    app.walk = Walk::at_bridge();
    app.walk.pos.yaw = 0.;
    for i in 0..120 {
        if i < 79 {
            app.walk.replay_forward(&app.cfg, DT);
        } else {
            app.walk.pos.yaw += 0.022;
            app.walk.update(&app.cfg, DT, 0, 0);
        }
        frame(app, input, "D-Walk", i, if i == 34 { "D-Walk" } else { "" });
    }
    assert!(app.walk.pos.z < -6.8);
    app.walk = Walk::at_bridge();
    for i in 0..108 {
        if i == 36 || i == 86 {
            let before = app.walk.pos;
            app.garden_input(&key(258), DT);
            assert_eq!(app.walk.pos, before);
        }
        assert_eq!(app.walk.patrol.progress.hero, (36..86).contains(&i) as u8);
        app.walk.update(&app.cfg, DT, 0, 0);
        frame(
            app,
            input,
            "E-Switch",
            i,
            match i {
                12 => "E-1-Taiyo",
                53 => "E-2-Mutsumi",
                _ => "",
            },
        );
    }
    app.garden_input(&key(67), DT);
    for i in 0..168 {
        let view = app.inspection.as_mut().unwrap();
        let u = (i as f32 / 106.).min(1.);
        view.angle = TAU * u;
        let u = ((i as f32 - 106.) / 43.).clamp(0., 1.);
        view.zoom = u * u * (3. - 2. * u);
        frame(
            app,
            input,
            "F-Inspect",
            i,
            match i {
                53 => "F-1-Back",
                154 => "F-2-Zoom",
                _ => "",
            },
        );
    }
    app.garden_input(&key(67), DT);
    for i in 0..108 {
        if i == 14 {
            app.garden_input(&key(77), DT);
        }
        if i == 47 {
            app.garden_input(
                &Input {
                    h: 1,
                    ..Default::default()
                },
                DT,
            );
        }
        if i == 76 {
            app.garden_input(&key(257), DT);
        }
        frame(app, input, "G-Map", i, if i == 59 { "G-Map" } else { "" });
    }
    assert!(!app.walk.map && app.walk.pos.z == 2.);
    app.walk = Walk::default();
    app.walk.sunset = true;
    app.walk.pos.x = 14.35;
    app.walk.pos.z = 4.25;
    app.walk.pos.yaw = -1.25;
    app.walk.pos.pitch = -0.18;
    app.hud = false;
    for i in 0..120 {
        frame(
            app,
            input,
            "H-Pond",
            i,
            if i == 32 { "H-Reflections" } else { "" },
        );
    }
    // Freeze the *same* pose, lens and animation time across the four presets.
    for (level, label) in ["Low", "Medium", "High", "Ultra"].iter().enumerate() {
        profile(app, level as i32);
        app.walk.render();
        assert!(app.cfg.draw_world(3.25));
        unsafe {
            ui_shot_start();
            world_present();
        }
        save(&format!("I-{}-{label}.png", level + 1));
        unsafe { ui_end() }
        assert_eq!(unsafe { world_limits() }, 0);
    }
    for i in 0..144 {
        if i == 0 || i == 72 {
            app.prefs(1, Garden);
            profile(app, if i == 0 { 0 } else { 3 });
        }
        if i == 36 || i == 108 {
            app.go(Garden);
        }
        frame(
            app,
            input,
            "I-Graphics",
            i,
            if i == 93 { "I-Settings" } else { "" },
        );
    }
    app.hud = true;
    app.walk = old_walk;
    app.cfg = old_cfg;
    app.go(Garden);
    app.save_walk();
}
