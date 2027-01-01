use super::*;
use std::f32::consts::{FRAC_PI_2, PI, TAU};

#[derive(Default)]
pub(super) struct Inspection {
    pub(super) angle: f32,
    pub(super) zoom: f32,
    drag: Option<f32>,
    pub(super) pair: bool,
}

const POSES: [(&str, f32, f32); 4] = [
    ("Спереди", 0., 0.),
    ("Сбоку", FRAC_PI_2, 0.),
    ("Сзади", PI, 0.),
    ("Лицо", 0., 1.),
];

impl App {
    pub(super) fn inspection_input(&mut self, a: &Input, dt: f32, inspect: bool, switch: bool) {
        let pair = self.inspection.as_ref().unwrap().pair;
        if a.back || inspect || (!pair && a.click && a.at(48., 704., 230., 50.)) {
            self.inspection = None;
            self.walk.cursor(!self.silent && self.focus);
            play(3);
            return;
        }
        if a.k == 80 || (!pair && a.click && a.at(48., 452., 230., 42.)) {
            self.inspection = Some(if pair {
                Inspection::default()
            } else {
                Inspection::pair()
            });
            play(1);
            return;
        }
        if pair && a.k == 82 {
            self.inspection = Some(Inspection::pair());
            return;
        }
        if pair && switch {
            self.inspection = Some(Inspection::default());
            return;
        }
        if !pair && (switch || (a.click && a.at(1060., 704., 332., 50.))) {
            if self.walk.switch_hero() {
                self.save_walk();
                play(2);
            }
            return;
        }
        let dead = self.v("dead") as f32 / 100.;
        let stick = |axis| {
            let v = unsafe { pad_axis(axis) };
            v.signum() * (v.abs() - dead).max(0.) / (1. - dead)
        };
        let view = self.inspection.as_mut().unwrap();
        if a.click {
            for (i, (_, angle, zoom)) in POSES.iter().enumerate().filter(|_| !pair) {
                if a.at(48., 218. + i as f32 * 60., 230., 48.) {
                    view.angle = *angle;
                    view.zoom = *zoom;
                    view.drag = None;
                    play(1);
                    return;
                }
            }
            if pair || a.at(280., 0., 770., 810.) {
                view.drag = Some(a.x);
            }
        }
        if unsafe { IsMouseButtonDown(0) } {
            if let Some(prev) = &mut view.drag {
                view.angle += (a.x - *prev) * 0.009;
                *prev = a.x;
            }
        } else {
            view.drag = None;
        }
        let keys = |positive, negative| unsafe {
            (IsKeyDown(positive) as i32 - IsKeyDown(negative) as i32) as f32
        };
        view.angle = (view.angle + dt * 2.4 * (keys(262, 263) + stick(2))).rem_euclid(TAU);
        view.zoom =
            (view.zoom + a.wheel as f32 * 0.115 + dt * (keys(265, 264) - stick(3))).clamp(0., 1.);
    }
}
impl Inspection {
    pub(super) fn pair() -> Self {
        Self {
            pair: true,
            zoom: 1.,
            ..Self::default()
        }
    }
    pub(super) fn render(&self, walk: &crate::roam::Walk) {
        if self.pair {
            crate::roam::camera([1., -1.005, 0., 0., 1.555], walk.story.flags, 0., 3);
            crate::action::View {
                angle: self.angle,
                zoom: self.zoom,
                ..Default::default()
            }
            .push();
            return;
        }
        crate::roam::camera([0., 0., 0., 0., 1.555], walk.story.flags, 1., 0);
        crate::action::View {
            hero: walk.patrol.progress.hero as f32,
            inspect: 1.,
            angle: self.angle,
            zoom: self.zoom,
            ..Default::default()
        }
        .push();
    }
    pub(super) fn draw(&self, app: &App, a: &Input) -> bool {
        if self.pair {
            return false;
        }
        let p = &app.walk.patrol;
        let kit = p.kit();
        let mut hand = false;
        let gold = 0xe7ceffff;
        gradient(-200., -200., 665., 1210., 0x0b0932ff, 0x0b093200, false);
        gradient(965., -200., 650., 1210., 0x0b093200, 0x0b0932ff, false);
        txt("ОТРЯД   /   ОСМОТР", 48., 65., 17., 260., gold, 1);
        crate::roam_hud::party_portrait(p.progress.hero, 82., 122., 65.);
        txt(kit.name, 132., 121., 25., 247., WHITE, 1);
        rect(48., 167., 293., 1., 0xc3b7ff64);
        txt("Внешность", 48., 184., 21., 260., WHITE, 1);
        for (i, (label, angle, zoom)) in POSES.iter().enumerate() {
            let y = 218. + i as f32 * 60.;
            let hover = a.at(48., y, 230., 48.);
            hand |= hover;
            let selected = (self.angle - angle).cos() > 0.999 && (self.zoom - zoom).abs() < 0.01;
            let accent = if selected {
                0x5753a5f0
            } else if hover {
                0x3b3b89e7
            } else {
                0x231e58c9
            };
            blockr(48., y, 230., 48., 6., accent);
            if selected {
                rect(48., y + 6., 3., 36., 0xbbbaffff);
            }
            txt(label, 69., y + 24., 18., 170., WHITE, 1);
            if i != 3 {
                let degrees = format!("{:.0}°", angle.to_degrees());
                txt(&degrees, 258., y + 24., 15., 58., 0xd0ceffff, 5);
            }
        }
        let both = a.at(48., 452., 230., 42.);
        hand |= both;
        blockr(
            48.,
            452.,
            230.,
            42.,
            6.,
            if both { 0x5753a5f0 } else { 0x231e58c9 },
        );
        txt("P    Вдвоём", 69., 473., 18., 180., gold, 1);
        txt(
            &format!("Поворот   {:.0}°", self.angle.to_degrees().rem_euclid(360.)),
            48.,
            513.,
            18.,
            240.,
            WHITE,
            1,
        );
        txt(
            &format!("Приближение   {:.0} %", self.zoom * 100.),
            48.,
            542.,
            18.,
            240.,
            WHITE,
            1,
        );
        rect(48., 565., 230., 3., 0xffffff45);
        rect(48., 565., 230. * self.zoom, 3., PINK);
        txt(
            if app.pad {
                "Правый стик  ·  поворот и зум"
            } else {
                "ЛКМ  ·  вращать модель"
            },
            48.,
            607.,
            17.,
            309.,
            WHITE,
            1,
        );
        txt(
            if app.pad {
                "Вверх / вниз  ·  масштаб"
            } else {
                "Колесо  ·  приблизить"
            },
            48.,
            638.,
            17.,
            280.,
            SUB,
            1,
        );
        blockr(1060., 62., 332., 577., 13., 0x151247d6);
        rect(1085., 62., 282., 2., 0xaca3ed88);
        for (y, s) in [
            (101., "ЭКИПИРОВКА"),
            (225., "ХАРАКТЕРИСТИКИ"),
            (431., "НАВЫК"),
        ] {
            txt(s, 1085., y, 15., 275., gold, 1);
        }
        txt(kit.equipment, 1085., 147., 25., 280., WHITE, 1);
        for y in [186., 389.] {
            rect(1085., y, 282., 1., 0xffffff33);
        }
        for (i, (s, value)) in [
            ("Здоровье", format!("{:.0} / {:.0}", p.hp, kit.max_hp)),
            (
                "Выносливость",
                format!("{:.0} / {:.0}", p.stamina, kit.max_stamina),
            ),
            ("Атака", format!("{:.0}", kit.attack)),
        ]
        .into_iter()
        .enumerate()
        {
            let y = 269. + i as f32 * 39.;
            txt(s, 1085., y, 17., 161., SUB, 1);
            txt(&value, 1367., y, 18., 115., WHITE, 5);
        }
        txt(kit.skill, 1085., 474., 23., 282., WHITE, 1);
        let mut line = String::new();
        let mut y = 515.;
        for word in kit.effect.split_whitespace() {
            if line.chars().count() + word.chars().count() > 26 {
                txt(line.trim(), 1085., y, 17., 282., SUB, 0);
                line.clear();
                y += 23.;
            }
            line.push_str(word);
            line.push(' ');
        }
        txt(line.trim(), 1085., y, 17., 282., SUB, 0);
        txt(
            &format!("Перезарядка   {:.0} с", kit.cooldown),
            1085.,
            606.,
            16.,
            282.,
            PINK,
            1,
        );
        let back = a.at(48., 704., 230., 50.);
        let switch = a.at(1060., 704., 332., 50.);
        btn(
            48.,
            704.,
            230.,
            50.,
            if app.pad {
                "B   К игре"
            } else {
                "Esc   К игре"
            },
            back,
            false,
        );
        btn(
            1060.,
            704.,
            332.,
            50.,
            &format!("{}   Сменить героя", app.cfg.key(25, app.pad)),
            switch,
            false,
        );
        hand || back || switch
    }
}
