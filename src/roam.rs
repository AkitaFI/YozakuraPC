use crate::{
    action::{on_roof, on_wall, Patrol, Progress, View, Vitals},
    ffi::*,
    roam_hud,
    roam_story::{Story, POINTS},
    settings::{dir, write, Config, BIND},
};
use serde::{Deserialize, Serialize};
use std::{f32::consts::TAU, fs};

extern "C" {
    fn roam_asset(i: i32, data: *const u8, len: i32);
    fn roam_init(vs: *const u8, fs: *const u8, points: *const f32) -> i32;
    fn roam_pose(pose: *const f32, flags: i32, sunset: f32, speaker: i32);
    fn roam_can(x: f32, z: f32, flags: i32) -> i32;
    fn DisableCursor();
    fn EnableCursor();
    pub fn roam_free();
}
pub fn load() -> bool {
    let maps: [&[u8]; 8] = [
        include_bytes!("../assets/roam/albedo.jpg"),
        include_bytes!("../assets/roam/surface.jpg"),
        include_bytes!("../assets/roam/beta/glow.png"),
        include_bytes!("../assets/roam/expressions.png"),
        include_bytes!("../assets/roam/uniforms.png"),
        include_bytes!("../assets/night/bridge.jpg"),
        include_bytes!("../assets/night/bridge_masks.png"),
        include_bytes!("../assets/roam/branch.png"),
    ];
    let hud = include_bytes!("../assets/night_ui/hud.png");
    let vs = concat!(include_str!("../c/roam.vs"), "\0");
    let fs = concat!(include_str!("../c/roam.fs"), "\0");
    let points = POINTS.map(|(x, z, _)| [x, z]);
    unsafe {
        for (i, bytes) in maps.iter().enumerate() {
            roam_asset(i as i32, bytes.as_ptr(), bytes.len() as i32);
        }
        night_hud_load(0, hud.as_ptr(), hud.len() as i32);
        roam_init(vs.as_ptr(), fs.as_ptr(), points.as_ptr().cast()) != 0
    }
}
pub fn disable() {
    unsafe { roam_pose(std::ptr::null(), 0, 0., 0) }
}
pub fn camera(pose: [f32; 5], flags: u32, sunset: f32, speaker: i32) {
    unsafe { roam_pose(pose.as_ptr(), flags as i32, sunset, speaker) }
}
#[derive(Clone, Copy, Serialize, Deserialize, Debug, PartialEq)]
pub struct Position {
    pub x: f32,
    pub z: f32,
    pub yaw: f32,
    pub pitch: f32,
}
impl Default for Position {
    fn default() -> Self {
        Self {
            x: 0.,
            z: 8.56,
            yaw: 0.,
            pitch: 0.,
        }
    }
}

// Destinations stand in the open, offset from each prop's collision volume.
pub const WAYPOINTS: [(f32, f32, &str); 6] = [
    (0., 23., "Южные ворота"),
    (0., 2., "Лунный мост"),
    (-16., -12., "Западная беседка"),
    (16., -12., "Святилище"),
    (0., -15., "Особняк"),
    (16., 21.6, "Старая сакура"),
];

