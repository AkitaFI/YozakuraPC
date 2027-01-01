mod inspection;
mod review;
use crate::{
    captions::{self, CUT, DURATION, PREVIEW},
    ffi::*,
    settings::*,
};
use inspection::Inspection;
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
    NewGame,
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
    bench_start: f64,
    lastframe: f64,
    score: [f32; 3],
    gpu: String,
    driver: String,
    hud: bool,
    bench: bool,
    patrol_bench: bool,
    bench_cfg: Config,
    walk: crate::roam::Walk,
    inspection: Option<Inspection>,
    restart: bool,
    talk: i32,
    available: bool,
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
            bench_start: 0.,
            lastframe: 0.,
            score: [0.; 3],
            gpu: if software {
                format!("Рендеринг на процессоре · {renderer}")
            } else {
                renderer
            },
            driver: driver(),
            hud: true,
            bench: false,
            patrol_bench: false,
            bench_cfg: Config::default(),
            walk: Default::default(),
            inspection: None,
            restart: false,
            talk: 0,
            available: true,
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
        self.inspection = None;
        if self.page == Preview {
            unsafe { mix_stop_effect(CHIME) }
        }
        if p == Garden {
            self.bench = false;
            self.patrol_bench = true;
            self.available = true;
            self.walk
                .cursor(self.focus && !self.silent && !self.walk.modal());
        } else {
            self.walk.cursor(false);
            crate::roam::disable();
        }
        if matches!(p, Bench | Garden) {
            crate::patrol::hud_bindings(&self.cfg, self.pad);
        }
        self.talk = 0;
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
                "bench" => self.launch(true, false),
                "patrol" => self.launch(true, true),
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
        let ambient = matches!(self.page, Garden | Bench | Preview)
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
    fn launch(&mut self, b: bool, patrol_bench: bool) {
        self.patrol_bench = patrol_bench;
        if b {
            self.bench_cfg = self.cfg.clone();
            if self.v("bench_quality") == 0 {
                self.bench_cfg.apply_preset(3);
                self.bench_cfg.set("preset", 3);
                self.bench_cfg.set("scale", self.v("scale").max(100));
            }
        }
        self.bench = b;
        self.ready = false;
        self.go(Loading);
        self.frames.clear();
        play(5);
        if b {
            self.say(15, false)
        }
    }
    fn reset_timer(&mut self) {
        self.enter = now();
        self.bench_start = unsafe { GetTime() } + 0.65;
        self.lastframe = self.bench_start - 0.65;
        self.frames.clear();
    }
    fn endbench(&mut self, p: Page) {
        if p == Report {
            let frames = &mut self.frames;
            frames.sort_unstable_by(|x, y| y.total_cmp(x));
            let n = frames.len().div_ceil(100);
            let avg = frames.len() as f32 / frames.iter().sum::<f32>();
            let low = n as f32 / frames[..n].iter().sum::<f32>();
            self.score = [avg, low, 1000. / avg];
        }
        unsafe {
            ds_sync(if self.silent { 0 } else { self.saved.v("sync") });
            if !self.silent {
                SetTargetFPS(FPS[self.saved.v("cap") as usize]);
            }
        }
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
            let previous_pad = self.pad;
            if a.moved || a.k > 0 {
                self.pad = false
            }
            if a.p > 0 || axis != 0 || pad_axis(2).abs().max(pad_axis(3).abs()) > dead {
                self.pad = true
            }
            if previous_pad != self.pad && matches!(self.page, Garden | Bench) {
                crate::patrol::hud_bindings(&self.cfg, self.pad);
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
                    NewGame => {
                        self.restart = true;
                        self.launch(false, true);
                    }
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
        if self.loaded && (a.k == 78 || a.p == 8 || a.click && a.at(461., 734., 194., 50.)) {
            self.open(NewGame);
            return;
        }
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
                0 => {
                    self.restart = false;
                    self.launch(false, true)
                }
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
    fn save_walk(&mut self) {
        if self.walk.save() && (self.loaded || write("resume.json", &"garden-v1").is_ok()) {
            self.loaded = true;
        } else {
            self.note("Не удалось сохранить прогулку");
        }
    }
    fn garden_input(&mut self, a: &Input, dt: f32) {
        if !self.focus && !self.silent {
            self.walk.cursor(false);
            return;
        }
        let flags = self.walk.story.flags;
        let progress = self.walk.patrol.progress;
        let pressed = |i: usize| {
            let name = BIND[i].0;
            (a.k != 0 && a.k == self.v(&format!("0_{name}")))
                || (a.p != 0 && a.p == self.v(&format!("1_{name}")))
        };
        let action = pressed(17) || pressed(20);
        let inspect = pressed(26);
        let switch = pressed(25);
        let bound = (10..BIND.len()).any(pressed);
        if self.inspection.is_some() {
            self.inspection_input(a, dt, inspect, switch);
            return;
        }
        let map = a.k == 77 || a.p == 13;
        if self.walk.map {
            if map || a.back {
                self.walk.map = false;
                play(3);
            } else if self.walk.map_input(
                a.x,
                a.y,
                a.moved,
                a.click,
                2 * a.d + a.h,
                a.accept || a.k == 257,
            ) {
                self.save_walk();
            }
        } else if self.walk.story.dialog().is_some() {
            if a.back {
                self.walk.story.close();
                play(3);
            } else if let Some(choice) =
                crate::roam_hud::answer_at(a.x, a.y).filter(|_| a.moved || a.click)
            {
                if self.walk.story.dialog().unwrap().3 != choice {
                    self.walk.story.choose();
                    play(1);
                }
                if a.click {
                    self.walk.story.interact(0);
                }
            } else if a.d != 0 || a.h != 0 || a.wheel != 0 {
                self.walk.story.choose();
                play(1);
            } else if action || a.accept || a.k == 257 {
                self.walk.story.interact(0);
            }
        } else if inspect {
            if self.walk.in_combat() || !self.walk.grounded() {
                self.note("Осмотр доступен на земле вне боя");
            } else {
                self.walk.cursor(false);
                self.inspection = Some(Inspection::default());
                play(2);
                return;
            }
        } else if switch {
            self.walk.switch_hero();
        } else if a.back && !bound && a.k != 501 {
            self.save_walk();
            self.go(Home);
            play(3);
            return;
        } else if map {
            self.walk.map = true;
            play(2);
        } else if action {
            if !self.walk.special() {
                if let Some(i) = self.walk.nearest() {
                    self.walk.interact(i);
                }
            }
        } else if a.k == 257 || a.p == 15 {
            self.save_walk();
            self.prefs(1, Garden);
            play(2);
            return;
        } else if a.k == 84 {
            self.walk.sunset = !self.walk.sunset;
            self.note(if self.walk.sunset {
                "Сумерки"
            } else {
                "Лунная ночь"
            });
        } else if a.k == 72 {
            self.hud = !self.hud;
        } else {
            self.walk.cursor(!self.silent);
            if a.wheel != 0 {
                self.walk.zoom(a.wheel);
            }
            self.walk.update(&self.cfg, dt, a.k, a.p);
        }
        let next = self.walk.patrol.progress;
        if (
            progress.defeated,
            progress.roof,
            progress.intel,
            progress.met,
            progress.hero,
            progress.waypoints,
        ) != (
            next.defeated,
            next.roof,
            next.intel,
            next.met,
            next.hero,
            next.waypoints,
        ) {
            self.save_walk();
        }
        if flags != self.walk.story.flags {
            let added = flags ^ self.walk.story.flags;
            if added & 7 != 0 {
                self.note(&format!(
                    "Печать получена  ·  {} из 3",
                    (self.walk.story.flags & 7).count_ones()
                ));
            }
            if added == 8 {
                self.note("Двери особняка открыты");
            }
            self.save_walk();
        }
        self.walk.cursor(!self.silent && !self.walk.modal());
    }
    fn update(&mut self, a: &Input) {
        let t = now();
        let dt = (t - self.prev).clamp(0., 0.1);
        self.prev = t;
        self.fade = (self.fade - dt).max(0.);
        let focus = unsafe { IsWindowFocused() };
        if self.page == Bench && !focus && !self.silent {
            self.endbench(Prefs);
            self.note("Замер прерван: окно не в фокусе");
            self.focus = false;
            return;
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
                    self.available = crate::roam::load();
                    if !self.available {
                        if self.bench {
                            self.endbench(Prefs);
                        } else {
                            self.go(Home);
                        }
                        self.note("Не удалось загрузить сад. Проверьте поддержку OpenGL 3.3.");
                        return;
                    }
                    if !self.bench {
                        self.walk = crate::roam::Walk::new_game();
                        if self.loaded && !self.restart {
                            self.walk.resume();
                        }
                    }
                    self.ready = true
                }
                if self.ready && age > if self.v("motion") == 1 { 2.35 } else { 0.42 } {
                    if self.bench {
                        self.go(Bench);
                        self.reset_timer();
                        unsafe { ds_sync(0) }
                    } else {
                        self.hud = true;
                        self.go(Garden);
                        self.save_walk();
                    }
                }
            }
            Garden => self.garden_input(a, dt),
            Bench => {
                if a.back {
                    self.endbench(Prefs);
                    return;
                }
                let tick = unsafe { GetTime() };
                if self.lastframe >= self.bench_start && tick > self.lastframe {
                    self.frames.push((tick - self.lastframe) as f32)
                }
                self.lastframe = tick;
                if tick - self.bench_start >= 12. && !self.frames.is_empty() {
                    self.endbench(Report);
                    play(4)
                }
            }
            Report => {
                if a.back || a.click && a.at(455., 505., 250., 54.) {
                    self.go(Prefs)
                } else if a.accept || a.click && a.at(730., 505., 255., 54.) {
                    self.launch(true, self.patrol_bench)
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
            concat!(
                "MISSION: YOZAKURA FAMILY    /    PC    /    v",
                env!("CARGO_PKG_VERSION")
            ),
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
        if self.loaded {
            hint(471., 759., if self.pad { "X" } else { "N" }, "Новая игра");
            self.hand |= a.at(461., 734., 194., 50.);
        }
        spaced(
            concat!("ВЕРСИЯ    ", env!("CARGO_PKG_VERSION")),
            1352.,
            759.,
            16.,
            240.,
            WHITE,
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
        if r.k == "scale" {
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
        txt(
            if !self.bench {
                "Сад Ёдзакура"
            } else if self.patrol_bench {
                "Ночной патруль"
            } else {
                "Вечерний сад"
            },
            86.,
            622.,
            47.,
            880.,
            WHITE,
            1,
        );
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
            if let Some(view) = &self.inspection {
                self.hand = view.draw(self, a);
                return;
            }
            self.hand = (self.walk.story.dialog().is_some()
                && crate::roam_hud::answer_at(a.x, a.y).is_some())
                || (self.walk.map && crate::roam_hud::waypoint_at(a.x, a.y).is_some());
            if self.hud || self.walk.modal() {
                self.walk.draw(&self.cfg, self.pad);
            }
        } else if self.patrol_bench && self.available && self.page == Bench {
            let age = now() - self.enter;
            unsafe {
                night_hud_draw(
                    if self.v("motion") == 1 { age } else { 0. },
                    ((age - 0.65) / 12.).clamp(0., 1.),
                    GetFPS(),
                    GetFrameTime() * 1000.,
                    if self.talk > 0 { 2 } else { 0 },
                    0,
                    std::ptr::null(),
                )
            };
            if self.talk != 0 && self.v("subdialog") == 1 {
                let (name, line) = if self.talk == 1 {
                    ("Муцуми", "Видишь огоньки у воды?")
                } else {
                    ("Тайё", "А… Так это ты.")
                };
                self.subtitle(line, Some(name), 720., 683., 540., true);
            }
        } else if self.page == Bench {
            let t = (now() - self.enter - 0.65).clamp(0., 12.);
            blockr(63., 55., 393., 111., 10., 0x100e24dc);
            txt(
                if t < 6. {
                    "Тест мира  /  Вечерний сад"
                } else {
                    "Тест мира  /  Лунная аллея"
                },
                86.,
                84.,
                18.,
                327.,
                WHITE,
                1,
            );
            if !self.available {
                txt("Резервная сцена", 720., 40., 18., 450., PINK, 11);
            }
            txt(
                &format!(
                    "{} FPS   /   {:.1} мс   /   {:.1} с",
                    unsafe { GetFPS() },
                    unsafe { GetFrameTime() } * 1000.,
                    12. - t
                ),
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
            txt(
                if self.patrol_bench {
                    "Тест от третьего лица"
                } else {
                    "Тест мира"
                },
                720.,
                246.,
                32.,
                627.,
                WHITE,
                3,
            );
            let [avg, low, ms] = self.score;
            let (w, h) = unsafe { (world_width(), world_height()) };
            txt(&limits(), 720., 463., 16., 680., PINK, 2);
            let s = format!(
                "{}    /    {} × {}    /    {}",
                self.gpu,
                w,
                h,
                PM[self.bench_cfg.v("preset") as usize]
            );
            txt(&s, 720., 300., 17., 680., SUB, 2);
            for (i, (label, value)) in [
                ("Среднее", format!("{avg:.1} FPS")),
                ("1% low", format!("{low:.1} FPS")),
                ("Время кадра", format!("{ms:.2} мс")),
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
            NewGame => (
                "Начать новую прогулку?",
                "Текущее задание и место в саду будут сброшены.".into(),
                "Начать заново",
                "Отмена",
            ),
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
        let mut time = (now() - self.enter).max(0.);
        if self.page == Loading {
            time = 0.;
        }
        if self.bench {
            time = if self.page == Report {
                12.
            } else {
                (time - 0.65).clamp(0., 12.)
            };
        }
        let profile = if self.bench {
            &self.bench_cfg
        } else {
            &self.cfg
        };
        if show && !self.bench {
            if let Some(view) = &self.inspection {
                view.render(&self.walk);
            } else {
                self.walk.render();
            }
        } else if show {
            let talk = crate::patrol::render(time, self.patrol_bench, profile.v("motion") != 0);
            if self.talk != talk && self.available && matches!(self.page, Garden | Bench) {
                match talk {
                    1 => play(64),
                    2 => play(65),
                    _ => unsafe { mix_stop_voice() },
                }
            }
            self.talk = talk;
        }
        if show && !profile.draw_world(time) {
            if self.bench {
                self.endbench(Prefs);
            } else {
                self.go(Home);
            }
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
        if self.v("counter") == 1 && !matches!(self.page, Bench | Garden) {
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
            Garden => (720., 105., 500.),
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
        let title = concat!(
            "Mission: Yozakura Family  /  v",
            env!("CARGO_PKG_VERSION"),
            "\0"
        );
        InitWindow(1280, 720, title.as_ptr().cast());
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
            std::panic::set_hook(Box::new(|info| {
                let _ = fs::write("verify-error.txt", info.to_string());
            }));
            verify(&mut app)
        } else {
            let pair = std::env::args().any(|a| a == "--pair");
            let inspect = pair || std::env::args().any(|a| a == "--inspect");
            let night = std::env::args().any(|a| a == "--night");
            let approach = night || std::env::args().any(|a| a == "--sunset");
            if approach || inspect || std::env::args().any(|a| a == "--bridge") {
                if crate::roam::load() {
                    app.walk = if approach {
                        let mut walk = crate::roam::Walk::new_game();
                        walk.sunset = !night;
                        walk
                    } else {
                        crate::roam::Walk::at_bridge()
                    };
                    app.go(Garden);
                    if inspect {
                        app.walk.cursor(false);
                        app.inspection = Some(if pair {
                            Inspection::pair()
                        } else {
                            Inspection::default()
                        });
                    }
                    app.ready = true;
                } else {
                    app.go(Home);
                    app.note("Не удалось загрузить сад. Проверьте поддержку OpenGL 3.3.");
                }
            }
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
        if app.page == Garden {
            app.save_walk();
        }
        app.walk.cursor(false);
        mix_close();
        world_free();
        crate::roam::roam_free();
        night_hud_free();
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
    snap(app, "13-GraphicsShadows");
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
    unsafe {
        SetWindowSize(1280, 720);
        let _ = app.input(); // Refresh the UI transform after the resize.
    }
    assert_eq!(app.v("bench_quality"), 1);
    app.cfg.set("bench_quality", 0);
    snap(app, "07-Performance");
    app.update(&key());
    assert_eq!(app.page, Loading);
    app.enter = now() - 1.4;
    app.update(&Input::default());
    snap(app, "08-Loading");
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Bench);
    assert!(app.available && !app.patrol_bench);
    app.enter = now() - 1.5;
    snap(app, "19-Sunset");
    app.enter = now() - 9.;
    snap(app, "20-Moon");
    app.reset_timer();
    while app.page == Bench {
        app.update(&Input::default());
        app.draw(&a);
        unsafe { ui_end() }
    }
    assert_eq!(app.page, Report);
    snap(app, "09-Benchmark");
    assert_eq!(unsafe { world_limits() }, 0);
    assert_eq!(app.bench_cfg.v("preset"), 3);
    let metrics = |app: &App| {
        let [avg, low, ms] = app.score;
        assert!(avg > 0. && low > 0. && low <= avg + 0.01 && ms > 0.);
        format!("{} / {}. Actual: {}x{}. Limits: {:#x} {}. Rendered {} frames. Mean FPS: {avg:.1}. 1% low: {low:.1}. Mean frame: {ms:.3} ms.",
            if app.patrol_bench {"Third person"} else {"World"},
            PM[app.bench_cfg.v("preset") as usize], unsafe {world_width()}, unsafe {world_height()},
            unsafe {world_limits()}, limits(), app.frames.len())
    };
    let log = format!(
        "GPU: {}. {}. {} display modes. Screen: {:?}.\n{}",
        app.gpu,
        app.driver,
        unsafe { ds_count() },
        app.saved.display,
        metrics(app)
    );
    app.update(&back());
    assert_eq!(app.page, Prefs);
    let original = app.cfg.clone();
    app.update(&click(1100., 244.));
    assert!(app.page == Loading && app.patrol_bench);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Bench);
    assert!(app.available && app.bench_cfg.v("rt") == 1);
    app.enter = now() - 5.7;
    snap(app, "23-ThirdPerson");
    app.enter = now() - 6.45;
    snap(app, "24-Conversation");
    assert_eq!(app.talk, 1);
    app.reset_timer();
    while app.page == Bench {
        app.update(&Input::default());
        app.draw(&a);
        unsafe { ui_end() }
    }
    assert_eq!(app.page, Report);
    assert!(app.cfg == original);
    assert_eq!(unsafe { world_limits() }, 0);
    snap(app, "21-PatrolReport");
    app.cfg.set("bench_quality", 1);
    let mut log = format!("{log}\n{}\n", metrics(app));
    if std::env::args().any(|a| a == "--review") {
        fs::create_dir_all("review").unwrap();
        let previous = app.bench_cfg.clone();
        // Render 1080p internally while keeping the same presentation window.
        app.bench_cfg.display = [1920, 1080, 60];
        app.bench_cfg.set("scale", 100);
        app.bench_cfg.set("preset", 2);
        app.bench_cfg.apply_preset(2);
        app.go(Bench);
        app.reset_timer();
        let mut samples = Vec::new();
        while app.page == Bench {
            let previous_count = app.frames.len();
            let last = app.lastframe;
            app.update(&Input::default());
            if app.frames.len() != previous_count {
                samples.push((app.lastframe - app.bench_start, app.lastframe - last));
            }
            app.draw(&a);
            unsafe { ui_end() }
        }
        assert_eq!(app.page, Report);
        assert_eq!(samples.len(), app.frames.len());
        assert_eq!(
            unsafe { (world_width(), world_height(), world_limits()) },
            (1920, 1080, 0)
        );
        log.push_str(&format!("{}\n", metrics(app)));
        snap(app, "review/J-1080p-High");
        let mut csv = String::from("elapsed_s,frame_ms\n");
        for (time, delta) in samples {
            csv.push_str(&format!("{time:.6},{:.6}\n", delta * 1000.));
        }
        fs::write("review/J-Frames.csv", csv).unwrap();
        app.bench_cfg = previous;
    }
    app.update(&back());
    app.update(&back());
    assert_eq!(app.page, Home);
    app.update(&click(210., 335.));
    assert_eq!(app.page, Loading);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Garden);
    assert!(app.loaded && has_resume());
    let press = |k| Input {
        k,
        ..Input::default()
    };
    assert!(app.walk.patrol.progress.third && app.walk.patrol.progress.ambush());
    app.enter = now() - 5.;
    snap(app, "10-Garden");
    let intro = app.walk.pos;
    app.update(&press(67));
    assert!(app.inspection.is_some());
    app.update(&click(165., 306.));
    assert_eq!(
        app.inspection.as_ref().unwrap().angle,
        std::f32::consts::FRAC_PI_2
    );
    app.update(&press(258));
    assert_eq!(app.walk.patrol.hp, 90.);
    app.update(&click(165., 422.));
    assert_eq!(app.inspection.as_ref().unwrap().zoom, 1.);
    snap(app, "52-Inspect");
    let mut restored = crate::roam::Walk::default();
    restored.resume();
    assert_eq!(restored.patrol.progress.hero, 1);
    assert_eq!(restored.pos, intro);
    app.update(&back());
    assert!(app.inspection.is_none() && app.page == Garden);
    app.update(&press(258));
    assert_eq!(app.walk.patrol.hp, 100.);
    let pad_back = Input {
        back: true,
        p: 6,
        ..Default::default()
    };
    app.garden_input(&pad_back, 0.02);
    assert!(app.walk.patrol.blocking && app.page == Garden);
    app.update(&press(77));
    app.update(&pad_back);
    assert!(!app.walk.map && app.page == Garden);
    app.update(&press(77));
    app.update(&key());
    assert!(!app.walk.map);
    assert_eq!(app.walk.pos.z, 23.);
    app.walk = crate::roam::Walk::new_game();
    app.hud = false;
    for (angle, zoom, name) in [
        (0., -0.48, "48-Back"),
        (0.25, -0.54, "49-Profile"),
        (0.50, -1.5, "50-Front"),
        (0.59, -0.85, "51-ThreeQuarter"),
    ] {
        app.walk.pos.yaw = std::f32::consts::TAU * angle;
        app.walk.patrol.progress.zoom = zoom;
        app.walk.update(&app.cfg, 1. / 60., 0, 0);
        assert_eq!(app.walk.patrol.progress.facing, 0.);
        assert_eq!((app.walk.pos.x, app.walk.pos.z), (intro.x, intro.z));
        snap(app, name);
    }
    app.walk.pos = intro;
    app.walk.patrol.progress.zoom = 0.;
    app.hud = true;
    app.walk.travel(0., -6.2);
    app.walk.update(&app.cfg, 0.016, 81, 0);
    assert_eq!(app.walk.patrol.guards[4].hp, 55.);
    for _ in 0..3 {
        app.walk.update(&app.cfg, 0.08, 0, 0);
    }
    assert_eq!(app.walk.patrol.guards[4].hp, 35.);
    app.walk.update(&app.cfg, 0.016, 500, 0);
    assert_eq!(app.walk.patrol.guards[4].hp, 0.);
    assert!(app.walk.patrol.progress.ambush());
    app.walk.travel(1.45, -1.0);
    for _ in 0..5 {
        app.walk.update(&app.cfg, 0.08, 0, 0);
    }
    app.walk.update(&app.cfg, 0.016, 500, 0);
    assert!(!app.walk.patrol.progress.ambush());
    assert!(app.walk.save());
    let mut check = crate::roam::Walk::default();
    check.resume();
    assert!(check.patrol.progress.third && check.patrol.progress.opening);
    assert!(!check.patrol.progress.ambush());
    assert!(check.patrol.guards[4..].iter().all(|g| g.hp == 0.));
    // At 5s the patrol has reached the starting spot and nobody is talking.
    // Exercise both camera paths with the same animation time and profile.
    let capture_scene = |name: &str, cfg: &Config| {
        assert!(cfg.draw_world(5.));
        let file = CString::new(name).unwrap();
        unsafe {
            ui_shot_start();
            world_present();
            ui_dump(file.as_ptr());
            ui_end();
        }
        fs::read(name).unwrap()
    };
    assert_eq!(crate::patrol::render(5., true, true), 0);
    let patrol = capture_scene("32-Benchmark-Clean.png", &app.cfg);
    app.walk = Default::default();
    app.walk.render();
    let game = capture_scene("33-Game-Clean.png", &app.cfg);
    assert!(
        patrol == game,
        "Patrol and player views differ at the bridge"
    );
    app.enter = now() - 5.;
    assert!(app.available && app.patrol_bench);
    app.hud = false;
    snap(app, "22-NoHUD");
    app.update(&press(84));
    assert!(app.walk.sunset);
    snap(app, "34-Game-Sunset");
    app.update(&press(84));
    assert!(!app.walk.sunset);
    app.cfg.set("motion", 0);
    app.hud = true;
    app.cfg.set("rt", 1);
    snap(app, "12-DetailShadows");
    app.cfg = app.saved.clone();
    if std::env::args().any(|a| a == "--review") {
        review::record(app, &a);
    }
    if std::env::args().any(|a| a == "--reel") {
        // Optional in-engine capture, using a private --verify profile and fixed time steps.
        fs::create_dir_all("reel").unwrap();
        let mut i = 0;
        let mut frame = |app: &mut App| {
            app.enter = now() - i as f32 / 24.;
            app.fade = 0.;
            app.capend = 0.;
            app.until = 0.;
            app.draw(&a);
            let path = CString::new(format!("reel/{i:04}.jpg")).unwrap();
            unsafe {
                ui_dump(path.as_ptr());
                ui_end();
            }
            i += 1;
        };
        let dt = 1. / 24.;
        app.cfg.set("counter", 0);
        app.walk = crate::roam::Walk::new_game();
        app.hud = false;
        for j in 0..192 {
            let u = j as f32 / 191.;
            let phase = u * u * (3. - 2. * u);
            app.walk.pos.yaw = phase * std::f32::consts::TAU;
            let near = (1. - (phase - 0.50).abs() * 3.8).max(0.);
            app.walk.patrol.progress.zoom = -0.49 - 1.01 * near * near * (3. - 2. * near);
            app.walk.update(&app.cfg, dt, 0, 0);
            frame(app);
        }
        app.walk.pos.yaw = 0.;
        for j in 0..96 {
            let u = j as f32 / 95.;
            let phase = u * u * (3. - 2. * u);
            app.walk.patrol.progress.facing = phase * std::f32::consts::TAU;
            app.walk.patrol.progress.zoom = -0.49 - 0.33 * (std::f32::consts::PI * u).sin();
            app.walk.update(&app.cfg, dt, 0, 0);
            frame(app);
        }
        app.hud = true;
        app.walk = crate::roam::Walk::new_game();
        for j in 0..168 {
            if (24..61).contains(&j) {
                app.walk.travel(0., -0.14);
            }
            let k = match j {
                57 => 81,
                71 | 83 | 95 | 107 | 119 => 500,
                _ => 0,
            };
            app.walk.update(&app.cfg, dt, k, 0);
            if (24..61).contains(&j) {
                app.walk.patrol.speed = 1.;
                app.walk.replay_step(j as f32 * 0.104);
            }
            frame(app);
        }
        app.walk = Default::default();
        app.walk.patrol.progress.third = true;
        assert!(app.walk.switch_hero());
        app.walk.interact(1);
        for _ in 0..48 {
            frame(app);
        }
        app.walk.story.close();
        assert!(app.walk.switch_hero());
        app.walk.interact(0);
        for _ in 0..36 {
            frame(app);
        }
        app.walk = Default::default();
        app.walk.patrol.progress.opening = true;
        app.walk.patrol.progress.met = 3;
        app.walk.patrol.progress.defeated = 48;
        app.walk.patrol.progress.third = true;
        app.walk.travel(0., -4.4);
        app.walk.pos.yaw = -0.056;
        for j in 0..60 {
            app.walk.travel(0., -0.14);
            app.walk.patrol.speed = 1.;
            app.walk.replay_step(j as f32 * 0.093);
            frame(app);
        }
        app.walk = Default::default();
        app.walk.travel(1.37, 0.);
        app.walk.travel(0., -19.7);
        app.walk.travel(-5.67, 0.);
        app.walk.pos.pitch = -0.23;
        for j in 0..65 {
            let g = app.walk.patrol.guards[0];
            if g.hp > 0. {
                app.walk.pos.yaw = (g.x - app.walk.pos.x).atan2(app.walk.pos.z - g.z);
            }
            app.walk.update(
                &app.cfg,
                dt,
                match j {
                    14 | 30 => 500,
                    42 => 81,
                    _ => 0,
                },
                0,
            );
            frame(app);
        }
        app.walk = Default::default();
        app.walk.travel(18.85, 0.);
        app.walk.travel(0., -5.4);
        app.walk.pos.pitch = -0.09;
        for j in 0..39 {
            if j < 29 {
                app.walk.travel(0., -0.055);
            }
            if j == 29 {
                assert!(app.walk.special());
            }
            app.walk
                .update(&app.cfg, dt, if j == 0 { 341 } else { 0 }, 0);
            frame(app);
        }
        app.walk = Default::default();
        app.walk.travel(1.37, 0.);
        app.walk.travel(0., -20.5);
        app.walk.travel(11.2, 0.);
        app.walk.travel(0., -5.2);
        assert!(crate::action::on_wall(app.walk.pos));
        app.walk.special();
        for j in 0..92 {
            if j >= 44 {
                let u = (j - 44) as f32 / 48.;
                app.walk.pos.yaw = std::f32::consts::PI * u * u * (3. - 2. * u);
            }
            app.walk.update(&app.cfg, dt, 0, 0);
            frame(app);
        }
        app.walk = Default::default();
        app.cfg = app.saved.clone();
    }
    // Turn through a full revolution at the same spot; the bridge must
    // give way to both banks and to the south gate.
    let start = app.walk.pos;
    let mut frames = Vec::new();
    for (i, name) in ["35-East", "36-South", "37-West"].iter().enumerate() {
        app.walk.pos.yaw = (i + 1) as f32 * std::f32::consts::FRAC_PI_2;
        snap(app, name);
        let frame = fs::read(format!("{name}.png")).unwrap();
        assert!(!frames.contains(&frame));
        frames.push(frame);
    }
    app.walk.pos = start;
    app.update(&press(86));
    assert!(app.walk.patrol.progress.third);
    app.walk.pos.yaw = std::f32::consts::PI;
    app.walk.pos.pitch = -0.07;
    app.walk.travel(0., 5.1);
    app.walk.patrol.speed = 1.;
    snap(app, "38-Run");
    app.walk.patrol.speed = 0.;
    snap(app, "39-Third");
    app.walk.travel(0., -5.1);
    app.walk.pos = start;
    app.update(&press(86));
    assert!(app.walk.patrol.progress.third);
    app.walk.pos.pitch = -0.24;
    app.walk.travel(1.37, 0.);
    app.walk.travel(0., -19.7);
    app.walk.travel(-5.67, 0.);
    app.walk.pos.yaw = 0.;
    let foe = app.walk.patrol.guards[0];
    app.walk.pos.yaw = (foe.x - app.walk.pos.x).atan2(app.walk.pos.z - foe.z);
    app.walk.update(&app.cfg, 0.016, 500, 0);
    assert_eq!(app.walk.patrol.guards[0].hp, 65.);
    app.walk.update(&app.cfg, 0.09, 0, 0);
    snap(app, "40-Strike");
    app.walk.update(&app.cfg, 0.016, 81, 0);
    assert_eq!(app.walk.patrol.progress.defeated, 1);
    for _ in 0..3 {
        app.walk.update(&app.cfg, 0.085, 0, 0);
    }
    snap(app, "41-Burst");
    app.walk.travel(16.8, 0.);
    app.walk.travel(0., -5.8);
    app.walk.pos.yaw = 0.;
    assert!(crate::action::on_wall(app.walk.pos));
    app.update(&press(70));
    for _ in 0..55 {
        app.walk.update(&app.cfg, 0.016, 0, 0);
    }
    assert!(app.walk.patrol.climb > 0.);
    snap(app, "42-Climb");
    for _ in 0..60 {
        app.walk.update(&app.cfg, 0.016, 0, 0);
    }
    assert!(app.walk.patrol.progress.roof);
    app.walk.pos.yaw = std::f32::consts::PI;
    snap(app, "43-Roof");
    app.walk.travel(0., -1.8);
    app.update(&press(70));
    assert!(app.walk.patrol.progress.intel);
    assert!(app.walk.save());
    let mut restored = crate::roam::Walk::default();
    restored.resume();
    assert!(
        restored.patrol.progress.roof
            && restored.patrol.progress.intel
            && restored.patrol.progress.defeated == 1
    );
    app.update(&press(70));
    assert!(!app.walk.patrol.progress.roof);
    app.walk = Default::default();
    app.walk.travel(18.85, 0.);
    app.walk.travel(0., -5.4);
    app.walk.pos.yaw = 0.;
    app.walk.update(&app.cfg, 0.016, 341, 0);
    for _ in 0..24 {
        app.walk.update(&app.cfg, 0.016, 0, 0);
    }
    assert_eq!(app.walk.patrol.sneak(app.walk.pos), Some(2));
    app.walk.pos.pitch = -0.09;
    snap(app, "44-Stealth");
    app.update(&press(70));
    assert_eq!(app.walk.patrol.progress.defeated, 4);
    app.walk = Default::default();
    app.save_walk();
    app.walk.zoom(-1);
    assert!(app.walk.patrol.progress.third);
    for _ in 0..6 {
        app.walk.zoom(1);
    }
    assert!(app.walk.patrol.progress.third);
    app.walk.travel(18.85, 0.);
    app.walk.travel(0., -5.4);
    assert_eq!(app.walk.patrol.progress.zoom, -1.5);
    app.walk.patrol.guards[2].alert = 1.;
    app.walk.patrol.guards[2].wind = 0.055;
    app.walk.update(&app.cfg, 0.07, 342, 0);
    assert!(app.walk.patrol.hp == 100. && app.walk.patrol.counter > 0.);
    app.walk.patrol = Default::default();
    app.walk.patrol.guards[2].alert = 1.;
    app.walk.patrol.guards[2].wind = 0.055;
    app.walk.update(&app.cfg, 0.07, 0, 0);
    assert_eq!(app.walk.patrol.hp, 84.);
    app.walk.patrol.damage = 0.;
    app.walk.patrol.guards[2].wind = 0.035;
    app.walk.update(&app.cfg, 0.05, 82, 0);
    assert_eq!(app.walk.patrol.hp, 84.);
    assert!(app.walk.patrol.stamina < 80.);
    app.walk.patrol.dash = 0.;
    app.walk.patrol.hp = 1.;
    app.walk.patrol.guards[2].wind = 0.035;
    app.walk.update(&app.cfg, 0.05, 0, 0);
    assert_eq!(app.walk.pos, Default::default());
    assert_eq!(app.walk.patrol.hp, 100.);
    app.walk = Default::default();
    // Follow a continuous route. Every step passes through the same collision
    // resolver as keyboard and stick movement, with no teleport between stops.
    let walk_to = |app: &mut App, x: f32, z: f32| {
        let p = app.walk.pos;
        app.walk.travel(x - p.x, z - p.z);
        let got = app.walk.pos;
        assert!(
            (got.x - x).hypot(got.z - z) < 0.03,
            "Blocked going from {p:?} to {x}, {z}: {got:?}"
        );
    };
    let face = |app: &mut App, i: usize| {
        let (x, z, _) = crate::roam_story::POINTS[i];
        let p = &mut app.walk.pos;
        p.yaw = (x - p.x).atan2(p.z - z);
        assert_eq!(
            app.walk.nearest(),
            Some(i),
            "Looking at point {i} from {p:?}",
            p = app.walk.pos
        );
    };
    let use_at = |app: &mut App, i| {
        face(app, i);
        app.update(&press(70));
    };
    app.update(&press(77));
    assert!(app.walk.map);
    snap(app, "26-Map");
    app.update(&back());
    use_at(app, 0);
    assert_eq!(app.walk.story.dialog().unwrap().0, "Муцуми");
    app.update(&Input {
        h: 1,
        ..Input::default()
    });
    assert_eq!(app.walk.story.dialog().unwrap().3, 1);
    app.update(&key());
    app.update(&back());
    app.update(&press(258));
    assert_eq!(app.walk.patrol.progress.hero, 1);
    face(app, 1);
    app.update(&press(69));
    assert_eq!(app.walk.story.dialog().unwrap().0, "Тайё");
    assert_eq!(app.walk.patrol.progress.met, 3);
    snap(app, "27-Talk");
    app.update(&back());
    app.update(&press(258));
    assert_eq!(app.walk.patrol.progress.hero, 0);
    // The old player stand-in must never block either playable hero.
    for _ in 0..2 {
        walk_to(app, -0.56, 7.);
        walk_to(app, -0.56, 3.6);
        walk_to(app, -0.56, 7.);
        app.update(&press(258));
    }
    walk_to(app, 1.22, 7.);
    walk_to(app, 1.22, 3.6);
    walk_to(app, 0., 0.);
    app.walk.travel(6., 0.);
    assert!((1.7..=1.83).contains(&app.walk.pos.x));
    walk_to(app, 0., 0.);
    app.walk.pos.yaw = 0.;
    app.walk.pos.pitch = 0.02;
    snap(app, "28-Bridge");
    let before = app.walk.patrol.progress;
    app.walk.patrol.progress.opening = true;
    app.walk.patrol.progress.defeated |= 48;
    app.walk.patrol.progress.third = true;
    app.walk.pos.yaw = -0.056;
    app.walk.pos.pitch = -0.017;
    snap(app, "45-BridgeIdle");
    app.walk.pos.pitch = 0.028;
    app.walk.travel(0., -1.17);
    app.walk.patrol.speed = 1.;
    app.walk.replay_step(0.25);
    snap(app, "46-BridgeWalk");
    app.walk.travel(0., -1.05);
    app.walk.replay_step(0.75);
    snap(app, "47-BridgePace");
    app.walk.patrol.progress = before;
    app.walk.pos.yaw = 0.;
    app.walk.pos.pitch = 0.02;
    app.walk.patrol.speed = 0.;
    app.walk.travel(0., 2.22);
    app.walk.travel(0., -22.);
    assert!((-17.60..-17.45).contains(&app.walk.pos.z));
    use_at(app, 5);
    assert!(app.walk.modal() && app.walk.story.flags == 0);
    app.update(&back());
    walk_to(app, 0., -11.);
    walk_to(app, -16., -11.);
    walk_to(app, -16., -10.);
    walk_to(app, -20., -10.);
    face(app, 2);
    snap(app, "29-Pavilion");
    use_at(app, 2);
    assert_eq!(app.walk.story.flags, 1);
    walk_to(app, -16., -10.);
    walk_to(app, -16., -12.);
    walk_to(app, 0., -12.);
    walk_to(app, 18., -12.);
    use_at(app, 3);
    assert_eq!(app.walk.story.flags, 3);
    walk_to(app, 19., -10.);
    walk_to(app, 19., 6.);
    walk_to(app, 21., 6.);
    use_at(app, 9);
    assert!(app.walk.modal());
    app.update(&back());
    walk_to(app, 19., 6.);
    walk_to(app, 19., 21.6);
    walk_to(app, 15.4, 21.6);
    use_at(app, 4);
    assert_eq!(app.walk.story.flags, 7);
    walk_to(app, 19., 21.6);
    walk_to(app, 19., 12.);
    walk_to(app, 0., 12.);
    walk_to(app, -8., 12.);
    walk_to(app, -8., 10.7);
    use_at(app, 7);
    assert!(app.walk.modal());
    app.update(&back());
    walk_to(app, -8., 12.);
    walk_to(app, -19., 12.);
    walk_to(app, -19., 18.);
    use_at(app, 8);
    assert!(app.walk.modal());
    app.update(&back());
    walk_to(app, -19., 12.);
    walk_to(app, 1.24, 12.);
    walk_to(app, 1.24, 2.);
    walk_to(app, 0., -16.);
    use_at(app, 5);
    assert_eq!(app.walk.story.flags, 15);
    walk_to(app, 0., -22.);
    app.walk.pos.pitch = -0.26;
    face(app, 6);
    snap(app, "30-Mansion");
    use_at(app, 6);
    assert_eq!(app.walk.story.flags, 31);
    app.update(&back());
    let saved_pos = app.walk.pos;
    // Interrupt a benchmark opened via settings and return to the same place.
    app.update(&key());
    app.update(&click(130., 309.));
    app.cfg.set("bench_quality", 1);
    app.update(&key());
    assert!(app.bench_cfg == app.cfg);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Bench);
    app.update(&back());
    assert_eq!(app.page, Prefs);
    app.cfg = app.saved.clone();
    app.update(&back());
    assert!(app.page == Garden && app.patrol_bench && app.available && !app.bench);
    assert_eq!(app.walk.pos, saved_pos);
    snap(app, "25-Return");
    app.update(&back());
    assert_eq!(app.page, Home);
    snap(app, "14-Continue");
    app.update(&press(78));
    assert_eq!(app.dialog, Some(NewGame));
    app.update(&back());
    assert!(app.dialog.is_none());
    app.update(&key());
    assert_eq!(app.page, Loading);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.page, Garden);
    assert_eq!(app.walk.pos, saved_pos);
    assert_eq!(app.walk.story.flags, 31);
    walk_to(app, 0., 3.);
    walk_to(app, -1.26, 3.);
    walk_to(app, -1.26, 7.);
    walk_to(app, 0., 7.);
    use_at(app, 0);
    assert_eq!(app.walk.story.dialog().unwrap().0, "Муцуми");
    app.update(&back());
    assert_eq!(app.walk.story.flags, 127);
    app.update(&press(258));
    use_at(app, 1);
    assert_eq!(app.walk.story.dialog().unwrap().0, "Тайё");
    app.update(&back());
    snap(app, "31-Finish");
    app.update(&back());
    app.update(&press(78));
    app.update(&click(780., 487.));
    assert_eq!(app.page, Loading);
    app.enter = now() - 3.;
    app.update(&Input::default());
    assert_eq!(app.walk.story.flags, 0);
    assert_eq!(app.walk.pos, intro);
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
    legacy.values.remove("1_lock");
    legacy.set("1_camera", 1);
    legacy.set("fx", 0);
    legacy.set("volume", 31);
    write("settings.json", &legacy).unwrap();
    let upgraded = Config::read(&app.all, false);
    assert_eq!((upgraded.v("1_camera"), upgraded.v("1_lock")), (0, 1));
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
    fs::write("verified.txt", format!("{log}Opening: companion follow-up, two intruders, victory and save/resume passed.\n360 degree camera: both banks, gate, third person, inspection, party switch, map travel, parry, wheel zoom, combat, dodge, respawn, stealth, climb, rooftop save and return passed.\n3D: idle orbit preserves facing and position; benchmark and player frames match at 5 s without HUD; sunset toggle passed.\nGarden: 10 interactions, 3 seals, door, letter, both characters, save/resume and new game passed.\n")).unwrap();
}
