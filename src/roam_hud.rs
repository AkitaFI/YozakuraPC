//! Exploration overlay. Map coordinates are in metres, with north at -Z.
use crate::ffi::{
    block, grad, night_hud_draw, night_hud_pose, now, rect, rhomb, spaced, text_width, txt, GetFPS,
    GetFrameTime,
};
use crate::{action::HEROES, roam::WAYPOINTS, settings::Config};

extern "C" {
    fn night_hud_status(
        active: i32,
        hp: f32,
        max_hp: f32,
        stamina: f32,
        reserve_hp: f32,
        reserve_max: f32,
        reserve_energy: f32,
        cooldown: f32,
        skill: *const std::ffi::c_char,
        goal_x: f32,
        goal_z: f32,
    );
    fn guard_anchor(index: i32, x: *mut f32, y: *mut f32) -> i32;
    fn stroke(x: f32, y: f32, ex: f32, ey: f32, width: f32, color: u32);
    fn roam_portrait(index: i32, x: f32, y: f32, size: f32);
}

const INK: u32 = 0x151127ff;
const SNOW: u32 = 0xfff9ffff;
const PETAL: u32 = 0xffa6caff;
const GOLD: u32 = 0xffd68eff;
const LILAC: u32 = 0xd2cdeaff;
const MINT: u32 = 0x78f0dcff;
const HAIRLINE: u32 = 0xe0cef738;

type Point<'a> = (f32, f32, &'a str);
type Dialogue<'a> = (&'a str, &'a str, [&'a str; 2], usize);

fn panel(x: f32, y: f32, w: f32, h: f32, r: f32, c: u32) {
    unsafe { block(x, y, w, h, r, c) }
}
fn line(x: f32, y: f32, xx: f32, yy: f32, t: f32, c: u32) {
    unsafe { stroke(x, y, xx, yy, t, c) }
}
fn gem(x: f32, y: f32, d: f32, c: u32) {
    unsafe { rhomb(x, y, d, c) }
}
fn dot(x: f32, y: f32, d: f32, c: u32) {
    panel(x - d / 2., y - d / 2., d, d, d / 2., c);
}
fn key(name: &str, x: f32, y: f32, w: f32) {
    panel(x - w / 2., y - 13., w, 26., 5., 0xd5c9ec98);
    panel(x - w / 2. + 1., y - 12., w - 2., 24., 4., 0x28223cfa);
    if !name.is_empty() {
        txt(name, x, y, 14., w - 7., SNOW, 3);
    }
}

fn lines(s: &str, width: f32, size: f32) -> (&str, &str) {
    if text_width(s, size) <= width {
        return (s, "");
    }
    // Split at a word boundary near the visual centre of a two-line caption.
    let half = text_width(s, size) * 0.5;
    let split = s
        .match_indices(' ')
        .map(|(i, _)| i)
        .min_by_key(|&i| (text_width(&s[..i], size) - half).abs() as i32)
        .unwrap_or(s.len());
    (&s[..split], s[split..].trim_start())
}

fn done(idx: usize, flags: u32) -> bool {
    (2..=6).contains(&idx) && flags & (1 << (idx - 2)) != 0
}

pub fn party_portrait(index: u8, x: f32, y: f32, size: f32) {
    dot(x, y, size + 5., 0x9894e8ff);
    dot(x, y, size + 2., INK);
    unsafe { roam_portrait(index as i32, x, y, size) }
}

fn marker(x: f32, y: f32, index: usize, complete: bool, big: bool) {
    let size = if big { 26. } else { 13. };
    let color = match index {
        _ if complete => MINT,
        0 | 1 => PETAL,
        2..=4 => GOLD,
        5 => 0xc6b3ffff,
        6 => 0x9adfffff,
        _ => LILAC,
    };
    if index < 2 {
        dot(x, y, size + 4., INK);
        dot(x, y, size + 1., color);
        if big {
            unsafe { roam_portrait(index as i32, x, y, size - 2.) }
        } else {
            dot(x, y, 5., INK);
        }
    } else if complete {
        dot(x, y, size, INK);
        let r = size * 0.25;
        line(x - r, y, x - r * 0.3, y + r * 0.66, 2., color);
        line(x - r * 0.3, y + r * 0.66, x + r, y - r * 0.65, 2., color);
    } else {
        gem(x, y, size + 5., INK);
        gem(x, y, size, color);
        if big {
            txt(&(index - 1).to_string(), x, y, 14., 16., INK, 3);
        } else {
            gem(x, y, 5., INK);
        }
    }
}

