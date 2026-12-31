use crate::{
    captions::{self, CUT, DURATION, PREVIEW},
    ffi::*,
    settings::*,
};
use std::{ffi::CString, fs};
const WHITE: u32 = 0xfffaffff;
const SUB: u32 = 0xc6c4deff;
const PINK: u32 = 0xff9bbfff;
const LIGHT: u32 = 0xffd9e6ff;
const INK: u32 = 0x1d1532ff;
const LINE: u32 = 0xc9c2f02c;
const SOFT: u32 = 0x241e40d9;
const SAY: [&str; 17] = [
    "Добро пожаловать. Выберите пункт меню.",
    "Новая игра",
    "Настройки",
    "Назначение клавиш",
    "Галерея",
    "Выйти из игры?",
    "Экран",
    "Графика",
    "Производительность",
    "Звук и озвучка",
    "Управление",
    "Геймпад",
    "Доступность",
    "Настройки сохранены",
    "Проверка связи. Если вы меня слышите, всё настроено правильно.",
    "Проверка производительности",
    "Продолжить",
];
const NAMES: [&str; 6] = [
    "Главное меню",
    "Особняк Ёдзакура",
    "Карта мира",
    "На крыше",
    "Семейный альбом",
    "Досье",
];
const SHOW: usize = 9;
#[derive(Clone, Copy, PartialEq, Debug)]
enum Page {
    Title,
    Home,
    Prefs,
    Gallery,
    Preview,
    Loading,
    Garden,
    Bench,
    Report,
}
use Page::*;
#[derive(Clone, Copy, PartialEq, Debug)]
enum Dialog {
    Quit,
    Reset,
    Discard,
    Confirm,
    Capture,
}
use Dialog::*;
#[derive(Default)]
struct Input {
    x: f32,
    y: f32,
    moved: bool,
    click: bool,
    back: bool,
    accept: bool,
    d: i32,
    h: i32,
    tab: i32,
    apply: bool,
    reset: bool,
    wheel: i32,
    k: i32,
    p: i32,
}
impl Input {
    fn at(&self, x: f32, y: f32, w: f32, h: f32) -> bool {
        self.x >= x && self.x < x + w && self.y >= y && self.y < y + h
    }
}
struct App {
    page: Page,
    from: Page,
    enter: f32,
    tab: usize,
    row: usize,
    first: usize,
    choice: usize,
    art: usize,
    dialog: Option<Dialog>,
    yes: bool,
    expires: f32,
    all: Vec<Vec<Row>>,
    saved: Config,
    cfg: Config,
    loaded: bool,
    ready: bool,
    quit: bool,
    silent: bool,
    hand: bool,
    drag: bool,
    pad: bool,
    m: (f32, f32),
    pan: (f32, f32),
    axis: i32,
    repeat: f32,
    toast: String,
    until: f32,
    caption: usize,
    capend: f32,
    speak_at: f32,
    cue: Option<usize>,
    feedback_at: f32,
    fade: f32,
    prev: f32,
    focus: bool,
    frames: Vec<f32>,
    lastframe: f32,
    gpu: String,
    driver: String,
    hud: bool,
    bench: bool,
}
fn alpha(c: u32, v: f32) -> u32 {
    (c & 0xffffff00) | ((c & 255) as f32 * v.clamp(0., 1.)) as u32
}
fn wrap(n: usize, dir: i32, count: usize) -> usize {
    (n as i32 + dir).rem_euclid(count as i32) as usize
}
fn backdrop_dim(c: u32) {
    rect(-3600., -2200., 8640., 5230., c)
}
fn blockr(x: f32, y: f32, w: f32, h: f32, r: f32, c: u32) {
    unsafe { block(x, y, w, h, r, c) }
}
fn glow_icon(i: i32, x: f32, y: f32, w: f32, h: f32, c: u32) {
    unsafe { sprite(i, x, y, w, h, 0., c) }
}
fn gradient(x: f32, y: f32, w: f32, h: f32, a: u32, b: u32, v: bool) {
    unsafe { grad(x, y, w, h, a, b, v as i32) }
}
fn hint(x: f32, y: f32, k: &str, t: &str) {
    let w = (k.chars().count() as f32 * 8.3 + 20.).max(32.);
    blockr(x, y - 14., w, 28., 5., 0xded5ff2a);
    txt(k, x + w / 2., y, 14., w - 7., WHITE, 3);
    txt(t, x + w + 10., y, 15., 171., SUB, 1)
}
fn btn(x: f32, y: f32, w: f32, h: f32, title: &str, hover: bool, active: bool) {
    let color = if active {
        if hover {
            LIGHT
        } else {
            PINK
        }
    } else if hover {
        0x51436bff
    } else {
        0x393350ff
    };
    blockr(x, y, w, h, 7., color);
    txt(
        title,
        x + w / 2.,
        y + h / 2.,
        17.,
        w - 20.,
        if active { INK } else { WHITE },
        3,
    )
}
fn arrow(x: f32, y: f32, left: bool, over: bool) {
    if over {
        blockr(x - 19., y - 18., 38., 36., 6., 0xffffff24)
    }
    icon(
        if left { 11 } else { 12 },
        x,
        y,
        20.,
        if over { WHITE } else { PINK },
    )
}
impl App {
    fn new(test: bool) -> Self {
        let all = catalogue();
        let renderer = gpu();
        let name = renderer.to_ascii_lowercase();
        let software = [
            "llvmpipe",
            "softpipe",
            "swrast",
            "software renderer",
            "swiftshader",
        ]
        .iter()
        .any(|s| name.contains(s));
        let mut cfg = if test {
            Config::defaults(&all)
        } else {
            Config::read(&all, software)
        };
        let mut notice = String::new();
        unsafe {
            if test {
                cfg.set("mode", 0);
                for n in 0..ds_count() {
                    if ds_width(n) == 1280 && ds_height(n) == 720 {
                        cfg.set("res", n);
                        cfg.remember();
                        break;
                    }
                }
            }
            if ds_apply(cfg.v("mode"), cfg.v("res")) == 0 {
                cfg.safe_window();
                notice = "Выбран безопасный оконный режим".into()
            }
            if !test && mix_open(cfg.v("device")) == 0 {
                cfg.set("device", 0);
                if mix_open(0) == 0 {
                    notice = "Нет доступного аудиовыхода".into()
                }
            }
            cfg.audio(!test, false);
            if !test {
                mix_play(0);
                mix_play(BREEZE)
            }
            ds_sync(if test { 0 } else { cfg.v("sync") });
            SetTargetFPS(if test { 0 } else { FPS[cfg.v("cap") as usize] });
        }
        let loaded = !test && has_resume();
        let mut app = Self {
            page: Title,
            from: Home,
            enter: now(),
            tab: 0,
            row: 0,
            first: 0,
            choice: 0,
            art: 0,
            dialog: None,
            yes: false,
            expires: 0.,
            all,
            saved: cfg.clone(),
            cfg,
            loaded,
            ready: false,
            quit: false,
            silent: test,
            hand: false,
            drag: false,
            pad: false,
            m: (-100., -100.),
            pan: (0., 0.),
            axis: 0,
            repeat: 0.,
            toast: notice,
            until: now() + 3.,
            caption: 0,
            capend: 0.,
            speak_at: 0.,
            cue: None,
            feedback_at: 0.,
            fade: 0.,
            prev: now(),
            focus: true,
            frames: vec![],
            lastframe: 0.,
            gpu: if software {
                format!("Рендеринг на процессоре · {renderer}")
            } else {
                renderer
            },
            driver: driver(),
            hud: true,
            bench: false,
        };
        if app.v("intro") == 0 {
            app.go(Home)
        }
        app
    }
    fn v(&self, k: &str) -> i32 {
        self.cfg.v(k)
    }
    fn go(&mut self, p: Page) {
        if self.page == Preview {
            unsafe { mix_stop_effect(CHIME) }
        }
        self.page = p;
        self.enter = now();
        self.fade = if self.v("motion") == 1 { 0.24 } else { 0. };
        self.dialog = None;
        self.drag = false;
        self.capend = 0.;
        self.speak_at = 0.;
        self.cue = None;
        if p == Home {
            self.say(0, false)
        } else {
            unsafe { mix_stop_voice() }
        }
    }
    fn say(&mut self, id: usize, force: bool) {
        self.caption = id;
        self.capend = now()
            + match id {
                0 => 3.,
                14 => 4.2,
                _ => 1.7,
            };
        self.speak_at = if self.v("narrate") != 0 || force {
            now() + if force { 0.01 } else { 0.21 }
        } else {
            0.
        };
    }
    fn note(&mut self, s: &str) {
        self.toast = s.into();
        self.until = now() + 2.6
    }
    fn open(&mut self, d: Dialog) {
        self.dialog = Some(d);
        self.yes = false;
        self.drag = false;
        self.expires = now() + 15.;
        play(2)
    }
    fn prefs(&mut self, tab: usize, from: Page) {
        self.from = from;
        self.go(Prefs);
        self.switch(tab);
    }
    fn switch(&mut self, i: usize) {
        self.tab = i;
        self.row = 0;
        self.first = 0;
        self.drag = false;
        self.say(i + 6, false)
    }
    fn change(&mut self, r: &Row, d: i32) {
        if r.choices == UNAV {
            play(6);
            self.note("Технология недоступна в этой версии");
            return;
        }
        if r.bind() {
            self.open(Capture);
            return;
        }
        if r.action() {
            match r.k.as_str() {
                "sample" => self.say(14, true),
                "preview" => {
                    self.until = 0.;
                    self.go(Preview);
                }
                "bench" => self.launch(true),
                _ => (),
            }
            return;
        }
        if r.k == "monitor" {
            let next = (self.v("monitor") + d).rem_euclid(unsafe { ds_monitor_count() });
            if next != self.v("monitor") && !self.cfg.select_display(next, [0; 3]) {
                self.note("Монитор недоступен");
                return;
            }
        } else {
            self.cfg.adjust(r, d);
        }
        if self.tab == 1 && r.k != "preset" {
            self.cfg.set("preset", 4)
        }
        if r.k == "voice" || r.k == "narrate" && self.v("narrate") == 1 {
            self.say(14, true)
        }
        if r.k == "narrate" && self.v("narrate") == 0 {
            unsafe { mix_stop_voice() }
            self.speak_at = 0.
        }
        if matches!(r.k.as_str(), "subsize" | "subs" | "subbg" | "subcolor") {
            self.say(0, false)
        }
        if r.slider() && self.tab == 3 {
            self.audio_feedback(&r.k, false);
        } else {
            play(1)
        }
    }
    fn update_mix(&self) {
        let ambient = matches!(self.page, Garden | Preview)
            || self.page == Prefs && self.tab == 3 && self.all[self.tab][self.row].k == "ambience";
        self.cfg.audio(self.focus, ambient);
    }
    fn audio_feedback(&mut self, key: &str, dragging: bool) {
        self.update_mix();
        if dragging && now() < self.feedback_at {
            return;
        }
        self.feedback_at = now() + 0.22;
        match key {
            "interaction" => play(2),
            "fx" => play(4),
            "master" | "ui" => play(1),
            _ => (),
        }
    }
    fn restore(&mut self) -> bool {
        let restored = self
            .saved
            .select_display(self.saved.v("monitor"), self.saved.display)
            && unsafe { ds_apply(self.saved.v("mode"), self.saved.v("res")) != 0 };
        if !restored {
            self.saved.safe_window();
        }
        unsafe {
            ds_sync(self.saved.v("sync"));
            if !self.silent {
                mix_open(self.saved.v("device"));
            }
        }
        for k in ["monitor", "mode", "res", "device"] {
            self.cfg.set(k, self.saved.v(k))
        }
        self.cfg.remember();
        restored
    }
    fn commit(&mut self) {
        self.dialog = None;
        if write("settings.json", &self.cfg).is_err() {
            self.restore();
            self.note("Не удалось записать настройки");
            play(6);
            return;
        }
        self.saved = self.cfg.clone();
        unsafe { ds_sync(self.v("sync")) }
        play(4);
        self.say(13, false);
        self.note("Настройки сохранены")
    }
    fn apply(&mut self) {
        let m = self.v("mode");
        let r = self.v("res");
        let screen = self.saved.v("mode") != m
            || self.saved.display != self.cfg.display
            || self.saved.v("monitor") != self.v("monitor");
        unsafe {
            if screen && ds_apply(m, r) == 0 {
                self.note("Режим экрана недоступен");
                play(6);
                return;
            }
            if !self.silent
                && self.v("device") != self.saved.v("device")
                && mix_open(self.v("device")) == 0
            {
                self.restore();
                play(6);
                self.note("Не удалось открыть аудиовыход");
                return;
            }
        }
        if screen {
            self.open(Confirm)
        } else {
            self.commit()
        }
    }
    fn launch(&mut self, b: bool) {
        self.bench = b;
        self.ready = false;
        self.go(Loading);
        self.frames.clear();
        play(5);
        if b {
            self.say(15, false)
        }
    }
    fn endbench(&mut self, p: Page) {
        unsafe { ds_sync(self.saved.v("sync")) }
        self.go(p)
    }
    fn input(&mut self) -> Input {
        unsafe {
            let mut a = Input::default();
            ui_size(&mut a.x, &mut a.y);
            a.moved = (a.x - self.m.0).abs() + (a.y - self.m.1).abs() > 0.4;
            self.m = (a.x, a.y);
            a.k = ui_button();
            a.p = pad_button();
            a.click = hit(500);
            let wheel = GetMouseWheelMove();
            if wheel != 0. {
                a.wheel = wheel.signum() as i32
            }
            let s = &self.saved;
            a.accept = s.press(0);
            a.back = hit(256) || s.press(1) || hit(501);
            a.apply = s.press(6);
            a.reset = s.press(7);
            a.d = s.press(3) as i32 - s.press(2) as i32;
            a.h = s.press(5) as i32 - s.press(4) as i32;
            a.tab = (s.press(9) || hit(258)) as i32 - s.press(8) as i32;
            let x = pad_axis(0);
            let y = pad_axis(1);
            let dead = self.v("dead") as f32 / 100.;
            let axis = if x.abs().max(y.abs()) < dead {
                0
            } else if x.abs() > y.abs() {
                if x > 0. {
                    1
                } else {
                    -1
                }
            } else if y > 0. {
                2
            } else {
                -2
            };
            if axis != 0 && (axis != self.axis || now() > self.repeat) {
                if axis.abs() == 2 {
                    a.d = axis / 2
                } else {
                    a.h = axis
                }
                self.repeat = now()
                    + if axis == self.axis {
                        0.31 - self.v("stick") as f32 * 0.0023
                    } else {
                        0.39
                    };
            }
            self.axis = axis;
            if a.moved || a.k > 0 {
                self.pad = false
            }
            if a.p > 0 || axis != 0 {
                self.pad = true
            }
            a
        }
    }