#[derive(Default)]
pub struct Walk {
    pub pos: Position,
    pub story: Story,
    pub map: bool,
    pub patrol: Patrol,
    pub sunset: bool,
    locked: bool,
    skip_mouse: bool,
    running: bool,
    low: bool,
    height: f32,
    airborne: f32,
    speed_y: f32,
    step: f32,
    bob: f32,
    look: [f32; 2],
    manual_look: f32,
    recenter: Option<f32>,
    follow_yaw: Option<(f32, f32)>,
    waypoint: usize,
    map_error: &'static str,
}
impl Walk {
    pub fn new_game() -> Self {
        let mut game = Self::default();
        game.pos.z = 20.35;
        game.sunset = true;
        game.patrol.progress.third = true;
        game.patrol.progress.opening = true;
        game.patrol.progress.waypoints = 1;
        game.patrol.guards = game.patrol.progress.guards();
        game
    }
    // The playable bridge shortcut and capture pass share the same start.
    pub fn at_bridge() -> Self {
        let mut w = Self::new_game();
        w.patrol.progress.defeated = 48;
        w.patrol.progress.met = 3;
        w.patrol.progress.waypoints = 3;
        w.pos.z = 3.8;
        w.pos.x = -0.415;
        w.patrol.guards = w.patrol.progress.guards();
        w
    }
    pub fn interact(&mut self, index: usize) {
        if index < 2 {
            // Only the companion answers; the player already knows the letter.
            self.patrol.progress.met = 3;
            self.story.interact(self.patrol.progress.hero as usize);
            if self.story.flags & 16 != 0 {
                self.story.flags |= 32 | 64;
            }
        } else {
            self.story.interact(index);
        }
    }
    pub fn switch_hero(&mut self) -> bool {
        !self.modal() && self.patrol.switch_hero()
    }
    pub fn in_combat(&self) -> bool {
        let p = &self.patrol;
        p.target.is_some()
            || p.damage > 0.
            || p.strike > 0.
            || p.burst > 0.
            || p.dash > 0.
            || p.guards
                .iter()
                .any(|g| g.hp > 0. && (g.alert >= 1. || g.wind > 0.))
    }
    pub fn grounded(&self) -> bool {
        self.airborne == 0. && self.patrol.climb == 0.
    }
    pub fn map_input(
        &mut self,
        x: f32,
        y: f32,
        moved: bool,
        click: bool,
        direction: i32,
        accept: bool,
    ) -> bool {
        let hover = roam_hud::waypoint_at(x, y);
        if direction != 0 {
            self.waypoint =
                (self.waypoint as i32 + direction).rem_euclid(WAYPOINTS.len() as i32) as usize;
            self.map_error = "";
        } else if let Some(i) = hover.filter(|_| moved || click) {
            if self.waypoint != i {
                self.map_error = "";
                self.waypoint = i;
            }
        }
        if !(accept || (click && hover.is_some())) {
            return false;
        }
        let (x, z, name) = WAYPOINTS[self.waypoint];
        self.map_error = if self.patrol.progress.waypoints & (1 << self.waypoint) == 0 {
            "Сначала посетите эту точку пешком"
        } else if self.in_combat() {
            "Сначала выйдите из боя"
        } else if !self.grounded() || self.patrol.progress.roof {
            "Сначала спуститесь на землю"
        } else if unsafe { roam_can(x, z, self.story.flags as i32) == 0 }
            || self
                .patrol
                .guards
                .iter()
                .any(|g| g.hp > 0. && (g.x - x).hypot(g.z - z) < 2.5)
        {
            "Место прибытия занято"
        } else {
            ""
        };
        if !self.map_error.is_empty() {
            play(3);
            return false;
        }
        self.pos = Position {
            x,
            z,
            ..Default::default()
        };
        self.patrol.progress.facing = 0.;
        self.patrol.speed = 0.;
        self.patrol.aim = false;
        self.patrol.blocking = false;
        self.patrol.guard = 0.;
        self.follow_yaw = None;
        self.recenter = None;
        self.map = false;
        self.patrol.notify(name);
        play(69);
        true
    }
    pub fn save(&self) -> bool {
        let mut progress = self.patrol.progress;
        progress.sunset = self.sunset;
        write(
            "roam.json",
            &(self.pos, self.story.flags, progress, self.patrol.vitals()),
        )
        .is_ok()
    }
    pub fn resume(&mut self) {
        let Some(buf) = fs::read(dir().join("roam.json")).ok() else {
            return;
        };
        let saved = serde_json::from_slice::<(Position, u32, Progress, [Vitals; 2])>(&buf)
            .map(|(p, f, progress, team)| (p, f, progress, Some(team)))
            .or_else(|_| {
                serde_json::from_slice::<(Position, u32, Progress)>(&buf)
                    .map(|(p, f, progress)| (p, f, progress, None))
            })
            .or_else(|_| {
                serde_json::from_slice::<(Position, u32)>(&buf)
                    .map(|(p, f)| (p, f, Progress::default(), None))
            });
        if let Ok((p, flags, mut progress, team)) = saved {
            if flags <= 127
                && (flags & 8 == 0 || flags & 7 == 7)
                && (flags & 16 == 0 || flags & 8 != 0)
                && (flags & 96 == 0 || flags & 16 != 0)
                && p.yaw.is_finite()
                && p.pitch.abs() <= 1.46
                && (if progress.roof {
                    on_roof(p)
                } else {
                    unsafe { roam_can(p.x, p.z, flags as i32) != 0 }
                })
            {
                progress.defeated &= if progress.opening { 63 } else { 15 };
                progress.met &= 3;
                progress.waypoints |= 1;
                if !progress.ambush() && (progress.met == 3 || !progress.opening) {
                    progress.waypoints |= 2;
                }
                progress.waypoints |=
                    ((flags & 3) << 2 | (flags & 8) << 1 | (flags & 4) << 3) as u8;
                progress.facing = progress.facing.rem_euclid(TAU);
                progress.zoom = progress.zoom.clamp(-1.5, 2.6);
                *self = Self::default();
                self.pos = p;
                self.story.flags = flags;
                self.sunset = progress.sunset;
                self.patrol.restore(progress, team);
            }
        }
    }
    pub fn special(&mut self) -> bool {
        let a = &mut self.patrol;
        if a.climb > 0. {
            return true;
        }
        if a.progress.roof {
            if !a.progress.intel && (self.pos.x - 12.5).hypot(self.pos.z + 21.) < 2.3 {
                a.progress.intel = true;
                a.notify("Свиток разведки получен");
                play(69);
            } else {
                a.progress.roof = false;
                self.pos.z = -17.2;
                self.pos.yaw = std::f32::consts::PI;
                self.pos.pitch = 0.;
                play(67);
            }
            return true;
        }
        if self.low {
            if let Some(i) = a.sneak(self.pos) {
                a.defeat(i, true);
                return true;
            }
        }
        if on_wall(self.pos) {
            self.low = false;
            self.height = 0.;
            self.airborne = 0.;
            self.speed_y = 0.;
            a.climb_start(&mut self.pos);
            return true;
        }
        false
    }
    pub fn replay_step(&mut self, phase: f32) {
        self.step = phase.fract();
    }
    pub fn zoom(&mut self, wheel: i32) {
        let a = &mut self.patrol.progress;
        a.zoom = (a.zoom - wheel as f32 * 0.42).clamp(-1.5, 2.6);
    }
    pub fn cursor(&mut self, lock: bool) {
        if self.locked == lock {
            return;
        }
        self.locked = lock;
        self.skip_mouse = true;
        self.look = [0.; 2];
        if lock {
            self.map_error = "";
        }
        unsafe {
            if lock {
                DisableCursor()
            } else {
                EnableCursor()
            }
        }
    }
    pub fn modal(&self) -> bool {
        self.map || self.story.dialog().is_some()
    }
    fn crossing(&self) -> bool {
        let a = &self.patrol.progress;
        a.opening
            && !a.ambush()
            && a.met == 3
            && self.story.flags == 0
            && self.pos.x.abs() < 1.9
            && (-8.2..4.9).contains(&self.pos.z)
    }
    pub fn nearest(&self) -> Option<usize> {
        let p = self.pos;
        let (s, c) = p.yaw.sin_cos();
        let mut best = None;
        let mut score = f32::MAX;
        for (i, &(x, z, _)) in POINTS.iter().enumerate() {
            if i < 2
                && (i != self.patrol.progress.hero as usize
                    || self.patrol.progress.partner(p)
                    || self.crossing())
            {
                continue;
            }
            let (u, v) = (x - p.x, z - p.z);
            let d = u.hypot(v);
            let facing = (s * u - c * v) / d.max(0.01);
            let cost = if i < 2 { d * 0.11 } else { d } - 3.5 * facing;
            if d < 2.95 && facing > 0.12 && cost < score && !self.story.prompt(i).is_empty() {
                best = Some(i);
                score = cost;
            }
        }
        best
    }