struct Plan {
    x: f32,
    y: f32,
    scale: f32,
    big: bool,
}
impl Plan {
    fn at(&self, x: f32, z: f32) -> (f32, f32) {
        (self.x + x * self.scale, self.y + z * self.scale)
    }
    fn shape(&self, x: f32, z: f32, w: f32, h: f32, r: f32, c: u32) {
        let s = self.scale;
        let (u, v) = self.at(x - w / 2., z - h / 2.);
        panel(u, v, w * s, h * s, r * s, c);
    }
    fn path(&self, x: f32, z: f32, ex: f32, ez: f32, w: f32, c: u32) {
        let (u, v) = self.at(x, z);
        let (a, b) = self.at(ex, ez);
        line(u, v, a, b, w * self.scale, c);
    }
    fn terrain(&self) {
        self.shape(0., 0., 61., 65., 2.5, 0x504871ff);
        self.shape(0., 0., 60.4, 64.4, 2.2, 0x251f40ff);
        // Garden perimeter and the four groves flanking the approach.
        for sign in [-1., 1.] {
            for (x, z, w, h) in [
                (18., -23., 14., 10.),
                (25., 0., 6., 15.),
                (11., 22., 11., 12.),
                (23., 23., 9., 14.),
            ] {
                self.shape(x * sign, z, w, h, 2.2, 0x343254ff);
                if self.big {
                    for (dx, dz, r) in
                        [(-0.24, -0.14, 1.55), (0.05, 0.10, 1.8), (0.18, -0.18, 1.34)]
                    {
                        self.shape(
                            (x + dx * w) * sign,
                            z + dz * h,
                            r * 2.,
                            r * 2.,
                            r,
                            0x5a4169ff,
                        );
                    }
                }
            }
        }
        let road = 0x83738dff;
        self.shape(0., 6., 4., 48., 0., road);
        for sign in [-1., 1.] {
            self.shape(0., sign * 12., 42., 3.4, 1., road);
            self.shape(sign * 19., 0., 3.4, 24., 0., road);
        }
        self.shape(0., 0., 27.2, 17., 1., 0x709abfff);
        self.shape(0., 0., 26., 16., 0.8, 0x345985ff);
        if self.big {
            for (x, z, w) in [
                (-9., -4., 3.),
                (-7., -3., 2.),
                (-9., 3., 2.),
                (7., 1., 3.),
                (5., 2., 2.),
                (9., -4., 2.),
            ] {
                self.path(x, z, x + w, z, 0.15, 0xa3c9eaa6);
            }
        }
        self.shape(0., 0., 4.55, 17.4, 0.15, 0xffacafff);
        self.shape(0., 0., 3.7, 17.4, 0., 0x9d5d72ff);
        if self.big {
            for i in -7..=7 {
                self.path(-1.85, i as f32, 1.85, i as f32, 0.10, 0xfdbab6a0);
            }
        }
        for (x, z, w, h) in [
            (0., -23., 18., 10.),
            (-20., -12., 7., 7.),
            (20., -12., 7., 7.),
        ] {
            self.shape(x, z, w, h, 0.4, 0xd4b49aff);
            self.shape(x, z, w - 0.75, h - 0.75, 0.25, 0x5c4768ff);
            self.path(x - w * 0.35, z, x + w * 0.35, z, 0.35, 0xd4b49aff);
            for sign in [-1., 1.] {
                self.path(
                    x - w * 0.35,
                    z,
                    x - w * 0.46,
                    z + sign * h * 0.43,
                    0.22,
                    0xd4b49aff,
                );
                self.path(
                    x + w * 0.35,
                    z,
                    x + w * 0.46,
                    z + sign * h * 0.43,
                    0.22,
                    0xd4b49aff,
                );
            }
        }
        self.shape(0., -18., 4., 1., 0., GOLD);
        self.path(-3., 24., 3., 24., 0.65, PETAL);
        for sign in [-1., 1.] {
            self.shape(sign * 2., 24., 0.86, 2., 0.1, PETAL);
        }
        if self.big {
            for (x, z, name) in [
                (0., -30., "ОСОБНЯК"),
                (-20., -17.5, "БЕСЕДКА"),
                (20., -17.5, "СВЯТИЛИЩЕ"),
                (0., 27.4, "ТОРИИ"),
                (-8.5, 0., "ЛУННЫЙ МОСТ"),
                (13.5, 25., "СТАРАЯ САКУРА"),
            ] {
                let (u, v) = self.at(x, z);
                spaced(name, u, v, 13., 140., SNOW, 11, 1.5);
            }
        }
    }