    fn dialog_input(&mut self, d: Dialog, a: &Input) {
        if d == Capture {
            if a.k == 256 || a.click && a.at(585., 469., 270., 52.) {
                self.dialog = None;
                play(3);
                return;
            }
            let row = &self.all[self.tab][self.row];
            let p = row.choices == "pad";
            let v = if p { a.p } else { a.k };
            if v > 0 {
                if self.cfg.rebind(&row.k, v) {
                    self.dialog = None;
                    play(2)
                } else {
                    self.note("Эта кнопка зарезервирована");
                    play(6)
                }
            }
            return;
        }
        let timed = d == Confirm && now() >= self.expires;
        if a.h != 0 || a.tab != 0 {
            self.yes = !self.yes;
            play(1)
        }
        let over = a.at(475., 459., 235., 54.) || a.at(730., 459., 235., 54.);
        if over && (a.moved || a.click) {
            self.yes = a.x > 720.
        }
        if timed || a.back || a.accept || a.click && over {
            self.dialog = None;
            if self.yes && !a.back && !timed {
                match d {
                    Quit => self.quit = true,
                    Confirm => self.commit(),
                    Discard => {
                        self.cfg = self.saved.clone();
                        if !self
                            .cfg
                            .select_display(self.saved.v("monitor"), self.saved.display)
                        {
                            self.restore();
                        }
                        self.go(self.from);
                        play(3)
                    }
                    Reset => {
                        for r in &self.all[self.tab] {
                            if !r.action() && r.choices != UNAV {
                                self.cfg.set(&r.k, r.init)
                            }
                        }
                        if self.tab == 0 && !self.cfg.select_display(self.v("monitor"), [0; 3]) {
                            self.cfg.select_display(0, [0; 3]);
                        }
                        self.cfg.remember();
                        play(2)
                    }
                    Capture => (),
                }
            } else {
                if d == Confirm {
                    if self.restore() {
                        self.note("Предыдущий режим восстановлен")
                    } else {
                        self.note("Выбран безопасный оконный режим")
                    }
                }
                play(3)
            }
        }
    }
    fn home_input(&mut self, a: &Input) {
        if a.back {
            self.open(Quit);
            self.say(5, false);
            return;
        }
        if a.click && a.at(1306., 44., 64., 56.) {
            let n = 1 - self.v("narrate");
            self.cfg.set("narrate", n);
            self.saved.set("narrate", n);
            if !self.silent && write("settings.json", &self.saved).is_err() {
                self.note("Не удалось записать настройки")
            }
            if n == 0 {
                self.speak_at = 0.;
                unsafe { mix_stop_voice() }
                self.note("Озвучка выключена")
            } else {
                self.say(0, true);
                self.note("Озвучка включена")
            }
            return;
        }
        let old = self.choice;
        self.choice = wrap(self.choice, a.d - a.wheel, 5);
        let mut click = false;
        for i in 0..5 {
            if a.at(87., 313. + i as f32 * 68., 420., 61.) && (a.moved || a.click) {
                self.choice = i;
                click = a.click
            }
        }
        if old != self.choice {
            play(1);
            self.say(
                if self.choice == 0 && self.loaded {
                    16
                } else {
                    self.choice + 1
                },
                false,
            )
        }
        if click || a.accept {
            play(2);
            match self.choice {
                0 => self.launch(false),
                1 => self.prefs(0, Home),
                2 => {
                    self.prefs(4, Home);
                    self.row = self.all[4].iter().position(Row::bind).unwrap();
                    self.first = self.row;
                    self.say(3, false)
                }
                3 => {
                    self.go(Gallery);
                    self.say(4, false)
                }
                _ => {
                    self.open(Quit);
                    self.say(5, false)
                }
            }
        }
    }
    fn prefs_input(&mut self, a: &Input) {
        if a.back || a.click && a.at(62., 716., 174., 60.) {
            if self.saved != self.cfg {
                self.open(Discard)
            } else {
                self.go(self.from);
                play(3)
            }
            return;
        }
        if a.apply || a.click && a.at(1132., 721., 240., 52.) {
            self.apply();
            return;
        }
        if a.reset || a.click && a.at(857., 721., 253., 52.) {
            self.open(Reset);
            return;
        }
        if a.tab != 0 {
            self.switch(wrap(self.tab, a.tab, TABS.len()));
            play(2);
            return;
        }
        if a.click {
            for i in 0..TABS.len() {
                if a.at(67., 168. + i as f32 * 61., 326., 56.) {
                    self.switch(i);
                    play(2);
                    return;
                }
            }
        }
        let n = self.all[self.tab].len();
        if unsafe { down_mouse() } == 0 {
            self.drag = false
        }
        if !self.drag {
            if a.d != 0 {
                self.row = wrap(self.row, a.d, n);
                play(1)
            }
            if a.wheel != 0 {
                self.first = (self.first as i32 - 3 * a.wheel)
                    .clamp(0, n.saturating_sub(SHOW) as i32) as usize;
                self.row = self
                    .row
                    .clamp(self.first, (self.first + SHOW - 1).min(n - 1))
            }
            if n > SHOW && a.click && a.at(1354., 169., 26., 468.) {
                self.first = (((a.y - 169.) / 468. * n as f32) as usize)
                    .saturating_sub(SHOW / 2)
                    .min(n - SHOW);
                self.row = self.first;
                return;
            }
            if self.row < self.first {
                self.first = self.row
            } else if self.row >= self.first + SHOW {
                self.first = self.row + 1 - SHOW
            }
            if a.moved || a.click || a.wheel != 0 {
                for i in self.first..n.min(self.first + SHOW) {
                    let y = 168. + (i - self.first) as f32 * 52.;
                    if a.at(421., y, 925., 49.) {
                        if self.row != i && a.moved {
                            play(1)
                        }
                        self.row = i;
                        break;
                    }
                }
            }
        }
        let mut r = self.all[self.tab][self.row].clone();
        if r.k == "res" {
            r.hi = unsafe { ds_count() - 1 };
        }
        let y = 168. + (self.row - self.first) as f32 * 52.;
        let line = a.at(421., y, 925., 49.);
        if r.slider() && (self.drag || a.click && line && a.x >= 966. && a.x < 1206.) {
            self.drag = true;
            let fraction = ((a.x - 975.) / 221.).clamp(0., 1.);
            let val =
                r.lo + ((r.hi - r.lo) as f32 * fraction / r.step as f32).round() as i32 * r.step;
            let changed = val != self.v(&r.k);
            self.cfg.set(&r.k, val.clamp(r.lo, r.hi));
            if self.tab == 3 && (changed || a.click) {
                self.audio_feedback(&r.k, !a.click);
            }
            return;
        }
        if line && a.click || a.h != 0 || a.accept {
            let d = if a.h != 0 {
                a.h
            } else if a.click && a.x < 972. && !r.bind() {
                -1
            } else {
                1
            };
            self.change(&r, d);
        }
    }
    fn update(&mut self, a: &Input) {
        let t = now();
        let dt = (t - self.prev).clamp(0., 0.1);
        self.prev = t;
        self.fade = (self.fade - dt).max(0.);
        let focus = unsafe { IsWindowFocused() };
        if self.page == Bench && self.focus && !focus && !self.silent {
            self.endbench(Prefs);
            self.note("Замер прерван: окно не в фокусе")
        }
        self.focus = focus;
        if !self.silent {
            self.update_mix();
            unsafe {
                SetTargetFPS(if self.page == Bench {
                    0
                } else if !focus && self.v("eco") == 1 {
                    15
                } else {
                    FPS[self.saved.v("cap") as usize]
                })
            }
        }
        if self.speak_at > 0. && self.speak_at < t {
            play(7 + self.v("voice") * SAY.len() as i32 + self.caption as i32);
            self.speak_at = 0.
        }
        let mut x = (a.x / 720. - 1.).clamp(-1., 1.)
            * self.v("mouse") as f32
            * 0.02
            * (1 - 2 * self.v("invx")) as f32;
        let mut y = (a.y / 405. - 1.).clamp(-1., 1.)
            * self.v("mouse") as f32
            * 0.02
            * (1 - 2 * self.v("invy")) as f32;
        if self.pad {
            unsafe {
                x = pad_axis(2);
                y = pad_axis(3) * (1 - 2 * self.v("flip")) as f32
            }
        }
        let k = 1. - (-dt * 80. / (1. + self.v("smooth") as f32 * 0.19)).exp();
        self.pan.0 += (x - self.pan.0) * k;
        self.pan.1 += (y - self.pan.1) * k;
        if let Some(d) = self.dialog {
            self.dialog_input(d, a);
            return;
        }
        match self.page {
            Title => {
                if a.back {
                    self.open(Quit)
                } else if a.k > 0 || a.p > 0 {
                    play(2);
                    self.go(Home)
                }
            }
            Home => self.home_input(a),
            Prefs => self.prefs_input(a),
            Preview => {
                let age = t - self.enter;
                if a.back || a.click && a.at(65., 710., 235., 70.) || age >= DURATION {
                    self.go(Prefs);
                    play(3);
                    return;
                }
                if a.accept || a.click && a.at(1080., 710., 295., 70.) {
                    unsafe {
                        mix_stop_voice();
                        mix_stop_effect(CHIME);
                    }
                    self.enter = if age < CUT { t - CUT } else { t };
                    self.cue = None;
                }
                let cue = captions::current(PREVIEW, t - self.enter);
                if self.cue != cue {
                    self.cue = cue;
                    if let Some(i) = cue {
                        play(PREVIEW[i].slot);
                    }
                }
            }
            Gallery => {
                if a.back || a.click && a.at(60., 718., 195., 64.) {
                    self.go(Home);
                    play(3);
                    return;
                }
                let mut step = a.h + a.d + a.tab - a.wheel;
                if a.click {
                    if a.at(54., 342., 110., 126.) {
                        step = -1
                    } else if a.at(1274., 342., 110., 126.) {
                        step = 1
                    }
                }
                if step != 0 {
                    self.art = wrap(self.art, step, 6);
                    self.enter = t;
                    play(1)
                }
            }
            Loading => {
                if a.back {
                    self.go(if self.bench { Prefs } else { Home });
                    play(3);
                    return;
                }
                let age = t - self.enter;
                if age > 0.22 && !self.ready {
                    unsafe { garden_init() };
                    self.ready = true
                }
                if self.ready && age > if self.v("motion") == 1 { 2.35 } else { 0.42 } {
                    if self.bench {
                        self.go(Bench);
                        self.lastframe = now();
                        unsafe { ds_sync(0) }
                    } else {
                        self.hud = true;
                        self.go(Garden);
                        self.loaded = write("resume.json", &"garden-v1").is_ok();
                        if !self.loaded {
                            self.note("Не удалось сохранить точку входа")
                        }
                    }
                }
            }
            Garden => {
                if a.back || self.hud && a.click && a.at(65., 714., 208., 65.) {
                    self.go(Home);
                    play(3)
                } else if a.accept || self.hud && a.click && a.at(1104., 714., 269., 65.) {
                    self.prefs(1, Garden);
                    play(2)
                } else if a.k == 72 || a.p == 13 || a.click {
                    self.hud = !self.hud
                }
            }
            Bench => {
                if a.back {
                    self.endbench(Prefs);
                    return;
                }
                if t - self.enter > 0.65 {
                    self.frames.push((t - self.lastframe).max(0.00001))
                }
                self.lastframe = t;
                if t - self.enter >= 12.65 && !self.frames.is_empty() {
                    self.endbench(Report);
                    play(4)
                }
            }
            Report => {
                if a.back || a.click && a.at(455., 505., 250., 54.) {
                    self.go(Prefs)
                } else if a.accept || a.click && a.at(730., 505., 255., 54.) {
                    self.launch(true)
                }
            }
        }
    }

