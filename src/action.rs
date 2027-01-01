//! The patrol lives in map coordinates. Menus, dialogue and the map suspend it.
use crate::{ffi::play, roam::Position};
use serde::{Deserialize, Serialize};
use std::f32::consts::PI;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct Guard {
    pub x: f32,
    pub z: f32,
    pub hp: f32,
    pub alert: f32,
    pub hit: f32,
    pub facing: f32,
    pub wind: f32,
    pub stride: f32,
    pub moving: f32,
}
#[repr(C)]
#[derive(Default)]
pub struct View {
    pub distance: f32,
    pub step: f32,
    pub speed: f32,
    pub low: f32,
    pub climb: f32,
    pub rise: f32,
    pub strike: f32,
    pub damage: f32,
    pub aim: f32,
    pub burst: f32,
    pub air: f32,
    pub roll: f32,
    pub partner: f32,
    pub facing: f32,
    pub npc: [Guard; 6],
    pub hero: f32,
    pub guard: f32,
    pub inspect: f32,
    pub angle: f32,
    pub zoom: f32,
}
extern "C" {
    fn roam_view(view: *const View);
    pub fn roam_can(x: f32, z: f32, flags: i32) -> i32;
}
impl View {
    pub fn push(&self) {
        unsafe { roam_view(self) }
    }
}
const ENTRANCE: u8 = (1 << 4) | (1 << 5);
pub struct HeroKit {
    pub name: &'static str,
    pub equipment: &'static str,
    pub skill: &'static str,
    pub effect: &'static str,
    pub max_hp: f32,
    pub max_stamina: f32,
    pub attack: f32,
    pub cooldown: f32,
    pub run: f32,
}
pub const HEROES: [HeroKit; 2] = [
    HeroKit {
        name: "Тайё Асано",
        equipment: "Яэдзакура",
        skill: "Вспышка сакуры",
        effect: "Электрический разряд наносит 65 урона в радиусе 5,6 м.",
        max_hp: 100.,
        max_stamina: 100.,
        attack: 35.,
        cooldown: 5.,
        run: 6.1,
    },
    HeroKit {
        name: "Муцуми Ёдзакура",
        equipment: "Складной веер",
        skill: "Защита семьи",
        effect: "Восстанавливает обоим по 26 здоровья и оглушает врагов рядом.",
        max_hp: 90.,
        max_stamina: 120.,
        attack: 26.,
        cooldown: 8.,
        run: 6.5,
    },
];
#[derive(Clone, Copy, Serialize, Deserialize)]
pub struct Vitals {
    hp: f32,
    stamina: f32,
    cooldown: f32,
}
impl Vitals {
    fn full(kit: &HeroKit) -> Self {
        Self {
            hp: kit.max_hp,
            stamina: kit.max_stamina,
            cooldown: 0.,
        }
    }
    fn validated(self, kit: &HeroKit) -> Self {
        Self {
            hp: self.hp.clamp(1., kit.max_hp),
            stamina: self.stamina.clamp(0., kit.max_stamina),
            cooldown: self.cooldown.clamp(0., kit.cooldown),
        }
    }
}
pub const POSTS: [(f32, f32); 6] = [
    (-4.3, -13.8),
    (5.7, -12.8),
    (19., 1.2),
    (-18., 3.2),
    (-1.17, 12.32),
    (1.5, 11.2),
];
#[derive(Clone, Copy, Serialize, Deserialize, Default)]
#[serde(default)]
pub struct Progress {
    pub hero: u8,
    pub waypoints: u8,
    pub defeated: u8,
    pub third: bool,
    pub zoom: f32,
    pub facing: f32,
    pub intel: bool,
    pub roof: bool,
    pub sunset: bool,
    // Absent from pre-0.7 saves: existing walks keep their original route.
    pub opening: bool,
    pub met: u8,
}
impl Progress {
    pub fn ambush(&self) -> bool {
        self.opening && self.defeated & ENTRANCE != ENTRANCE
    }
    pub fn partner(&self, p: Position) -> bool {
        self.ambush() && p.z > 9. && p.x.abs() < 8. && !self.roof
    }
    pub fn mission(&self, fallback: String) -> String {
        if self.ambush() {
            return format!(
                "Победите незваных гостей  {} / 2",
                (self.defeated & ENTRANCE).count_ones()
            );
        }
        if self.opening && self.met != 3 {
            return if self.hero == 0 {
                "Поговорите с Муцуми на мосту"
            } else {
                "Поговорите с Тайё на мосту"
            }
            .into();
        }
        fallback
    }
    pub fn guards(&self) -> [Guard; 6] {
        std::array::from_fn(|i| Guard {
            x: POSTS[i].0,
            z: POSTS[i].1,
            hp: if (i < 4 || self.opening) && self.defeated & (1 << i) == 0 {
                100.
            } else {
                0.
            },
            facing: [PI * 0.5, -PI * 0.5, 0., PI, PI, PI][i],
            ..Guard::default()
        })
    }
}
pub struct Patrol {
    pub progress: Progress,
    pub guards: [Guard; 6],
    pub hp: f32,
    pub stamina: f32,
    pub damage: f32,
    pub strike: f32,
    pub burst: f32,
    pub dash: f32,
    pub exhaustion: f32,
    pub cooldown: f32,
    pub climb: f32,
    pub speed: f32,
    pub aim: bool,
    pub target: Option<usize>,
    pub blocking: bool,
    pub guard: f32,
    pub counter: f32,
    parry: f32,
    reserve: Vitals,
    pub message: &'static str,
    pub lifetime: f32,
    pub combo: u8,
    pub count_time: f32,
    time: f32,
    follow_up: u8,
    recovery: [f32; 6],
}
impl Default for Patrol {
    fn default() -> Self {
        let progress = Progress {
            third: true,
            waypoints: 1,
            ..Progress::default()
        };
        Self {
            guards: progress.guards(),
            progress,
            hp: HEROES[0].max_hp,
            stamina: HEROES[0].max_stamina,
            damage: 0.,
            strike: 0.,
            burst: 0.,
            dash: 0.,
            exhaustion: 0.,
            cooldown: 0.,
            climb: 0.,
            speed: 0.,
            aim: false,
            target: None,
            blocking: false,
            guard: 0.,
            counter: 0.,
            parry: 0.,
            reserve: Vitals::full(&HEROES[1]),
            message: "",
            lifetime: 0.,
            combo: 0,
            count_time: 0.,
            time: 0.,
            follow_up: 0,
            recovery: [0.; 6],
        }
    }
}
pub fn on_wall(p: Position) -> bool {
    (9.45..15.72).contains(&p.x) && (-17.6..-15.8).contains(&p.z) && p.yaw.cos() > 0.57
}
pub fn on_roof(p: Position) -> bool {
    (9.35..15.7).contains(&p.x) && (-22.7..-18.25).contains(&p.z)
}
pub fn sight(from: (f32, f32), to: (f32, f32), flags: u32) -> bool {
    let dx = to.0 - from.0;
    let dz = to.1 - from.1;
    let n = (dx.hypot(dz) * 5.).ceil() as i32;
    (1..n).all(|i| unsafe {
        roam_can(
            from.0 + dx * i as f32 / n as f32,
            from.1 + dz * i as f32 / n as f32,
            flags as i32,
        ) != 0
    })
}
impl Patrol {
    pub fn kit(&self) -> &'static HeroKit {
        &HEROES[self.progress.hero as usize]
    }
    pub fn reserve(&self) -> (f32, f32, f32) {
        (self.reserve.hp, self.reserve.stamina, self.reserve.cooldown)
    }
    pub fn vitals(&self) -> [Vitals; 2] {
        let mut team = [self.reserve; 2];
        team[self.progress.hero as usize] = Vitals {
            hp: self.hp,
            stamina: self.stamina,
            cooldown: self.cooldown,
        };
        team
    }
    pub fn restore(&mut self, mut progress: Progress, team: Option<[Vitals; 2]>) {
        progress.hero = progress.hero.min(1);
        progress.third = true;
        let team = team.unwrap_or_else(|| std::array::from_fn(|i| Vitals::full(&HEROES[i])));
        let i = progress.hero as usize;
        let active = team[i].validated(&HEROES[i]);
        *self = Self {
            progress,
            guards: progress.guards(),
            hp: active.hp,
            stamina: active.stamina,
            cooldown: active.cooldown,
            reserve: team[1 - i].validated(&HEROES[1 - i]),
            ..Self::default()
        };
    }
    pub fn switch_hero(&mut self) -> bool {
        // Preserve the world transform, stride and target. An attack already
        // being animated must resolve on its original owner before swapping.
        if self.climb > 0. || self.dash > 0. || self.strike > 0. || self.burst > 0. {
            return false;
        }
        self.progress.hero ^= 1;
        std::mem::swap(&mut self.hp, &mut self.reserve.hp);
        std::mem::swap(&mut self.stamina, &mut self.reserve.stamina);
        std::mem::swap(&mut self.cooldown, &mut self.reserve.cooldown);
        self.combo = 0;
        self.count_time = 0.;
        self.counter = 0.;
        self.parry = 0.;
        self.blocking = false;
        self.guard = 0.;
        self.aim = false;
        self.notify(self.kit().name);
        true
    }
    pub fn toggle_target(&mut self, p: Position, flags: u32) {
        if self.target.take().is_some() || self.progress.roof {
            return;
        }
        let (s, c) = p.yaw.sin_cos();
        self.target = self
            .guards
            .iter()
            .enumerate()
            .filter_map(|(i, g)| {
                let (dx, dz) = (g.x - p.x, g.z - p.z);
                let d = dx.hypot(dz);
                let dot = (dx * s - dz * c) / d.max(0.01);
                (g.hp > 0.
                    && d < 11.
                    && (dot > 0.15 || d < 3.)
                    && sight((p.x, p.z), (g.x, g.z), flags))
                .then_some((i, d - dot * 6.))
            })
            .min_by(|a, b| a.1.total_cmp(&b.1))
            .map(|(i, _)| i);
        if self.target.is_none() {
            self.notify("Нет цели в поле зрения");
        }
    }
    pub fn target_yaw(&mut self, p: Position, flags: u32) -> Option<f32> {
        let g = self.guards[self.target?];
        if self.progress.roof
            || g.hp <= 0.
            || (g.x - p.x).hypot(g.z - p.z) > 13.
            || !sight((p.x, p.z), (g.x, g.z), flags)
        {
            self.target = None;
            return None;
        }
        Some((g.x - p.x).atan2(p.z - g.z))
    }
    pub fn block(&mut self, held: bool, dt: f32) {
        let active = held
            && self.stamina >= 14.
            && self.dash == 0.
            && self.burst == 0.
            && self.strike == 0.
            && !self.progress.roof;
        if active && !self.blocking {
            self.parry = 0.18;
        }
        self.blocking = active;
        let pose = if active { 1. } else { 0. };
        self.guard += (pose - self.guard) * (1. - (-dt * 22.).exp());
    }
    pub fn notify(&mut self, s: &'static str) {
        self.message = s;
        self.lifetime = 2.25;
    }
    pub fn climb_start(&mut self, p: &mut Position) {
        self.climb = 0.001;
        self.target = None;
        self.aim = false;
        self.blocking = false;
        self.guard = 0.;
        self.progress.facing = 0.;
        p.yaw = 0.;
        p.pitch = 0.15;
        p.z = -17.43;
        self.progress.third = true;
        play(67);
    }
    pub fn tick_climb(&mut self, p: &mut Position, dt: f32) {
        self.climb = (self.climb + dt / 1.75).min(1.);
        if self.climb >= 1. {
            self.climb = 0.;
            self.progress.roof = true;
            p.z = -18.63;
            p.pitch = -0.21;
            self.notify("На площадке · возьмите свиток");
            play(69);
        }
    }
    pub fn rise(&self) -> f32 {
        if self.progress.roof {
            4.3
        } else {
            4.3 * self.climb * self.climb * (3. - 2. * self.climb)
        }
    }
    pub fn sneak(&self, p: Position) -> Option<usize> {
        self.guards.iter().position(|g| {
            let x = p.x - g.x;
            let z = p.z - g.z;
            let d = x.hypot(z);
            g.hp > 0.
                && g.alert < 1.
                && d < 2.55
                && g.facing.sin() * x - g.facing.cos() * z < -0.25 * d
                && -p.yaw.sin() * x + p.yaw.cos() * z > 0.4 * d
                && sight((p.x, p.z), (g.x, g.z), 0)
        })
    }
    pub fn defeat(&mut self, i: usize, quiet: bool) {
        if self.target == Some(i) {
            self.target = None;
        }
        self.follow_up &= !(1 << i);
        self.guards[i].hp = 0.;
        self.progress.defeated |= 1 << i;
        self.hp = (self.hp + 12.).min(self.kit().max_hp);
        play(69);
        self.notify(if i >= 4 && !self.progress.ambush() {
            "Аллея свободна · подойдите к красному мосту"
        } else if self.progress.defeated & 15 == 15 && !self.progress.ambush() {
            "Двор под защитой · патруль остановлен"
        } else if quiet {
            "Бесшумное обезвреживание"
        } else {
            "Противник обезврежен"
        });
    }
    pub fn attack(&mut self, p: Position, skill: bool, flags: u32) {
        if self.progress.roof || self.climb > 0. {
            return;
        }
        let kit = self.kit();
        let support = self.progress.hero == 1;
        let shot = self.aim && !support && !skill;
        if skill {
            if self.cooldown > 0. {
                return;
            }
            self.cooldown = kit.cooldown;
            self.burst = 0.54;
            if support {
                self.hp = (self.hp + 26.).min(kit.max_hp);
                self.reserve.hp = (self.reserve.hp + 26.).min(HEROES[0].max_hp);
                self.notify("Защита семьи · здоровье отряда восстановлено");
            }
            play(81);
        } else {
            if self.strike > 0. {
                return;
            }
            self.strike = 0.34;
            play(if shot { 81 } else { 79 });
        }
        self.progress.facing = p.yaw;
        let mut shot_target = None;
        if shot {
            // Test the centre of the over-shoulder sight, not a cone originating
            // at the hero's feet. The first unobstructed guard absorbs the shot.
            let (s, c) = p.yaw.sin_cos();
            shot_target = self
                .guards
                .iter()
                .enumerate()
                .filter_map(|(i, g)| {
                    let (x, z) = (g.x - p.x, g.z - p.z);
                    let depth = x * s - z * c;
                    let side = x * c + z * s - 0.407;
                    let height = 1.12 + depth * (p.pitch - 0.106).tan();
                    (g.hp > 0.
                        && (0.0..13.).contains(&depth)
                        && side.abs() < 0.54
                        && (-0.15..2.05).contains(&height)
                        && sight((p.x, p.z), (g.x, g.z), flags))
                    .then_some((i, depth))
                })
                .min_by(|a, b| a.1.total_cmp(&b.1))
                .map(|(i, _)| i);
        }
        for i in 0..self.guards.len() {
            let g = self.guards[i];
            if g.hp <= 0. {
                continue;
            }
            let dx = g.x - p.x;
            let dz = g.z - p.z;
            let d = dx.hypot(dz);
            let dot = dx * p.yaw.sin() - dz * p.yaw.cos();
            if (if shot {
                shot_target == Some(i)
            } else if skill {
                d < 5.6
            } else {
                d < 2.95 && (dot > d * 0.14 || d < 0.85)
            }) && sight((p.x, p.z), (g.x, g.z), flags)
            {
                self.combo = if self.count_time > 0. {
                    self.combo.saturating_add(1)
                } else {
                    1
                };
                self.count_time = 1.7;
                let strength = if skill {
                    let joint = self.progress.partner(p);
                    if joint {
                        self.follow_up |= 1 << i;
                    }
                    match (support, joint) {
                        (true, _) => 26.,
                        (false, true) => 45.,
                        (false, false) => 65.,
                    }
                } else if shot {
                    28.
                } else if self.counter > 0. {
                    self.counter = 0.;
                    kit.attack * 2.
                } else if self.combo % 3 == 0 {
                    kit.attack + 16.
                } else {
                    kit.attack
                };
                self.guards[i].hp -= strength;
                self.guards[i].hit = if support && skill { 1.25 } else { 0.25 };
                self.guards[i].wind = 0.;
                self.guards[i].alert = 1.;
                self.recovery[i] = if support && skill { 1.4 } else { 0.42 };
                play(80);
                if self.guards[i].hp <= 0. {
                    self.defeat(i, false);
                }
            }
        }
    }
    pub fn tick(&mut self, p: Position, dt: f32, low: bool, running: bool, flags: u32) {
        self.time += dt;
        for v in [
            &mut self.strike,
            &mut self.cooldown,
            &mut self.burst,
            &mut self.damage,
            &mut self.dash,
            &mut self.exhaustion,
            &mut self.lifetime,
            &mut self.count_time,
            &mut self.reserve.cooldown,
            &mut self.counter,
        ] {
            *v = (*v - dt).max(0.);
        }
        // The partner finishes the pulse on the second beat. Never acquire
        // extra targets or hit a patrolman already downed by a melee strike.
        if self.follow_up != 0 && self.burst <= 0.32 {
            let targets = std::mem::take(&mut self.follow_up);
            for i in 0..self.guards.len() {
                if targets & (1 << i) == 0 {
                    continue;
                }
                let g = &mut self.guards[i];
                g.hp -= if self.progress.hero == 0 { 20. } else { 39. };
                g.wind = 0.;
                g.hit = g.hit.max(0.21);
                if g.hp <= 0. {
                    self.defeat(i, false);
                }
            }
            play(80);
        }
        let other = &HEROES[(self.progress.hero ^ 1) as usize];
        self.reserve.stamina = (self.reserve.stamina + dt * 14.).min(other.max_stamina);
        if running && !low && self.speed > 0.2 {
            self.stamina = (self.stamina - dt * 13.).max(0.);
            self.exhaustion = 0.68;
        } else if self.exhaustion == 0. && !self.blocking {
            self.stamina = (self.stamina + dt * 22.).min(self.kit().max_stamina);
        }
        for (i, g) in self.guards.iter_mut().enumerate() {
            if g.hp <= 0. {
                continue;
            }
            self.recovery[i] = (self.recovery[i] - dt).max(0.);
            g.hit = (g.hit - dt).max(0.);
            // Ordinary impact flinches last no more than 250 ms. A longer
            // hit stun (parry or fan skill) also interrupts pursuit.
            if g.hit > 0.25 {
                g.wind = 0.;
                g.moving = 0.;
                continue;
            }
            let (hx, hz) = POSTS[i];
            let (dx, dz) = (p.x - g.x, p.z - g.z);
            let d = dx.hypot(dz).max(0.001);
            let dot = (dx * g.facing.sin() - dz * g.facing.cos()) / d;
            let visible = !self.progress.roof
                && self.climb == 0.
                && d < 10.
                && sight((g.x, g.z), (p.x, p.z), flags);
            let heard = d < if low {
                0.48
            } else if running {
                6.
            } else {
                2.8
            };
            let range = if low {
                4.4
            } else if i >= 4 {
                7.2
            } else {
                9.
            };
            let sees = visible && ((dot > 0.42 && d < range) || heard);
            if g.alert < 1. {
                g.alert = if sees {
                    (g.alert + dt * if low { 1.25 } else { 2.7 }).min(1.)
                } else {
                    (g.alert - dt * 0.85).max(0.)
                };
            } else if !visible || (hx - p.x).hypot(hz - p.z) > 12.5 {
                g.alert = 0.;
                g.wind = 0.;
            }
            let chase = g.alert >= 1.;
            let (tx, tz) = if chase {
                (p.x, p.z)
            } else {
                let u = (self.time * 0.57 + i as f32 * PI).sin() * 2.3;
                if i >= 4 {
                    (hx + u * 0.29, hz)
                } else if i < 2 {
                    (hx + u, hz)
                } else {
                    (hx, hz - u)
                }
            };
            let rx = tx - g.x;
            let rz = tz - g.z;
            let len = rx.hypot(rz).max(0.001);
            if i >= 4 && !chase {
                g.facing = PI;
            } else if chase || len > 0.075 {
                g.facing = rx.atan2(-rz);
            }
            let previous = (g.x, g.z);
            if g.wind > 0. {
                g.wind = (g.wind - dt).max(0.);
                if g.wind == 0. {
                    self.recovery[i] = 1.25;
                    if d < 2.25 && self.dash == 0. && self.damage == 0. && visible {
                        let (s, c) = self.progress.facing.sin_cos();
                        if self.blocking && self.stamina >= 14. && (dz * c - dx * s) > d * 0.23 {
                            if self.parry > 0. {
                                self.counter = 1.2;
                                self.recovery[i] = 1.5;
                                g.hit = 0.8;
                            } else {
                                self.stamina -= 14.;
                                self.exhaustion = 0.55;
                            }
                        } else {
                            self.hp = (self.hp - 16.).max(0.);
                            self.damage = 0.52;
                        }
                        play(80);
                    }
                }
            } else if chase && d < 1.75 && self.recovery[i] == 0. {
                g.wind = 0.54;
            } else if (!chase || d > 1.42) && g.hit == 0. {
                let step = (dt * if chase { 2.74 } else { 1.25 }).min(len) / len;
                let (x, z) = (g.x + step * rx, g.z + step * rz);
                unsafe {
                    if roam_can(x, g.z, flags as i32) != 0 {
                        g.x = x;
                    }
                    if roam_can(g.x, z, flags as i32) != 0 {
                        g.z = z;
                    }
                }
            }
            let travel = (g.x - previous.0).hypot(g.z - previous.1);
            g.stride = (g.stride + travel * 4.62).rem_euclid(2. * PI);
            let gait = if travel < 0.0001 {
                0.
            } else if chase {
                1.
            } else {
                0.47
            };
            g.moving += (gait - g.moving) * (dt * 12.).min(1.);
        }
        self.parry = (self.parry - dt).max(0.);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn party_survives_switch_and_reload_in_either_order() {
        let mut party = Patrol::default();
        party.hp = 37.;
        party.stamina = 21.;
        party.cooldown = 2.5;
        assert!(party.switch_hero());
        assert_eq!(party.hp, 90.);
        party.hp = 71.;
        party.stamina = 118.;
        party.cooldown = 7.;

        let bytes = serde_json::to_vec(&(party.progress, party.vitals())).unwrap();
        let (progress, state) = serde_json::from_slice(&bytes).unwrap();
        let mut restored = Patrol::default();
        restored.restore(progress, Some(state));
        assert_eq!(restored.progress.hero, 1);
        assert_eq!(restored.hp, 71.);
        assert_eq!(restored.reserve(), (37., 21., 2.5));
        assert!(restored.switch_hero());
        assert_eq!(restored.hp, 37.);
        assert_eq!(restored.reserve(), (71., 118., 7.));
    }

    #[test]
    fn old_first_person_save_retains_the_quest_and_gets_a_party() {
        let progress = serde_json::from_str(r#"{"third":false,"met":1,"defeated":5}"#).unwrap();
        let mut party = Patrol::default();
        party.restore(progress, None);
        assert!(party.progress.third);
        assert_eq!((party.progress.hero, party.progress.met), (0, 1));
        assert_eq!(party.guards[0].hp, 0.);
        assert_eq!(party.guards[2].hp, 0.);
        assert_eq!(party.reserve(), (90., 120., 0.));
    }
}