    fn player(&self, x: f32, z: f32, yaw: f32) {
        let (px, py) = self.at(x, z);
        let (dx, dy) = yaw.sin_cos();
        let r = if self.big { 10. } else { 7. };
        dot(px, py, 2.9 * r, 0x65fff980);
        dot(px, py, 2.1 * r, INK);
        let tip = (px + dx * r * 1.5, py - dy * r * 1.5);
        for s in [-1., 1.] {
            line(
                tip.0,
                tip.1,
                px + (-dx + s * dy) * r * 0.78,
                py + (dy + s * dx) * r * 0.78,
                r * 0.44,
                MINT,
            );
        }
        dot(px, py, r * 0.7, SNOW);
    }

    fn plot(&self, player: (f32, f32, f32), flags: u32, points: &[Point], hero: u8) {
        self.terrain();
        for (i, &(x, z, name)) in points.iter().enumerate().rev() {
            if i == (1 - hero) as usize || (!self.big && (i > 6 || done(i, flags))) {
                continue;
            }
            let (u, v) = self.at(x, z);
            let art = if i < 2 {
                portrait(name).unwrap_or(i)
            } else {
                i
            };
            let spread = if i < 2 && (x - player.0).hypot(z - player.1) < 3. {
                if x > 24. {
                    -30.
                } else {
                    30.
                }
            } else {
                0.
            };
            marker(u + spread, v, art, done(i, flags), self.big);
        }
    }
}

fn portrait(name: &str) -> Option<usize> {
    if name.contains("Тай") {
        Some(0)
    } else if name.contains("Муцуми") {
        Some(1)
    } else {
        None
    }
}

fn heading(place: &str, objective: &str, flags: u32, x: f32, y: f32, width: f32) {
    spaced("ОСОБНЯК ЁДЗАКУРА", x, y, 13., width - 100., PETAL, 9, 2.);
    for i in 0..3 {
        let px = x + width - 50. + i as f32 * 21.;
        gem(px, y, 14., GOLD);
        if flags & (1 << i) == 0 {
            gem(px, y, 9., INK);
        }
    }
    txt(place, x, y + 32., 27., width, SNOW, 9);
    let (a, b) = lines(objective, width - 18., 17.);
    gem(x + 5., y + 65., 9., GOLD);
    txt(a, x + 18., y + 65., 17., width - 18., LILAC, 8);
    if !b.is_empty() {
        txt(b, x + 18., y + 87., 17., width - 18., LILAC, 8);
    }
}

const GARDEN: Plan = Plan {
    x: 958.,
    y: 405.,
    scale: 10.1,
    big: true,
};
fn waypoint_row(i: usize) -> (f32, f32) {
    (177. + (i % 2) as f32 * 215., 492. + (i / 2) as f32 * 43.)
}
pub fn waypoint_at(x: f32, y: f32) -> Option<usize> {
    WAYPOINTS.iter().enumerate().position(|(i, &(u, v, _))| {
        let (left, top) = waypoint_row(i);
        let (cx, cy) = GARDEN.at(u, v);
        ((left..left + 201.).contains(&x) && (top..top + 37.).contains(&y))
            || (x - cx).hypot(y - cy) < 14.
    })
}