    fn petals(&self) {
        if self.v("petals") == 0 || self.v("motion") == 0 {
            return;
        }
        let t = now();
        for n in 1..57 {
            let i = n as f32;
            let speed = 0.4 + (i * 13.27).cos().abs() * 0.7;
            let y = (i * 157.29 + t * 35. * speed) % 1060. - 120.;
            let x =
                (i * 628.91 + t * 33. * speed + 45. * (i + t * 0.6).sin()).rem_euclid(2080.) - 320.;
            let a = 8. + 10. * (i * 10.).sin().abs();
            let h = a * (0.26 + 0.47 * (i + t * 1.8).cos().abs());
            unsafe {
                sprite(
                    5,
                    x,
                    y,
                    a,
                    h,
                    i * 82. + t * 66. * speed,
                    alpha(0xffc5d9fa, if x < 500. { 0.28 } else { 0.78 }),
                )
            }
        }
    }
    fn background(&self, id: i32) {
        let t = if self.v("motion") == 1 { 1. } else { 0. };
        unsafe {
            backdrop(
                id,
                1.005 + 0.052 * t,
                (-self.pan.0 * 10. + (now() * 0.17).sin() * 4.) * t,
                -self.pan.1 * 6. * t,
                WHITE,
            )
        }
    }
    fn title(&mut self, a: &Input) {
        self.background(6);
        backdrop_dim(0x14132b44);
        gradient(-3000., -1300., 7440., 1740., 0x0b0a1bff, 0x100d2700, true);
        gradient(-3000., 338., 7440., 505., 0x10092600, 0x100d20ff, true);
        rect(-3000., 843., 7440., 2000., 0x100d20ff);
        self.petals();
        glow_icon(3, 365., 93., 710., 263., WHITE);
        let pulse = if self.v("motion") == 0 {
            1.
        } else {
            0.85 + 0.15 * (now() * 3.2).sin()
        };
        let c = alpha(WHITE, pulse);
        let over = a.at(429., 603., 582., 76.);
        self.hand = over;
        blockr(
            472.,
            611.,
            496.,
            58.,
            29.,
            if over { 0x311f46cf } else { 0x150f2d9f },
        );
        icon(17, 513., 640., 21., PINK);
        spaced("НАЖМИТЕ ЛЮБУЮ КНОПКУ", 731., 640., 18., 392., c, 3, 2.);
        unsafe {
            rhomb(443., 640., 9., PINK);
            rhomb(997., 640., 9., PINK)
        }
        gradient(287., 639., 134., 2., 0xffb3d100, PINK, false);
        gradient(1019., 639., 134., 2., PINK, 0xffb3d100, false);
        spaced(
            "MISSION: YOZAKURA FAMILY    /    PC",
            720.,
            761.,
            12.,
            500.,
            SUB,
            3,
            2.,
        )
    }
    fn home(&mut self, a: &Input) {
        self.background(7);
        rect(-3000., -1800., 3000., 5000., 0x100d23fb);
        gradient(0., -1800., 810., 5000., 0x100d23fb, 0x130d2a00, false);
        gradient(-3000., 535., 7440., 278., 0x100a2300, 0x0b0a1ce9, true);
        rect(-3000., 813., 7440., 1800., 0x0b0a1ce9);
        if self.v("contrast") == 1 {
            backdrop_dim(0x06031459)
        }
        self.petals();
        glow_icon(3, 73., 71., 525., 194., WHITE);
        let n = self.choice;
        let titles = [
            if self.loaded {
                "Продолжить"
            } else {
                "Новая игра"
            },
            "Настройки",
            "Управление",
            "Галерея",
            "Выход",
        ];
        for (i, title) in titles.iter().enumerate() {
            let y = 313. + i as f32 * 68.;
            let active = n == i;
            if a.at(87., y, 420., 61.) {
                self.hand = true
            }
            let x = if active { 100. } else { 89. };
            if active {
                gradient(x, y, 394., 59., 0xffa3baff, 0xffc1d3ff, false);
                unsafe {
                    rhomb(x + 394., y + 29.5, 59., 0xffc1d3ff);
                    rhomb(x - 12., y + 29.5, 10., PINK)
                }
                rect(x - 6., y, 3., 59., PINK);
                icon(12, x + 376., y + 29.5, 23., INK);
            } else {
                gradient(
                    x,
                    y,
                    404.,
                    59.,
                    if self.v("contrast") == 0 {
                        0x211935c8
                    } else {
                        0x130e22fa
                    },
                    0x21193500,
                    false,
                );
                rect(x, y + 2., 2., 55., 0xffced257);
            }
            icon(
                i as i32,
                x + 38.,
                y + 29.5,
                26.,
                if active { INK } else { LIGHT },
            );
            txt(
                title,
                x + 78.,
                y + 29.5,
                23.,
                285.,
                if active { INK } else { WHITE },
                1,
            );
        }
        let over = a.at(1306., 44., 64., 56.);
        self.hand |= over;
        blockr(
            1313.,
            47.,
            52.,
            48.,
            9.,
            if over { 0x45334be9 } else { 0x180f26b6 },
        );
        icon(
            if self.v("narrate") == 1 { 8 } else { 22 },
            1339.,
            71.,
            24.,
            WHITE,
        );
        rect(88., 720., 1268., 1., 0xede1fd5d);
        hint(89., 759., &self.saved.key(0, self.pad), "Выбрать");
        hint(310., 759., &self.saved.key(1, self.pad), "Выход");
        spaced(
            concat!("PC     /     ", env!("CARGO_PKG_VERSION")),
            1352.,
            759.,
            13.,
            200.,
            SUB,
            5,
            1.8,
        );
    }
    fn settings(&mut self, a: &Input) {
        self.background(7);
        backdrop_dim(if self.v("contrast") == 0 {
            0x0d0c21e7
        } else {
            0x090819fa
        });
        gradient(-1500., -1700., 2310., 4000., 0x19112fff, 0x130c2600, false);
        glow_icon(2, 63., 52., 67., 67., WHITE);
        txt("Настройки", 148., 84., 39., 360., WHITE, 1);
        if self.cfg != self.saved {
            unsafe { rhomb(445., 87., 11., PINK) }
            txt("Есть изменения", 462., 86., 16., 237., PINK, 1)
        }
        let hw = unsafe {
            format!(
                "{}   /   {} × {}",
                self.gpu,
                GetRenderWidth(),
                GetRenderHeight()
            )
        };
        txt(&hw, 1366., 72., 16., 650., LIGHT, 5);
        txt(&self.driver, 1366., 100., 14., 650., SUB, 5);
        rect(67., 136., 1302., 1., LINE);
        for (i, (s, icon_id)) in TABS.iter().enumerate() {
            let y = 168. + i as f32 * 61.;
            let over = a.at(67., y, 326., 56.);
            self.hand |= over;
            let sel = i == self.tab;
            let c = if sel {
                INK
            } else if over {
                PINK
            } else {
                WHITE
            };
            if sel {
                blockr(67., y, 326., 55., 6., PINK)
            } else if over {
                blockr(67., y, 326., 55., 6., 0xffffff0f)
            }
            icon(*icon_id, 98., y + 27.5, 23., c);
            txt(s, 124., y + 27.5, 18., 246., c, 1);
        }
        let n = self.all[self.tab].len();
        rect(67., 618., 326., 1., LINE);
        hint(69., 662., &self.saved.key(8, self.pad), "");
        hint(154., 662., &self.saved.key(9, self.pad), "Разделы");
        for idx in self.first..n.min(self.first + SHOW) {
            let r = &self.all[self.tab][idx];
            let y = 168. + (idx - self.first) as f32 * 52.;
            let active = idx == self.row;
            let over = a.at(421., y, 925., 49.);
            self.hand |= over;
            let locked = r.choices == UNAV;
            let bg = if active {
                0x6c3b5ffa
            } else if self.v("contrast") == 1 {
                0x312944ff
            } else {
                0x302947d4
            };
            blockr(421., y, 925., 48., 5., bg);
            if active {
                rect(421., y + 4., 4., 40., PINK)
            }
            let value = self.v(&r.k);
            let c = if locked && !active { 0xb2aac8ff } else { WHITE };
            let mark = self.saved.v(&r.k) != value;
            if mark {
                unsafe { rhomb(436., y + 24., 7., PINK) }
            }
            txt(
                &r.title,
                450.,
                y + 24.,
                18.,
                426.,
                c,
                if active { 1 } else { 0 },
            );
            if locked {
                icon(17, 1121., y + 24., 17., SUB);
                txt("Недоступно", 1305., y + 24., 16., 160., SUB, 5);
            } else if r.bind() {
                let val = r.value(value);
                blockr(1111., y + 6., 201., 36., 5., 0x100c24a8);
                txt(&val, 1211., y + 24., 17., 188., LIGHT, 3);
            } else if r.action() {
                txt("Запустить", 1279., y + 24., 17., 220., PINK, 5);
                icon(0, 1307., y + 24., 18., PINK);
            } else {
                arrow(940., y + 24., true, over && a.x < 972.);
                arrow(1310., y + 24., false, over && a.x > 1280.);
                let v = r.value(value);
                if r.slider() {
                    let part = (value - r.lo) as f32 / (r.hi - r.lo) as f32;
                    let sx = 975.;
                    let y = y + 24.;
                    let k = 221. * part;
                    blockr(sx, y - 2.5, 221., 5., 2.5, 0x100f25da);
                    blockr(sx, y - 2.5, k, 5., 2., PINK);
                    unsafe { rhomb(sx + k, y, 13., WHITE) }
                    txt(&v, 1272., y, 16., 66., LIGHT, 5)
                } else {
                    txt(
                        &v,
                        1125.,
                        y + 24.,
                        17.,
                        310.,
                        if active { LIGHT } else { WHITE },
                        3,
                    )
                }
            }
        }
        if n > SHOW {
            blockr(1360., 169., 5., 462., 2., 0xffffff20);
            let u = 462. / n as f32;
            blockr(
                1360.,
                169. + self.first as f32 * u,
                5.,
                u * SHOW as f32,
                2.,
                PINK,
            );
            self.hand |= a.at(1354., 169., 26., 468.);
        }
        let r = &self.all[self.tab][self.row];
        icon(15, 437., 663., 20., PINK);
        let mut help = r.help.to_string();
        if self.tab == 2 && self.row == 1 {
            let (w, h) = self.cfg.render_size();
            help = format!("Кадр: {w} × {h}.   {help}")
        }
        if self.tab == 5 && unsafe { pad_ready() } == 0 {
            help = format!("Геймпад не подключён.   {help}")
        }
        let mut first = String::new();
        let mut second = String::new();
        for s in help.split_whitespace() {
            let line = if first.chars().count() + s.chars().count() > 86 || !second.is_empty() {
                &mut second
            } else {
                &mut first
            };
            if !line.is_empty() {
                line.push(' ')
            }
            line.push_str(s)
        }
        txt(
            &first,
            458.,
            if second.is_empty() { 663. } else { 653. },
            15.5,
            890.,
            SUB,
            0,
        );
        txt(&second, 458., 675., 15.5, 890., SUB, 0);
        rect(67., 699., 1302., 1., LINE);
        let b = a.at(62., 716., 174., 60.);
        let re = a.at(857., 721., 253., 52.);
        let ap = a.at(1132., 721., 240., 52.);
        self.hand |= b || re || ap;
        icon(11, 81., 747., 23., if b { WHITE } else { PINK });
        txt(
            "Назад",
            105.,
            747.,
            18.,
            120.,
            if b { PINK } else { WHITE },
            1,
        );
        btn(
            857.,
            721.,
            253.,
            52.,
            &format!("{}   Сброс раздела", self.saved.key(7, self.pad)),
            re,
            false,
        );
        btn(
            1132.,
            721.,
            240.,
            52.,
            &format!("{}   Применить", self.saved.key(6, self.pad)),
            ap,
            true,
        );
    }