    // Resolve each axis separately, so hitting a post still lets us slide past it.
    pub fn travel(&mut self, dx: f32, dz: f32) -> f32 {
        let p = &mut self.pos;
        if self.patrol.progress.roof {
            let old = *p;
            p.x = (p.x + dx).clamp(9.36, 15.69);
            p.z = (p.z + dz).clamp(-22.69, -18.26);
            return (p.x - old.x).hypot(p.z - old.z);
        }
        let old = *p;
        let n = (dx.abs().max(dz.abs()) / 0.09).ceil().max(1.) as i32;
        for _ in 0..n {
            let x = p.x + dx / n as f32;
            let z = p.z + dz / n as f32;
            unsafe {
                if roam_can(x, p.z, self.story.flags as i32) != 0 {
                    p.x = x;
                }
                if roam_can(p.x, z, self.story.flags as i32) != 0 {
                    p.z = z;
                }
            }
        }
        for (i, &(x, z, _)) in WAYPOINTS.iter().enumerate() {
            if (p.x - x).hypot(p.z - z) <= 4.25 {
                self.patrol.progress.waypoints |= 1 << i;
            }
        }
        (p.x - old.x).hypot(p.z - old.z)
    }
    fn floor(&self) -> i32 {
        let x = self.pos.x.abs();
        let z = self.pos.z;
        if (x < 2.25 && z.abs() < 8.1)
            || (x < 9.3 && (-28.3..-17.4).contains(&z))
            || ((x - 20.).abs() < 3.6 && (z + 12.).abs() < 3.6)
        {
            67
        } else if x < 2.
            || (x < 21. && (z.abs() - 12.).abs() < 2.)
            || ((x - 19.).abs() < 2. && z.abs() < 10.)
            || (self.pos.x > 10.4 && self.pos.x < 19. && (z - 21.6).abs() < 1.4)
            || ((self.pos.x - 19.).abs() < 1.5 && (z - 18.5).abs() < 4.5)
        {
            66
        } else {
            68
        }
    }
    pub fn update(&mut self, cfg: &Config, dt: f32, k: i32, p: i32) {
        self.simulate(cfg, dt, k, p, false)
    }
    // Offline captures feed one held movement key through normal player physics.
    pub fn replay_forward(&mut self, cfg: &Config, dt: f32) {
        self.simulate(cfg, dt, 0, 0, true)
    }
    fn simulate(&mut self, cfg: &Config, dt: f32, k: i32, p: i32, forward: bool) {
        let binding = |i: usize, gamepad: bool| cfg.v(&format!("{}_{}", gamepad as i32, BIND[i].0));
        let held = |i| unsafe {
            if forward && i == 10 {
                return 1.;
            }
            let key = binding(i, false);
            let button = binding(i, true);
            let down = if key >= 500 {
                IsMouseButtonDown(key - 500)
            } else {
                key > 0 && IsKeyDown(key)
            };
            (down || (button > 0 && IsGamepadButtonDown(0, button))) as i32 as f32
        };
        let pressed = |i| (k != 0 && k == binding(i, false)) || (p != 0 && p == binding(i, true));
        if self.patrol.climb > 0. {
            self.patrol.tick_climb(&mut self.pos, dt);
            return;
        }
        if pressed(21) {
            self.recenter = Some(self.patrol.progress.facing);
            self.patrol.target = None;
            self.look = [0.; 2];
            self.follow_yaw = None;
        }
        if pressed(28) {
            self.patrol.toggle_target(self.pos, self.story.flags);
            self.recenter = None;
        }
        self.patrol.aim = held(19) > 0. || pressed(19);
        let target = self.patrol.target_yaw(self.pos, self.story.flags);
        let mode = |i, toggle: &str, current: bool| {
            if cfg.v(toggle) == 1 {
                current ^ ((k != 0 && k == binding(i, false)) || (p != 0 && p == binding(i, true)))
            } else {
                held(i) > 0.
            }
        };
        let dead = cfg.v("dead") as f32 / 100.;
        let axis = |n| {
            let v = unsafe { pad_axis(n) };
            v.signum() * (v.abs() - dead).max(0.) / (1. - dead)
        };
        let (mut dx, mut dy) = (0., 0.);
        if self.locked && !self.skip_mouse {
            unsafe { patrol_mouse(&mut dx, &mut dy) }
        }
        self.skip_mouse = false;
        let inv = |s: &str| (1 - 2 * cfg.v(s)) as f32;
        let speed = cfg.v("mouse") as f32 * 0.00005;
        let stick = cfg.v("stick") as f32 * 0.048 * dt;
        let turn_body = held(24) > 0. && !self.patrol.aim && target.is_none();
        let horizontal = (dx * speed + axis(2) * stick) * inv("invx");
        let vertical = dy * speed * inv("invy") + axis(3) * stick * inv("flip");
        self.manual_look = (self.manual_look - dt).max(0.);
        if horizontal.abs() + vertical.abs() > 0.00001 || turn_body {
            self.manual_look = 0.8;
            self.recenter = None;
        }
        if turn_body {
            self.look[0] = 0.;
            if self.patrol.strike <= 0. && self.patrol.burst <= 0. {
                self.patrol.progress.facing =
                    (self.patrol.progress.facing - horizontal).rem_euclid(TAU);
            }
        } else if target.is_none() {
            self.look[0] += horizontal;
        } else {
            self.look[0] = 0.;
        }
        self.look[1] -= vertical;
        let smooth = cfg.v("smooth") as f32;
        let blend = if smooth == 0. {
            1.
        } else {
            1. - (-dt * 1350. / smooth).exp()
        };
        self.pos.yaw = (self.pos.yaw + self.look[0] * blend).rem_euclid(TAU);
        self.pos.pitch = (self.pos.pitch + self.look[1] * blend).clamp(-1.46, 1.46);
        for v in &mut self.look {
            *v *= 1. - blend;
        }
        let towards = |from: f32, to: f32, rate: f32| {
            let delta = to - from;
            (from + delta.sin().atan2(delta.cos()) * (1. - (-dt * rate).exp())).rem_euclid(TAU)
        };
        if let Some(yaw) = target.or(self.recenter) {
            self.pos.yaw = towards(self.pos.yaw, yaw, 13.);
            if self.manual_look == 0. || self.recenter.is_some() {
                self.pos.pitch *= (-dt * 9.).exp();
            }
            if (self.pos.yaw - yaw).cos() > 0.99999 && self.pos.pitch.abs() < 0.002 {
                self.recenter = None;
            }
        }
        self.running = mode(14, "sprint", self.running);
        self.low = mode(15, "sneak", self.low);
        let attack_pose = Position {
            yaw: target.unwrap_or(self.pos.yaw),
            ..self.pos
        };
        if pressed(22) {
            self.patrol.attack(attack_pose, true, self.story.flags);
        } else if pressed(18) || held(18) > 0. {
            self.patrol.attack(attack_pose, false, self.story.flags);
        }
        if pressed(23) && self.patrol.stamina >= 23. && self.patrol.dash == 0. {
            self.patrol.dash = 0.205;
            self.patrol.stamina -= 23.;
            self.patrol.exhaustion = 0.64;
            play(79);
        }
        self.patrol.block(held(27) > 0. || pressed(27), dt);
        if self.patrol.stamina <= 1. || self.patrol.blocking {
            self.running = false;
        }
        if pressed(16) && !self.patrol.progress.roof && on_wall(self.pos) {
            self.special();
            return;
        }
        let crouch = if self.low { -0.58 } else { 0. };
        self.height += (crouch - self.height) * (1. - (-dt * 14.).exp());
        if self.airborne == 0.
            && !self.low
            && ((k != 0 && k == binding(16, false)) || (p != 0 && p == binding(16, true)))
        {
            self.speed_y = 4.55;
        }
        if self.speed_y != 0. || self.airborne > 0. {
            self.airborne += self.speed_y * dt - 7.25 * dt * dt;
            self.speed_y -= 14.5 * dt;
            if self.airborne <= 0. {
                self.airborne = 0.;
                self.speed_y = 0.;
                self.step = 0.;
                play(self.floor());
            }
        }
        let x = held(13) - held(12) + axis(0);
        let mut z = held(10) - held(11) - axis(1);
        if self.patrol.dash > 0. && x.hypot(z) < 0.1 {
            z = 1.;
        }
        let aim_body = self.patrol.aim || self.patrol.blocking || target.is_some();
        let mut movement_yaw = self.pos.yaw;
        let offset = x.atan2(z);
        if cfg.v("autocam") != 0
            && self.manual_look == 0.
            && !aim_body
            && self.recenter.is_none()
            && z > 0.24
            && x.abs() > 0.12
            && self.patrol.dash == 0.
        {
            // Keep a diagonal held in world space. Recalculating the desired
            // heading from the moving camera each frame makes W+D spiral.
            let (anchor, initial) = *self.follow_yaw.get_or_insert((self.pos.yaw, offset));
            if (offset - initial).abs() > 0.22 {
                self.follow_yaw = None;
            } else {
                movement_yaw = anchor;
                self.pos.yaw = towards(self.pos.yaw, anchor + offset, 2.6);
            }
        } else {
            self.follow_yaw = None;
        }
        let stride =
            dt * if self.patrol.dash > 0. {
                13.5
            } else if self.patrol.blocking {
                1.65
            } else if self.low {
                1.55
            } else if self.running {
                self.patrol.kit().run
            } else {
                3.35
            } / x.hypot(z).max(1.);
        let (s, c) = movement_yaw.sin_cos();
        let dist = self.travel(stride * (x * c + z * s), stride * (x * s - z * c));
        let progress = &mut self.patrol.progress;
        if aim_body {
            progress.facing = attack_pose.yaw;
        } else if x.hypot(z) > 0.05 && self.patrol.strike <= 0. && self.patrol.burst <= 0. {
            // No input: leave the model in world space while orbiting it.
            progress.facing = towards(progress.facing, movement_yaw + offset, 19.);
        }
        self.patrol.speed +=
            (if dist > 0.00001 { 1. } else { 0. } - self.patrol.speed) * (dt * 15.).min(1.);
        self.patrol
            .tick(self.pos, dt, self.low, self.running, self.story.flags);
        if self.patrol.hp <= 0. {
            self.pos = if self.patrol.progress.ambush() {
                Position {
                    z: 20.35,
                    ..Default::default()
                }
            } else {
                Position::default()
            };
            let progress = self.patrol.progress;
            self.patrol.restore(progress, None);
            self.follow_yaw = None;
            self.recenter = None;
            self.airborne = 0.;
            self.speed_y = 0.;
            self.patrol.notify("Возвращение в сад · задание сохранено");
        }
        let mut bounce = 0.;
        if self.airborne == 0. && dist > 0.00001 {
            self.step += dist
                / if self.low {
                    0.82
                } else if self.running {
                    1.9
                } else {
                    1.36
                };
            if self.step >= 1. {
                self.step -= 1.;
                play(self.floor());
            }
            if cfg.v("motion") * cfg.v("shake") != 0 {
                bounce = 0.028 * (TAU * self.step).sin();
            }
        }
        self.bob += (bounce - self.bob) * (dt * 17.).min(1.);
    }
    pub fn render(&self) {
        let p = self.pos;
        let pose = [
            p.x,
            p.z,
            p.yaw,
            p.pitch,
            1.555 + self.height + self.airborne + self.bob,
        ];
        let actor = self.story.dialog().map_or(0, |(name, _, _, _)| match name {
            "Муцуми" => 1,
            "Тайё" => 2,
            _ => 0,
        });
        camera(pose, self.story.flags, self.sunset as i32 as f32, actor);
        let a = &self.patrol;
        View {
            distance: if actor == 0 {
                if a.climb > 0. {
                    3.14
                } else {
                    3.05 + a.progress.zoom * 1.34
                }
            } else {
                0.
            },
            step: TAU * self.step,
            speed: a.speed * if self.running || a.dash > 0. { 1.5 } else { 1. },
            facing: a.progress.facing,
            low: (-self.height / 0.58).clamp(0., 1.),
            climb: a.climb,
            rise: a.rise(),
            strike: a.strike / 0.34,
            damage: a.damage / 0.52,
            aim: a.aim as i32 as f32,
            burst: a.burst / 0.54,
            air: self.airborne,
            roll: a.progress.intel as i32 as f32,
            partner: if self.crossing() {
                2.
            } else {
                a.progress.partner(p) as i32 as f32
            },
            npc: a.guards,
            hero: a.progress.hero as f32,
            guard: a.guard,
            ..View::default()
        }
        .push();
    }
    fn place(&self) -> &'static str {
        let Position { x, z, .. } = self.pos;
        if z < -18. && x.abs() < 9. && z > -28. {
            "Особняк Ёдзакура"
        } else if z < -8. && x < -15. {
            "Западная беседка"
        } else if z < -7. && x > 15. {
            "Святилище"
        } else if z < -8. {
            "Северный двор"
        } else if z.abs() < 8. && x.abs() < 2.3 {
            "Лунный мост"
        } else if z > 18. && x > 8. {
            "Старая сакура"
        } else if z > 20. {
            "Южные ворота"
        } else if x < -11. {
            "Западный берег"
        } else if x > 11. {
            "Восточный берег"
        } else {
            "Сад Ёдзакура"
        }
    }
    pub fn draw(&self, cfg: &Config, pad: bool) {
        let p = self.pos;
        let action = cfg.key(17, pad);
        let mut prompt = self
            .nearest()
            .map(|i| format!("{}  ·  {}", action, self.story.prompt(i)))
            .unwrap_or_default();
        let a = &self.patrol;
        if a.climb > 0. {
            prompt = "Подъём на стену".into();
        } else if a.progress.roof {
            prompt = format!(
                "{action}  ·  {}",
                if !a.progress.intel && (p.x - 12.5).hypot(p.z + 21.) < 2.3 {
                    "Забрать свиток"
                } else {
                    "Спуститься"
                }
            );
        } else if on_wall(p) {
            prompt = format!("{action}  ·  Забраться на стену");
        } else if self.low && a.sneak(p).is_some() {
            prompt = format!("{action}  ·  Обезвредить со спины");
        }
        if !self.modal() {
            roam_hud::combat(a, cfg, pad, self.low, p);
        }
        let mut points = POINTS;
        if a.progress.partner(p) || self.crossing() {
            let companion = &mut points[a.progress.hero as usize];
            companion.0 = p.x;
            companion.1 = p.z;
        }
        roam_hud::draw(
            p.x,
            p.z,
            p.yaw,
            self.place(),
            &if self.story.flags == 0
                && self
                    .story
                    .dialog()
                    .is_some_and(|(name, _, _, _)| matches!(name, "Тайё" | "Муцуми"))
                && !a.progress.ambush()
            {
                "Встреча на Лунном мосту".into()
            } else if self.crossing() {
                "Идите к особняку".into()
            } else if self.story.flags & 16 != 0 && self.story.flags & 96 != 96 {
                if a.progress.hero == 0 {
                    "Покажите письмо Муцуми на мосту"
                } else {
                    "Покажите письмо Тайё на мосту"
                }
                .into()
            } else {
                a.progress.mission(self.story.objective())
            },
            &prompt,
            self.story.flags,
            self.map,
            cfg,
            pad,
            self.story.dialog(),
            &points,
            &self.patrol,
            self.waypoint,
            self.map_error,
        );
    }
}