#[allow(clippy::too_many_arguments)]
fn atlas(
    pad: bool,
    player: (f32, f32, f32),
    place: &str,
    objective: &str,
    flags: u32,
    points: &[Point],
    patrol: &crate::action::Patrol,
    selected: usize,
    error: &str,
) {
    rect(-3500., -1200., 8440., 3210., 0x0b081ed8);
    panel(128., 44., 1184., 722., 20., 0x776b93bc);
    panel(129., 45., 1182., 720., 19., 0x18142dfc);
    panel(186., 57., 182., 3., 1.5, PETAL);
    heading(place, objective, flags, 180., 100., 407.);
    line(180., 218., 587., 218., 1., HAIRLINE);
    spaced("ОБОЗНАЧЕНИЯ", 180., 247., 14., 395., PETAL, 1, 2.);
    for (i, &(_, _, title)) in points.iter().enumerate() {
        let x = 193. + (i / 5) as f32 * 215.;
        let y = 282. + (i % 5) as f32 * 32.;
        let completed = done(i, flags);
        let art = if i < 2 {
            portrait(title).unwrap_or(i)
        } else {
            i
        };
        let leader = art == patrol.progress.hero as usize;
        marker(x, y, art, completed, true);
        txt(
            title,
            x + 22.,
            y,
            15.,
            166.,
            if completed || leader { MINT } else { SNOW },
            if i < 2 { 1 } else { 0 },
        );
    }
    line(180., 439., 587., 439., 1., HAIRLINE);
    spaced("БЫСТРОЕ ПЕРЕМЕЩЕНИЕ", 180., 468., 14., 395., PETAL, 1, 2.);
    let plan = GARDEN;
    plan.plot(player, flags, points, patrol.progress.hero);
    plan.shape(12.5, -20.5, 7., 5., 0.4, 0x8077acff);
    let (cx, cy) = plan.at(12.5, -20.5);
    gem(cx, cy, 17., if patrol.progress.intel { MINT } else { GOLD });
    for g in &patrol.guards {
        if g.hp <= 0. {
            continue;
        }
        let (x, y) = plan.at(g.x, g.z);
        dot(x, y, 20., INK);
        gem(x, y, 15., 0xff738cff);
        line(
            x,
            y,
            x + g.facing.sin() * 19.,
            y - g.facing.cos() * 19.,
            2.5,
            0xff738cff,
        );
    }
    for (i, &(x, z, title)) in WAYPOINTS.iter().enumerate() {
        let (u, v) = plan.at(x, z);
        let (left, top) = waypoint_row(i);
        let current = i == selected;
        let open = patrol.progress.waypoints & (1 << i) != 0;
        let color = if open { MINT } else { 0x9286afff };
        if current {
            gem(u, v, 33., GOLD);
            panel(left - 1., top - 1., 203., 39., 8., GOLD);
        }
        gem(u, v, 24., INK);
        gem(u, v, 18., color);
        gem(u, v, 8., INK);
        panel(
            left,
            top,
            201.,
            37.,
            7.,
            if current { 0x403354ff } else { 0x25203cff },
        );
        gem(left + 17., top + 18.5, 14., color);
        gem(left + 17., top + 18.5, 6., INK);
        txt(
            title,
            left + 33.,
            top + 18.5,
            15.,
            158.,
            if open { SNOW } else { LILAC },
            1,
        );
    }
    let (tx, tz, _) = WAYPOINTS[selected];
    let distance = (tx - player.0).hypot(tz - player.1);
    let info = if !error.is_empty() {
        error.to_string()
    } else if patrol.progress.waypoints & (1 << selected) == 0 {
        format!("Не открыто · до точки {distance:.0} м")
    } else {
        format!("Доступно · до точки {distance:.0} м")
    };
    txt(
        &info,
        180.,
        644.,
        16.,
        408.,
        if error.is_empty() { LILAC } else { GOLD },
        1,
    );
    key(if pad { "A" } else { "Enter" }, 206., 702., 58.);
    txt("Перейти", 247., 702., 16., 125., SNOW, 1);
    key(if pad { "B" } else { "Esc" }, 401., 702., 50.);
    txt("Закрыть карту", 440., 702., 16., 154., SNOW, 1);
    plan.player(player.0, player.1, player.2);
    gem(702., 751., 13., 0xff738cff);
    txt("Патруль", 720., 751., 15., 100., SNOW, 1);
    gem(
        839.,
        751.,
        13.,
        if patrol.progress.intel { MINT } else { GOLD },
    );
    txt("Свиток на восточной стене", 856., 751., 15., 322., SNOW, 1);
    txt("С", 1237., 100., 16., 20., SNOW, 11);
    line(1237., 112., 1237., 136., 1.6, SNOW);
    gem(1237., 114., 8., PETAL);
}