    fn subtitle(
        &self,
        text: &str,
        speaker: Option<&str>,
        x: f32,
        y: f32,
        max_width: f32,
        scene: bool,
    ) {
        let size = if scene {
            [21., 26., 32., 39.]
        } else {
            [15., 17.5, 20., 23.]
        }[self.v("subsize") as usize];
        let bg = [0, 0x0e0b1f78, 0x0e0b1fe9, 0x0e0b1fff][self.v("subbg") as usize];
        let fg = [WHITE, 0xffed99ff, 0xb2ebffff][self.v("subcolor") as usize];
        let speaker = speaker.filter(|_| self.v("subnames") == 1);
        let mut lines = Vec::new();
        let mut line = String::new();
        let limit = max_width - 44.;
        for word in text.split_whitespace() {
            let before = line.len();
            if before > 0 {
                line.push(' ');
            }
            line.push_str(word);
            if before > 0 && text_width(&line, size) > limit {
                line.truncate(before);
                lines.push(line);
                line = word.to_owned();
            }
        }
        lines.push(line);
        let name_height = if speaker.is_some() { size * 1.08 } else { 0. };
        let spacing = size * 1.24;
        let width = (lines
            .iter()
            .map(|s| text_width(s, size))
            .fold(132., f32::max)
            + 44.)
            .min(max_width);
        let height = spacing * lines.len() as f32 + name_height + if scene { 26. } else { 16. };
        blockr(x - width / 2., y - height / 2., width, height, 8., bg);
        let top = y - (height - if scene { 26. } else { 16. }) / 2.;
        if let Some(name) = speaker {
            txt(
                name,
                x,
                top + name_height * 0.42,
                size * 0.77,
                width - 20.,
                PINK,
                11,
            );
        }
        for (i, line) in lines.iter().enumerate() {
            txt(
                line,
                x,
                top + name_height + (i as f32 + 0.5) * spacing,
                size,
                width - 28.,
                fg,
                11,
            );
        }
    }
    fn preview(&mut self, a: &Input) {
        let t = (now() - self.enter).clamp(0., DURATION);
        let animation = t >= CUT;
        let motion = self.v("motion") == 1;
        let pan = if motion {
            (t - CUT).max(0.) / (DURATION - CUT)
        } else {
            0.
        };
        unsafe {
            backdrop(
                if animation { 8 } else { 6 },
                1.04 + 0.12 * pan,
                -66. * pan,
                20. * pan,
                WHITE,
            )
        };
        if animation {
            unsafe { wind_bell(if motion { t - CUT } else { 0. }) }
            self.petals();
        }
        if motion {
            backdrop_dim(alpha(0x0b081aff, 1. - (t - CUT).abs() / 0.35));
        }
        gradient(-3600., 0., 8640., 245., 0x0d0924ef, 0x0d092400, true);
        gradient(-3600., 465., 8640., 345., 0x0d092400, 0x0d0924fa, true);
        glow_icon(2, 67., 47., 64., 64., WHITE);
        spaced("ТЕСТ ЗВУКА И СУБТИТРОВ", 147., 61., 14., 480., LIGHT, 9, 2.);
        txt(
            if animation {
                "02   /   Анимация"
            } else {
                "01   /   Диалог"
            },
            147.,
            96.,
            27.,
            480.,
            WHITE,
            9,
        );
        let enabled = self.v(if animation { "subscene" } else { "subdialog" }) == 1;
        txt(
            if enabled {
                "Субтитры включены"
            } else {
                "Субтитры выключены"
            },
            1367.,
            82.,
            18.,
            395.,
            if enabled { WHITE } else { LIGHT },
            13,
        );
        if let Some(i) = self.cue {
            let cue = &PREVIEW[i];
            if cue.visible(&self.cfg) {
                self.subtitle(cue.text, cue.speaker, 720., 606., 1180., true);
            }
        }
        let left = a.at(65., 710., 235., 70.);
        let right = a.at(1080., 710., 295., 70.);
        self.hand |= left || right;
        btn(
            68.,
            720.,
            222.,
            49.,
            &format!("{}    Назад", self.saved.key(1, self.pad)),
            left,
            false,
        );
        btn(
            1085.,
            720.,
            284.,
            49.,
            &format!(
                "{}    {}",
                self.saved.key(0, self.pad),
                if animation {
                    "Повторить"
                } else {
                    "К анимации"
                }
            ),
            right,
            true,
        );
        rect(330., 743., 715., 3., 0xffffff54);
        rect(330., 743., 715. * t / DURATION, 3., PINK);
        unsafe { rhomb(330. + 715. * CUT / DURATION, 744.5, 10., WHITE) }
    }
    fn gallery(&mut self, a: &Input) {
        self.background(7);
        backdrop_dim(0x0d0a1fee);
        icon(3, 89., 61., 34., PINK);
        txt("Галерея", 129., 61., 29., 360., WHITE, 1);
        txt(NAMES[self.art], 1365., 61., 21., 520., SUB, 5);
        let opacity = if self.v("motion") == 1 {
            ((now() - self.enter) * 5.).clamp(0., 1.)
        } else {
            1.
        };
        glow_icon(
            9 + self.art as i32,
            180.,
            101.,
            1080.,
            608.,
            alpha(WHITE, opacity),
        );
        for (x, dir) in [(107., true), (1331., false)] {
            let hover = a.at(x - 53., 342., 110., 126.);
            self.hand |= hover;
            blockr(
                x - 30.,
                375.,
                60.,
                60.,
                30.,
                if hover { PINK } else { SOFT },
            );
            icon(
                if dir { 11 } else { 12 },
                x,
                405.,
                30.,
                if hover { INK } else { WHITE },
            );
        }
        self.hand |= a.at(60., 718., 195., 64.);
        hint(73., 755., &self.saved.key(1, self.pad), "Назад");
        for i in 0..6 {
            unsafe {
                rhomb(
                    645. + i as f32 * 30.,
                    755.,
                    if self.art == i { 13. } else { 8. },
                    if self.art == i { PINK } else { 0xffeeee66 },
                )
            }
        }
        txt(
            &format!("0{}   /   06", self.art + 1),
            1364.,
            755.,
            19.,
            210.,
            WHITE,
            5,
        );
    }
    fn loading(&self) {
        self.background(8);
        backdrop_dim(0x17132824);
        gradient(-4000., 197., 9440., 615., 0x09071900, 0x0b081aff, true);
        rect(-4000., 812., 9440., 2800., 0x0b081aff);
        let t = now() - self.enter;
        let f = if self.ready {
            (t / 2.15).clamp(0.16, 1.)
        } else {
            (t * 0.71).min(0.15)
        };
        self.petals();
        spaced("ОСОБНЯК ЁДЗАКУРА", 89., 568., 17., 668., PINK, 1, 3.);
        txt("Вечерний сад", 86., 622., 47., 880., WHITE, 1);
        txt(
            if !self.ready {
                "Подготовка сцены"
            } else if f < 0.67 {
                "Освещение и отражения"
            } else if f < 1. {
                "Подготовка к показу"
            } else {
                "Готово"
            },
            90.,
            697.,
            19.,
            700.,
            SUB,
            0,
        );
        txt(
            &format!("{:.0} %", f * 100.),
            1347.,
            697.,
            23.,
            195.,
            WHITE,
            5,
        );
        rect(90., 735., 1259., 3., 0xffffff3c);
        rect(90., 735., 1259. * f, 3., PINK);
        unsafe { rhomb(90. + 1259. * f, 736.5, 12., WHITE) }
    }
    fn world(&mut self, a: &Input) {
        if self.page == Garden {
            if !self.hud {
                return;
            }
            gradient(-1600., 521., 4640., 291., 0x0c0b2400, 0x0c0b24ea, true);
            rect(-1600., 812., 4640., 1800., 0x0c0b24ea);
            spaced("ОСОБНЯК ЁДЗАКУРА", 75., 608., 15., 450., LIGHT, 9, 2.5);
            txt("Вечерний сад", 73., 656., 39., 750., WHITE, 9);
            let h = a.at(65., 714., 208., 65.);
            let b = a.at(1104., 714., 269., 65.);
            self.hand |= h || b;
            btn(68., 718., 205., 51., "Главное меню", h, false);
            hint(
                315.,
                744.,
                if self.pad { "View" } else { "H" },
                "Скрыть интерфейс",
            );
            btn(1110., 718., 258., 51., "Настройки графики", b, true);
        } else if self.page == Bench {
            let t = (now() - self.enter - 0.65).clamp(0., 12.);
            blockr(63., 55., 393., 111., 10., 0x100e24dc);
            txt("Тест производительности", 86., 84., 18., 327., WHITE, 1);
            txt(
                &format!("{} FPS    /    {:.1} с", unsafe { GetFPS() }, 12. - t),
                86.,
                120.,
                18.,
                320.,
                PINK,
                1,
            );
            rect(86., 146., 347., 3., 0xffffff50);
            rect(86., 146., 347. * t / 12., 3., PINK);
        } else {
            backdrop_dim(0x0b081bb3);
            blockr(340., 188., 760., 417., 14., 0x171429f9);
            txt("Результаты теста", 720., 246., 32., 627., WHITE, 3);
            let mut f = self.frames.clone();
            f.sort_by(|x, y| y.total_cmp(x));
            let avg = f.len() as f32 / f.iter().sum::<f32>();
            let n = f.len().div_ceil(100);
            let low = n as f32 / f[..n].iter().sum::<f32>();
            let (w, h) = unsafe { (world_width(), world_height()) };
            txt(&limits(), 720., 463., 16., 680., PINK, 2);
            let s = format!(
                "{}    /    {} × {}    /    {}",
                self.gpu,
                w,
                h,
                PM[self.v("preset") as usize]
            );
            txt(&s, 720., 300., 17., 680., SUB, 2);
            for (i, (label, value)) in [
                ("Среднее", format!("{avg:.1} FPS")),
                ("1 % низких", format!("{low:.1} FPS")),
                ("Время кадра", format!("{:.2} мс", 1000. / avg)),
            ]
            .iter()
            .enumerate()
            {
                let x = 484. + i as f32 * 236.;
                txt(label, x, 366., 16., 205., SUB, 2);
                txt(value, x, 412., 27., 217., PINK, 3)
            }
            let back = a.at(455., 505., 250., 54.);
            let again = a.at(730., 505., 255., 54.);
            self.hand |= back || again;
            btn(455., 505., 250., 54., "К настройкам", back, false);
            btn(730., 505., 255., 54., "Повторить", again, true);
        }
    }
    fn modal(&mut self, d: Dialog, a: &Input) {
        backdrop_dim(0x09071abc);
        blockr(393., 249., 654., 308., 14., 0x211b36ff);
        blockr(611., 249., 218., 3., 1.5, PINK);
        let (title, info, ok, no) = match d {
            Quit => (
                "Выйти из игры?",
                "Игра закроется, и вы вернётесь на рабочий стол.".into(),
                "Выйти",
                "Отмена",
            ),
            Reset => (
                "Сбросить раздел?",
                format!("«{}»: вернуть исходные значения.", TABS[self.tab].0),
                "Сбросить",
                "Отмена",
            ),
            Discard => (
                "Отменить изменения?",
                "Новые значения не сохранены. Выйти без сохранения?".into(),
                "Выйти",
                "Остаться",
            ),
            Confirm => (
                "Сохранить режим экрана?",
                format!(
                    "Возврат к предыдущему режиму через {:.0} с.",
                    (self.expires - now()).ceil().max(0.)
                ),
                "Сохранить",
                "Вернуть",
            ),
            Capture => (
                "Назначить кнопку",
                format!(
                    "{}   /   {}",
                    self.all[self.tab][self.row].title,
                    if self.tab == 4 {
                        "Нажмите клавишу"
                    } else {
                        "Нажмите кнопку геймпада"
                    }
                ),
                "",
                "Отмена",
            ),
        };
        txt(title, 720., 324., 29., 593., WHITE, 3);
        txt(&info, 720., 390., 18., 583., SUB, 2);
        if d == Capture {
            let over = a.at(585., 469., 270., 52.);
            self.hand = over;
            btn(585., 469., 270., 52., no, over, false)
        } else {
            let l = a.at(475., 459., 235., 54.);
            let r = a.at(730., 459., 235., 54.);
            self.hand = l || r;
            btn(475., 459., 235., 54., no, l, !self.yes);
            btn(730., 459., 235., 54., ok, r, self.yes)
        }
    }
    fn draw(&mut self, a: &Input) {
        self.hand = false;
        let show =
            matches!(self.page, Garden | Bench | Report) || self.page == Loading && self.ready;
        if show && !self.cfg.draw_world(now()) {
            self.endbench(Prefs);
            self.note("Ошибка рендера. Уменьшите масштаб или разрешение.");
            self.ready = false
        }
        unsafe {
            ui_shot_start();
            if matches!(self.page, Garden | Bench | Report) {
                world_present()
            }
        }
        let fade = self.fade / 0.24;
        if self.page == Prefs {
            unsafe { ui_shift(fade * fade * 26.) }
        }
        match self.page {
            Title => self.title(a),
            Home => self.home(a),
            Prefs => self.settings(a),
            Gallery => self.gallery(a),
            Preview => self.preview(a),
            Loading => self.loading(),
            Garden | Bench | Report => self.world(a),
        }
        unsafe { ui_shift(0.) }
        if self.v("counter") == 1 && self.page != Bench && !(self.page == Garden && !self.hud) {
            let fps = unsafe { GetFPS() };
            let s = format!("{} FPS   /   {:.1} мс", fps, 1000. / fps.max(1) as f32);
            blockr(1220., 6., 210., 31., 5., 0x080416cf);
            txt(&s, 1412., 21., 14., 175., LIGHT, 5)
        }
        if let Some(d) = self.dialog {
            self.modal(d, a)
        }
        let toast = now() < self.until && !self.toast.is_empty();
        let (x, y, width) = match self.page {
            Prefs => (537., 747., 574.),
            Loading => (720., 481., 850.),
            Gallery => (720., 60., 645.),
            _ => (837., 756., 671.),
        };
        let menu_caption = self.v("subs") == 1 && now() < self.capend && self.dialog.is_none();
        if menu_caption && !(toast && self.toast == SAY[self.caption]) {
            self.subtitle(SAY[self.caption], None, x, y, width, false);
        }
        let sound_caption = self.page == Loading
            && !self.bench
            && self.v("subscene") == 1
            && self.v("subsounds") == 1
            && now() - self.enter < 1.65;
        if sound_caption {
            self.subtitle("[Звучит аккорд]", None, x, y, width, true);
        }
        if toast {
            let (x, y) = if self.dialog.is_some() {
                (720., 610.)
            } else if menu_caption || sound_caption {
                (720., 28.)
            } else {
                (x, y)
            };
            let w = (text_width(&self.toast, 17.) + 44.).clamp(166., width);
            blockr(x - w / 2., y - 20., w, 40., 7., 0x0e0b1fe9);
            txt(&self.toast, x, y, 17., w - 24., PINK, 11);
        }
        if fade > 0. {
            backdrop_dim(alpha(0x0b091cfa, fade * fade))
        }
        unsafe { ui_cursor(self.hand as i32) }
    }
}
pub fn run() {
    unsafe {
        let test = std::env::args().any(|a| a == "--verify");
        SetTraceLogLevel(4);
        // Hidden until the first frame, keep polling while minimised; Retina on Cocoa.
        SetConfigFlags(0x80 | 0x100 | if cfg!(target_os = "macos") { 0x2000 } else { 0 });
        InitWindow(1280, 720, c"Mission: Yozakura Family".as_ptr());
        if !IsWindowReady() {
            eprintln!(
                "Не удалось открыть окно. Проверьте графический сеанс и поддержку OpenGL 3.3."
            );
            std::process::exit(1);
        }
        SetExitKey(0);
        ds_init();
        embed();
        ui_init();
        let mut app = App::new(test);
        if test {
            verify(&mut app)
        } else {
            let mut shown = false;
            while !WindowShouldClose() && !app.quit {
                let a = app.input();
                app.update(&a);
                if !IsWindowMinimized() {
                    app.draw(&a)
                } else {
                    ui_shot_start();
                    SetTargetFPS(15)
                }
                ui_end();
                if !shown {
                    ds_show();
                    shown = true;
                }
            }
        }
        mix_close();
        world_free();
        garden_free();
        ui_free();
        CloseWindow();
    }
}