pub fn answer_at(x: f32, y: f32) -> Option<usize> {
    (0..2).find(|i| {
        let left = 363. + *i as f32 * 361.;
        (left..left + 351.).contains(&x) && (725.0..762.).contains(&y)
    })
}
fn conversation((who, speech, choices, selected): Dialogue, cfg: &Config, pad: bool) {
    unsafe { grad(-3000., 576., 7440., 260., 0x0b071d00, 0x0b071d9c, 1) }
    let actor = portrait(who);
    let show = actor.is_none() || cfg.v("subdialog") != 0;
    let name = actor.is_none() || cfg.v("subnames") != 0;
    let size = [17., 20., 24., 29.][cfg.v("subsize") as usize];
    let bg = [0x18132c00, 0x18132c77, 0x120925b8, 0x18132cff][cfg.v("subbg") as usize];
    let fg = [SNOW, 0xffed99ff, 0xb2ebffff][cfg.v("subcolor") as usize];
    let left = if actor.is_some() { 431. } else { 358. };
    let width = 1113. - left;
    let mut lines = Vec::new();
    if show {
        let mut rest = speech;
        while !rest.is_empty() {
            let split = rest
                .match_indices(' ')
                .map(|(n, _)| n)
                .take_while(|&n| text_width(&rest[..n], size) <= width)
                .last();
            if text_width(rest, size) <= width || split.is_none() {
                lines.push(rest);
                break;
            }
            let n = split.unwrap();
            lines.push(&rest[..n]);
            rest = rest[n..].trim_start();
        }
    }
    let lh = size * 1.23;
    let top = 714. - (lines.len() as f32 * lh + if name { 54. } else { 18. }).max(79.);
    panel(305., top, 847., 767. - top, 11., bg);
    if let Some(index) = actor {
        let centre = (top + 714.) / 2.;
        dot(366., centre, 75., 0xffbee7e9);
        dot(366., centre, 72., INK);
        unsafe { roam_portrait(index as i32, 366., centre, 69.) }
    }
    if name {
        let full = match who {
            "Тайё" => "Тайё Асано",
            "Муцуми" => "Муцуми Ёдзакура",
            _ => who,
        };
        txt(full, left, top + 19., 19., width, SNOW, 9);
        unsafe { grad(left, top + 34., width, 1.3, 0xe3b3e7cb, 0xe3b3e700, 0) };
    }
    for (i, line) in lines.iter().rev().enumerate() {
        txt(line, left, 707. - (i as f32 + 0.5) * lh, size, width, fg, 0);
    }
    for (index, answer) in choices.into_iter().enumerate() {
        let active = index == selected;
        let x = 363. + index as f32 * 361.;
        panel(
            x,
            725.,
            351.,
            37.,
            5.,
            if active { 0x663c85dc } else { 0x15102b98 },
        );
        if active {
            gem(x + 17., 743., 10., PETAL);
        }
        txt(
            answer,
            x + 182.,
            743.,
            16.,
            302.,
            if active { SNOW } else { LILAC },
            3,
        );
    }
    let accept = cfg.key(17, pad);
    txt(
        &format!(
            "{}  ·  Ответить       {}  ·  Закрыть",
            accept,
            if pad { "B" } else { "Esc" }
        ),
        720.,
        785.,
        14.,
        620.,
        LILAC,
        3,
    );
}

#[allow(clippy::too_many_arguments)]
pub fn draw(
    x: f32,
    z: f32,
    yaw: f32,
    place: &str,
    objective: &str,
    prompt: &str,
    flags: u32,
    map: bool,
    cfg: &Config,
    pad: bool,
    dialog: Option<Dialogue>,
    points: &[Point],
    patrol: &crate::action::Patrol,
    waypoint: usize,
    map_error: &str,
) {
    let player = (x, z, yaw);
    if map {
        atlas(
            pad, player, place, objective, flags, points, patrol, waypoint, map_error,
        );
        return;
    }
    if let Some(text) = dialog {
        conversation(text, cfg, pad);
        return;
    }
    let objective = std::ffi::CString::new(objective).unwrap();
    let kit = patrol.kit();
    let reserve = &HEROES[(patrol.progress.hero ^ 1) as usize];
    let (hp, stamina, _) = patrol.reserve();
    let skill = std::ffi::CString::new(kit.skill).unwrap();
    // Use the same world coordinates as the full map. Re-evaluate the next
    // objective after collecting a seal or subduing an entrance guard.
    let point = |i: usize| (points[i].0, points[i].1);
    let goal = if patrol.progress.ambush() {
        patrol.guards[4..]
            .iter()
            .find(|g| g.hp > 0.)
            .map(|g| (g.x, g.z))
    } else if (patrol.progress.opening && patrol.progress.met != 3)
        || (flags & 16 != 0 && flags & 96 != 96)
    {
        Some(point(patrol.progress.hero as usize))
    } else {
        (2..=6).find(|&i| !done(i, flags)).map(point)
    };
    let (gx, gz) = goal.unwrap_or((f32::NAN, f32::NAN));
    unsafe {
        night_hud_status(
            patrol.progress.hero as i32,
            patrol.hp,
            kit.max_hp,
            patrol.stamina / kit.max_stamina,
            hp,
            reserve.max_hp,
            stamina / reserve.max_stamina,
            patrol.cooldown,
            skill.as_ptr(),
            gx / 29.,
            gz / 31.,
        );
        night_hud_pose(x / 29., z / 31., yaw);
        night_hud_draw(
            if cfg.v("motion") != 0 { now() } else { 0. },
            -1.,
            if cfg.v("counter") != 0 { GetFPS() } else { -1 },
            GetFrameTime() * 1000.,
            0,
            0,
            objective.as_ptr(),
        );
    }
    if !prompt.is_empty() {
        let pulse = (now() * 3.).sin();
        let width = text_width(prompt, 19.).min(760.) + 75.;
        panel(720. - width / 2., 616., width, 48., 9., 0x1d1433ed);
        gem(744. - width / 2., 640., 14. + pulse * 2., GOLD);
        txt(prompt, 728., 640., 19., width - 58., SNOW, 11);
        panel(686., 662., 68., 2., 1., PETAL);
    }
}

pub fn combat(
    a: &crate::action::Patrol,
    cfg: &Config,
    pad: bool,
    low: bool,
    p: crate::roam::Position,
) {
    for (i, g) in a.guards.iter().enumerate() {
        let tracked = a.target == Some(i);
        if g.hp <= 0.
            || a.progress.roof
            || (g.x - p.x).hypot(g.z - p.z) > if tracked { 13. } else { 9. }
            || !crate::action::sight((g.x, g.z), (p.x, p.z), 0)
        {
            continue;
        }
        let (mut x, mut y) = (0., 0.);
        if unsafe { guard_anchor(i as i32, &mut x, &mut y) } == 0 {
            continue;
        }
        let color = if g.wind > 0. { GOLD } else { 0xff6584ff };
        if tracked {
            for side in [-1., 1.] {
                let px = x + side * 69.;
                line(px, y, px - side * 9., y - 8., 2.5, MINT);
                line(px, y, px - side * 9., y + 8., 2.5, MINT);
            }
        }
        panel(x - 53., y - 6., 106., 12., 6., 0x1c102ef0);
        panel(x - 50., y - 3., g.hp, 6., 3., color);
        if g.wind > 0. {
            gem(x, y - 31., 30., GOLD);
            txt("!", x, y - 31., 18., 16., INK, 3);
        } else if g.alert > 0. {
            rect(x - 50., y + 6., g.alert * 100., 2., GOLD);
        }
    }
    let alert = a
        .guards
        .iter()
        .filter(|g| g.hp > 0.)
        .map(|g| g.alert)
        .fold(0., f32::max);
    if low || alert > 0. || a.blocking || a.counter > 0. {
        let mode = if a.counter > 0. {
            "Контратака"
        } else if a.blocking {
            "Защита"
        } else if alert >= 1. {
            "Тревога"
        } else if low {
            "Скрытность"
        } else {
            "Вас заметили"
        };
        panel(620., 28., 200., 32., 14., 0x100c24af);
        txt(mode, 720., 44., 16., 175., SNOW, 3);
        if alert > 0. {
            rect(633., 58., 174. * alert, 2., 0xff747aff);
        }
    }
    if a.lifetime > 0. {
        panel(490., 70., 460., 41., 11., 0x19132ee9);
        txt(a.message, 720., 90., 18., 440., GOLD, 3);
    }
    if a.count_time > 0. {
        txt(&a.combo.to_string(), 1320., 351., 54., 130., GOLD, 3);
        txt("КОМБО", 1320., 390., 18., 133., SNOW, 3);
    }
    if a.aim {
        dot(720., 405., 8., 0x261c438e);
        dot(720., 405., 4., SNOW);
    }
    if a.counter > 0. {
        key(&cfg.key(18, pad), 853., 44., 50.);
    }
    if p.x > 8. && p.z < -12. && !a.progress.intel && a.lifetime == 0. && a.climb == 0. {
        let tip = if a.progress.roof {
            "Подойдите к свитку у дальней кромки"
        } else {
            "Свиток на восточной стене  ·  встаньте у кладки и нажмите прыжок"
        };
        panel(454., 685., 532., 32., 7., 0x17122bba);
        txt(tip, 720., 701., 15., 510., SNOW, 3);
    }
}