fn has_resume() -> bool {
    fs::read(dir().join("resume.json"))
        .ok()
        .and_then(|buf| serde_json::from_slice::<String>(&buf).ok())
        .as_deref()
        == Some("garden-v1")
}
fn verify(app: &mut App) {
    if !dir().join("settings.json").exists() {
        let first = Config::read(&app.all, true);
        assert_eq!(
            (first.v("preset"), first.v("scale"), first.v("rt")),
            (0, 50, 0)
        );
        assert_eq!(first.display[..2], [1280, 720]);
    }
    unsafe { SetWindowSize(960, 540) }
    let mut a = app.input();
    a.x = -550.;
    a.y = -550.;
    a.moved = false;
    let snap = |app: &mut App, name: &str| {
        app.fade = 0.;
        app.capend = 0.;
        app.until = 0.;
        app.draw(&a);
        let path = CString::new(format!("{name}.png")).unwrap();
        unsafe {
            ui_dump(path.as_ptr());
            ui_end()
        }
    };
    let click = |x, y| Input {
        x,
        y,
        click: true,
        moved: true,
        ..Input::default()
    };
    let key = || Input {
        accept: true,
        k: 257,
        ..Input::default()
    };
    let back = || Input {
        back: true,
        k: 256,
        ..Input::default()
    };
    snap(app, "01-Title");
    app.update(&key());
    assert_eq!(app.page, Home);
    snap(app, "02-Menu");
    app.update(&click(270., 404.));
    assert_eq!(app.page, Prefs);
    snap(app, "03-Display");
    app.update(&click(237., 250.));
    assert_eq!(app.tab, 1);
    snap(app, "04-Graphics");
    app.update(&click(1310., 190.));
    assert_eq!(app.v("preset"), 3);
    assert_eq!(app.v("reflect"), 4);
    assert_eq!(app.v("rt"), 1);
    app.update(&Input {
        wheel: -6,
        ..Input::default()
    });
    app.update(&Input {
        x: 790.,
        y: 556.,
        moved: true,
        ..Input::default()
    });
    assert_eq!(app.all[app.tab][app.row].k, "rt");
    snap(app, "13-GraphicsRT");
    app.update(&Input {
        wheel: 6,
        ..Input::default()
    });
    app.update(&click(940., 345.));
    assert_eq!(app.v("preset"), 4);
    assert_eq!(app.v("reflect"), 3);
    app.update(&back());
    assert_eq!(app.dialog, Some(Discard));
    app.update(&click(833., 481.));
    assert_eq!(app.page, Home);
    assert_eq!(app.v("preset"), 2);
    app.update(&click(205., 468.));
    assert_eq!(app.tab, 4);
    snap(app, "05-Keys");
    app.update(&key());
    assert_eq!(app.dialog, Some(Capture));
    app.update(&Input {
        k: 69,
        ..Input::default()
    });
    assert_eq!(app.v("0_accept"), 69);
    assert_eq!(app.v("0_next"), 257);
    app.update(&click(1258., 748.));
    assert_eq!(app.saved.v("0_accept"), 69);
    assert!(Config::read(&app.all, true) == app.saved);
    app.update(&click(140., 190.));
    app.update(&click(1310., 193.));
    app.update(&click(1258., 745.));
    assert_eq!(app.dialog, Some(Confirm));
    app.expires = 0.;
    app.update(&Input::default());
    assert_eq!(app.v("mode"), 0);
    assert!(app.dialog.is_none());
    unsafe {
        SetWindowSize(960, 540);
        let _ = app.input();
    }
    app.update(&click(240., 374.));
    assert_eq!(app.tab, 3);
    snap(app, "06-Sound");
    // Muting interactions and scene voices must not mute music or narration.
    app.update(&click(975., 400.));
    app.update(&click(975., 504.));
    assert_eq!((app.v("interaction"), app.v("speech")), (0, 0));
    assert_eq!((app.v("music"), app.v("volume"), app.v("ui")), (48, 80, 82));
    app.update(&click(1250., 608.));
    assert_eq!(app.page, Preview);
    app.update(&back());
    assert_eq!((app.page, app.tab, app.row), (Prefs, 3, 8));
    app.update(&click(215., 558.));
    assert_eq!(app.tab, 6);
    app.update(&click(1310., 192.)); // menu subtitles off
    app.update(&click(1310., 400.)); // sound descriptions
    app.update(&click(1310., 452.));
    app.update(&click(1310., 452.)); // largest size
    app.update(&click(1310., 556.)); // yellow
    app.update(&click(1258., 748.));
    assert!(Config::read(&app.all, false) == app.saved);
    assert_eq!(
        (app.v("subsize"), app.v("subs"), app.v("subsounds")),
        (3, 0, 1)
    );
    snap(app, "15-Subtitles");
    app.update(&click(1250., 608.));
    assert_eq!(app.page, Preview);
    app.enter = now() - 0.65;
    app.update(&Input::default());
    assert_eq!(app.cue, Some(0));
    assert!(PREVIEW[0].visible(&app.cfg));
    snap(app, "16-SoundCaption");
    app.enter = now() - 4.5;
    app.update(&Input::default());
    assert_eq!(app.cue, Some(2));
    assert!(PREVIEW[2].visible(&app.cfg));
    snap(app, "17-Dialogue");
    app.update(&key());
    assert!(now() - app.enter >= CUT - 0.01);
    app.enter = now() - 11.;
    app.update(&Input::default());
    assert_eq!(app.cue, Some(5));
    snap(app, "18-Animation");
    app.update(&key());
    assert!(app.cue.is_none());
    app.enter = now() - DURATION - 0.1;
    app.update(&Input::default());
    assert_eq!((app.page, app.tab, app.row), (Prefs, 6, 8));
    app.update(&click(1310., 244.));
    assert!(!PREVIEW[2].visible(&app.cfg) && PREVIEW[5].visible(&app.cfg));
    app.update(&click(1310., 244.));
    app.update(&click(1310., 296.));
    assert!(PREVIEW[2].visible(&app.cfg) && !PREVIEW[5].visible(&app.cfg));
    app.update(&back());
    assert_eq!(app.dialog, Some(Discard));
    app.update(&click(833., 481.));
    assert_eq!(app.page, Home);
    assert_eq!(app.v("subscene"), 1);
    app.update(&click(270., 404.));
    app.update(&click(130., 309.));
    assert_eq!(app.tab, 2);
    snap(app, "07-Performance");
    app.update(&key());
    assert_eq!(app.page, Loading);
    app.enter = now() - 1.4;
    app.update(&Input::default());
    snap(app, "08-Loading");
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Bench);
    while app.page == Bench {
        app.update(&Input::default());
        app.draw(&a);
        unsafe { ui_end() }
    }
    assert_eq!(app.page, Report);
    snap(app, "09-Benchmark");
    let avg = app.frames.len() as f32 / app.frames.iter().sum::<f32>();
    let log = format!(
        "GPU: {}. {}. Actual: {}x{}. Limits: {:#x} {}. Rendered {} frames. Mean FPS: {:.1}. {} display modes. Screen: {:?}.",
        app.gpu,
        app.driver,
        unsafe { world_width() },
        unsafe { world_height() },
        unsafe { world_limits() },
        limits(),
        app.frames.len(),
        avg,
        unsafe { ds_count() },
        app.saved.display
    );
    app.update(&back());
    app.update(&back());
    assert_eq!(app.page, Home);
    app.update(&click(210., 335.));
    assert_eq!(app.page, Loading);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Garden);
    assert!(app.loaded && has_resume());
    app.cfg.set("motion", 0);
    snap(app, "10-Garden");
    app.cfg.set("rt", 1);
    snap(app, "12-RayShadows");
    app.cfg = app.saved.clone();
    app.update(&back());
    assert_eq!(app.page, Home);
    snap(app, "14-Continue");
    app.update(&key());
    assert_eq!(app.page, Loading);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Garden);
    app.update(&back());
    app.update(&click(230., 546.));
    assert_eq!(app.page, Gallery);
    app.enter -= 1.;
    snap(app, "11-Gallery");
    app.update(&back());
    app.update(&back());
    assert_eq!(app.dialog, Some(Quit));
    app.update(&click(780., 487.));
    assert!(app.quit);
    let mut legacy = app.saved.clone();
    for k in ["interaction", "ui", "speech", "ambience"] {
        legacy.values.remove(k);
    }
    legacy.set("fx", 0);
    legacy.set("volume", 31);
    write("settings.json", &legacy).unwrap();
    let upgraded = Config::read(&app.all, false);
    assert_eq!(
        (
            upgraded.v("interaction"),
            upgraded.v("ui"),
            upgraded.v("ambience"),
            upgraded.v("speech")
        ),
        (0, 0, 0, 31)
    );
    write("settings.json", &app.saved).unwrap();
    fs::write("verified.txt", log).unwrap();
}
