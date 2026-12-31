use super::ffi::*;
use serde::{Deserialize, Serialize};
use std::{collections::BTreeMap, fs, io, path::PathBuf};
pub const TABS: [(&str, i32); 7] = [
    ("Экран", 5),
    ("Графика", 6),
    ("Производительность", 7),
    ("Звук и озвучка", 8),
    ("Управление", 2),
    ("Геймпад", 9),
    ("Доступность", 10),
];
pub const FPS: [i32; 10] = [0, 30, 40, 45, 60, 75, 90, 120, 144, 165];
pub const QUALITY: &str = "Низкое|Среднее|Высокое|Максимум";
pub const PLUS: &str = "Выкл.|Низкое|Среднее|Высокое|Максимум";
pub const UNAV: &str = "Недоступно";
pub const PM: [&str; 5] = ["Низкое", "Среднее", "Высокое", "Максимум", "Своё"];
pub const BIND: [(&str, &str, i32, i32); 20] = [
    ("accept", "Подтвердить", 257, 7),
    ("back", "Назад", 256, 6),
    ("up", "Вверх", 265, 1),
    ("down", "Вниз", 264, 3),
    ("left", "Влево", 263, 4),
    ("right", "Вправо", 262, 2),
    ("apply", "Применить", 294, 5),
    ("reset", "Сбросить раздел", 295, 8),
    ("prev", "Предыдущий раздел", 81, 9),
    ("next", "Следующий раздел", 69, 11),
    ("forward", "Движение вперёд", 87, 0),
    ("reverse", "Движение назад", 83, 0),
    ("ml", "Шаг влево", 65, 0),
    ("mr", "Шаг вправо", 68, 0),
    ("run", "Бег", 340, 16),
    ("crouch", "Присесть", 341, 17),
    ("jump", "Прыжок", 32, 7),
    ("use", "Взаимодействие", 70, 8),
    ("attack", "Атака", 500, 12),
    ("aim", "Прицел", 501, 10),
];
pub fn keyname(k: i32, pad: bool) -> String {
    if pad {
        return [
            "—",
            "Крест. вверх",
            "Крест. вправо",
            "Крест. вниз",
            "Крест. влево",
            "Y",
            "B",
            "A",
            "X",
            "LB",
            "LT",
            "RB",
            "RT",
            "View",
            "Guide",
            "Menu",
            "LS",
            "RS",
        ]
        .get(k as usize)
        .unwrap_or(&"—")
        .to_string();
    }
    match k {
        32 => "Пробел",
        256 => "Esc",
        257 => "Enter",
        258 => "Tab",
        259 => "Backspace",
        260 => "Ins",
        261 => "Del",
        262 => "Вправо",
        263 => "Влево",
        264 => "Вниз",
        265 => "Вверх",
        266 => "PgUp",
        267 => "PgDn",
        268 => "Home",
        269 => "End",
        280 => "Caps Lock",
        281 => "Scroll Lock",
        282 => "Num Lock",
        283 => "Prt Sc",
        284 => "Pause",
        340 => "Shift",
        341 => "Ctrl",
        342 => "Alt",
        343 => {
            if cfg!(target_os = "macos") {
                "Cmd"
            } else if cfg!(windows) {
                "Win"
            } else {
                "Super"
            }
        }
        344 => "R Shift",
        345 => "R Ctrl",
        346 => "R Alt",
        347 => {
            if cfg!(target_os = "macos") {
                "R Cmd"
            } else if cfg!(windows) {
                "R Win"
            } else {
                "R Super"
            }
        }
        348 => "Menu",
        500 => "ЛКМ",
        501 => "ПКМ",
        502 => "СКМ",
        503 => "Мышь 4",
        504 => "Мышь 5",
        505 => "Мышь 6",
        506 => "Мышь 7",
        33..=96 => return (k as u8 as char).to_string(),
        290..=314 => return format!("F{}", k - 289),
        320..=329 => return format!("Num {}", k - 320),
        330..=336 => {
            return format!(
                "Num {}",
                [".", "/", "*", "-", "+", "Enter", "="][(k - 330) as usize]
            )
        }
        _ => return format!("Код {k}"),
    }
    .into()
}
#[derive(Clone, Debug)]
pub struct Row {
    pub k: String,
    pub title: String,
    pub help: &'static str,
    pub init: i32,
    pub lo: i32,
    pub hi: i32,
    pub step: i32,
    pub choices: &'static str,
    pub unit: &'static str,
}
impl Row {
    pub fn bind(&self) -> bool {
        self.choices == "key" || self.choices == "pad"
    }
    pub fn action(&self) -> bool {
        self.choices == "act"
    }
    pub fn slider(&self) -> bool {
        self.choices.is_empty()
    }
    pub fn value(&self, v: i32) -> String {
        match self.choices {
            "key" | "pad" => keyname(v, self.choices == "pad"),
            "act" => "Запустить".into(),
            "device" => device(v),
            "monitor" => format!("{}  ·  {}", v + 1, monitor(v)),
            "mode" => unsafe {
                let size = format!("{} × {}", ds_width(v), ds_height(v));
                if ds_hz(v) > 0 {
                    format!("{size}  ·  {} Гц", ds_hz(v))
                } else {
                    size
                }
            },
            "" => format!("{v}{}", self.unit),
            s => s.split('|').nth(v as usize).unwrap_or("—").to_string(),
        }
    }
}
fn r(k: &str, title: &str, init: i32, choices: &'static str, help: &'static str) -> Row {
    Row {
        k: k.into(),
        title: title.into(),
        help,
        init,
        lo: 0,
        hi: choices.split('|').count() as i32 - 1,
        step: 1,
        choices,
        unit: "",
    }
}
fn bar(
    k: &str,
    t: &str,
    init: i32,
    lo: i32,
    hi: i32,
    step: i32,
    unit: &'static str,
    h: &'static str,
) -> Row {
    Row {
        lo,
        hi,
        step,
        unit,
        ..r(k, t, init, "", h)
    }
}
fn on(k: &str, t: &str, init: i32, h: &'static str) -> Row {
    r(k, t, init, "Выкл.|Вкл.", h)
}
pub fn catalogue() -> Vec<Vec<Row>> {
    let mut pages=vec![vec![
 r("mode","Режим экрана",1,"В окне|Без рамки|Полноэкранный","Полноэкранный режим меняет разрешение монитора. В окне размер ограничен рабочей областью."),
 Row{hi:unsafe{ds_count()-1},..r("res","Разрешение и частота",unsafe{ds_desktop()},"mode","В режиме без рамки это размер 3D-кадра. Частоту рабочего стола меняет только полноэкранный режим.")},
 Row{hi:unsafe{ds_monitor_count()-1},..r("monitor","Монитор",unsafe{ds_monitor_current()},"monitor","Выберите экран, затем разрешение и частоту. Окно переместится после применения настроек.")},
 on("sync","Вертикальная синхронизация",1,"Убирает разрывы изображения. Может увеличивать задержку управления."),
 r("cap","Ограничение FPS",4,"Без лимита|30 FPS|40 FPS|45 FPS|60 FPS|75 FPS|90 FPS|120 FPS|144 FPS|165 FPS","Лимит кадров в секунду. На время измерения производительности ограничения снимаются."),
 bar("brightness","Яркость",100,50,150,5,"%","Яркость сада. 100 % соответствует исходному освещению сцены."),
 bar("saturation","Насыщенность",100,0,150,5,"%","Интенсивность цветов 3D-сцены. При нуле изображение становится монохромным."),
 bar("fov","Поле зрения",55,45,90,1,"°","Вертикальный угол обзора камеры в саду. Большой угол открывает больше пространства."),
 on("counter","Счётчик FPS",0,"Показывает текущую частоту кадров и время кадра в правом верхнем углу."),
 ],vec![
 r("preset","Общее качество",2,"Низкое|Среднее|Высокое|Максимум|Своё","Профиль меняет все параметры качества сразу. Ручная правка включает профиль «Своё»."),
 r("tex","Текстуры",2,QUALITY,"Детализация процедурных поверхностей дерева, камня и земли."),
 r("shadow","Тени",3,PLUS,"Мягкость и детализация теней под деревьями и постройками."),
 r("reflect","Отражения",3,PLUS,"Детализация отражений на пруду: от берега и моста до дальнего пейзажа."),
 r("shader","Шейдеры",2,QUALITY,"Сложность освещения, объём неба и нюансы поверхности воды."),
 r("distance","Дальность прорисовки",2,QUALITY,"Количество дальних объектов и слоёв пейзажа."),
 r("foliage","Растительность",2,QUALITY,"Число деревьев и плотность крон сакуры."),
 r("effects","Эффекты",2,QUALITY,"Свечение фонарей, частицы и лепестки в саду."),
 r("aa","Сглаживание",1,"Выкл.|FXAA|FXAA усиленное","Сглаживает ступеньки на границах объектов после рендера."),
 r("bloom","Свечение",2,"Выкл.|Слабое|Среднее|Сильное","Ореолы вокруг ярких участков закатного неба и фонарей."),
 r("vign","Виньетка",1,"Выкл.|Слабая|Средняя|Сильная","Затемняет края кадра, сохраняя яркость в центре."),
 r("grain","Плёночное зерно",0,"Выкл.|Слабое|Среднее|Сильное","Добавляет мелкую зернистость поверх финального изображения."),
 on("rt","Трассировка лучей: тени",0,"Лучи к солнцу проверяют перекрытие света в саду. Расчёт в шейдере без DXR. Включите тени для сравнения."),
 r("pt","Трассировка пути",0,UNAV,"Полная трассировка освещения не реализована в текущем рендерере OpenGL."),
 ],vec![
 r("bench","Тест производительности",0,"act","12 секунд в саду без V-Sync и лимита FPS. Используются выбранные параметры. Выход по Esc."),
 bar("scale","Масштаб рендера",100,50,150,5,"%","Внутреннее разрешение сада. Повышение улучшает детали, но увеличивает нагрузку на видеокарту."),
 r("filter","Масштабирование",1,"Ближайший пиксель|Билинейное|Бикубическое","Фильтр пересчёта кадра при изменении масштаба. Интерфейс выводится отдельно."),
 bar("sharp","Резкость",20,0,100,5,"%","Усиливает локальные границы объектов после сглаживания."),
 on("eco","Экономия в фоне",1,"Пока окно не в фокусе, частота кадров ограничена до 15 FPS."),
 r("dlss","NVIDIA DLSS 5",0,UNAV,"Для DLSS 5 нет интеграции в этом рендерере. Доступны ручной масштаб рендера и резкость."),
 r("fsr","AMD FSR",0,UNAV,"Библиотека FSR не подключена. Бикубическое масштабирование доступно на любой поддерживаемой видеокарте."),
 r("xess","Intel XeSS",0,UNAV,"Поддержка библиотеки Intel XeSS в данной версии отсутствует."),
 r("framegen","Генерация кадров",0,UNAV,"Здесь выводятся только отрисованные кадры. Генерация промежуточных кадров не подключена."),
 r("reflex","NVIDIA Reflex",0,UNAV,"Этот рендерер не использует SDK NVIDIA Reflex."),
 ],vec![
 bar("master","Общая громкость",80,0,100,1,"%","Громкость всех звуков игры. Изменения можно услышать сразу."),
 bar("music","Музыка",48,0,100,1,"%","Фоновая композиция меню и сада."),
 bar("fx","Звуковые эффекты",82,0,100,1,"%","Звуки загрузки, сохранения, уведомлений и событий в сценах."),
 bar("ambience","Звуки окружения",55,0,100,1,"%","Ветер и птицы в саду. Выберите эту строку, чтобы послушать фон."),
 bar("interaction","Взаимодействия",82,0,100,1,"%","Подтверждение выбора, открытие окон и возврат назад."),
 bar("ui","Навигация по меню",82,0,100,1,"%","Звук при наведении, перемещении по списку и изменении параметров."),
 bar("speech","Озвучка диалогов и анимаций",80,0,100,1,"%","Реплики в сценах. Не зависит от озвучки меню. Для проверки запустите тестовую сцену."),
 bar("volume","Озвучка меню",80,0,100,1,"%","Громкость голосовых подсказок и пробы голоса. Не меняет громкость диалогов."),
 r("preview","Тест звука и субтитров",0,"act","Диалог и анимация с двумя голосами, музыкой и звуками сада. Настройки субтитров — в разделе «Доступность»."),
 on("narrate","ИИ-озвучка меню",1,"Русские реплики воспроизводятся при открытии разделов и выборе пунктов меню."),
 r("voice","Голос меню",2,"Денис|Дмитрий|Екатерина","Три нейроголоса. Реплики синтезированы заранее и доступны без интернета."),
 r("sample","Прослушать голос",0,"act","Прослушать тестовую фразу выбранным голосом, даже если озвучка меню отключена."),
 Row{hi:unsafe{mix_count()},..r("device","Устройство вывода",0,"device","Системный выход для музыки, эффектов и речи. Переключается при применении.")},
 on("duck","Приглушать музыку",1,"Плавно уменьшает громкость музыки во время речи."),
 r("range","Динамический диапазон",0,"Обычный|Ночной|Широкий","Ночной режим уменьшает перепады громкости. Широкий сохраняет контраст звуков."),
 on("mute","Без звука в фоне",1,"При переключении в другое окно все звуки игры затихают."),
 ],
 vec![
 bar("mouse","Чувствительность мыши",50,1,100,1,"%","Влияет на параллакс фона меню. Профиль камеры сохранится для игрового режима."),
 on("invx","Инверсия по горизонтали",0,"Меняет направление параллакса мыши и горизонтальной оси камеры."),
 on("invy","Инверсия по вертикали",0,"Меняет направление параллакса мыши и вертикальной оси камеры."),
 bar("smooth","Сглаживание",30,0,100,5,"%","Скорость отклика фона на движение мыши."),
 on("shake","Тряска камеры",1,"Резерв для игровых сцен. Движение камеры в саду отключается в разделе «Доступность»."),
 r("sprint","Режим бега",0,"Удержание|Переключение","Параметр профиля для будущего игрового режима."),
 r("sneak","Режим приседания",1,"Удержание|Переключение","Параметр профиля для будущего игрового режима."),
 ],vec![
 bar("dead","Мёртвая зона",18,5,80,1,"%","Порог отклонения левого стика при навигации по интерфейсу."),
 bar("stick","Чувствительность стика",55,1,100,1,"%","Скорость повторения при удержании направления на левом стике."),
 on("flip","Инверсия оси Y",0,"Вертикальная ось правого стика меняет направление параллакса."),
 ],vec![
 on("subs","Субтитры меню",1,"Выводит текст голосовых подсказок меню, в том числе при отключённой озвучке."),
 on("subdialog","Субтитры в диалогах",1,"Текст бесед, даже если громкость речи равна нулю. Для анимаций есть отдельная настройка."),
 on("subscene","Субтитры в анимациях",1,"Текст реплик в анимационных сценах. Работает независимо от субтитров в диалогах."),
 on("subnames","Имена говорящих",1,"Подписывать реплики в диалогах и анимациях."),
 on("subsounds","Описания звуков",0,"Показывать значимые звуки в скобках в сценах с включёнными субтитрами и при загрузке."),
 r("subsize","Размер субтитров",1,"Мелкий|Обычный|Крупный|Очень крупный","Размер текста в меню, диалогах и анимациях."),
 r("subbg","Фон субтитров",2,"Без фона|Полупрозрачный|Тёмный|Непрозрачный","Плотность фона под субтитрами во всех режимах."),
 r("subcolor","Цвет субтитров",0,"Белый|Жёлтый|Голубой","Цвет текста реплик. Имена выделены отдельно."),
 r("preview","Тест звука и субтитров",0,"act","Первая часть — диалог, вторая — анимация. Проверить можно до сохранения настроек. Esc — назад."),
 on("contrast","Высокий контраст",0,"Усиливает затемнение фона и контраст невыбранных строк."),
 r("color","Коррекция цветов",0,"Без фильтра|Протанопия|Дейтеранопия|Тританопия|Монохром","Цветовая коррекция изображения в саду."),
 on("motion","Анимации",1,"Движение камеры, фонового изображения, лепестков и анимации переходов."),
 on("petals","Лепестки в меню",1,"Показывает летящие лепестки на заставке и в главном меню."),
 on("intro","Стартовый экран",1,"При следующем запуске можно сразу открыть меню, минуя заставку."),
 ]];
    for p in 0..2 {
        for (i, (k, t, key, button)) in BIND.iter().enumerate() {
            if p == 1 && *button == 0 {
                continue;
            }
            let mut a = r(
                &format!("{p}_{k}"),
                t,
                if p == 1 { *button } else { *key },
                if p == 1 { "pad" } else { "key" },
                if i < 10 {
                    "Назначение для интерфейса. При совпадении две кнопки поменяются местами. Esc всегда возвращает назад."
                } else {
                    "Раскладка для будущего игрового режима. Действия сохраняются в профиле, геймплей пока отключён."
                },
            );
            a.hi = if p == 1 { 17 } else { 506 };
            a.lo = 1;
            pages[4 + p].push(a)
        }
    }
    pages
}
#[derive(Default, Clone, PartialEq, Serialize, Deserialize)]
pub struct Config {
    pub values: BTreeMap<String, i32>,
    #[serde(default)]
    pub display: [i32; 3],
}
impl Config {
    pub fn v(&self, k: &str) -> i32 {
        self.values.get(k).copied().unwrap_or(0)
    }
    pub fn set(&mut self, k: &str, v: i32) {
        self.values.insert(k.to_string(), v);
    }
    pub fn defaults(p: &[Vec<Row>]) -> Self {
        let mut cfg = Self::default();
        for row in p.iter().flatten() {
            if !row.action() && row.choices != UNAV {
                cfg.set(&row.k, row.init)
            }
        }
        cfg.remember();
        cfg
    }
    pub fn remember(&mut self) {
        let n = self.v("res");
        self.display = unsafe { [ds_width(n), ds_height(n), ds_hz(n)] };
    }
    // A resolution index is valid only in the catalogue of its monitor.
    pub fn select_display(&mut self, index: i32, desired: [i32; 3]) -> bool {
        unsafe {
            if ds_select_monitor(index) == 0 {
                return false;
            }
            let mode = (0..ds_count())
                .find(|&i| [ds_width(i), ds_height(i), ds_hz(i)] == desired)
                .unwrap_or(ds_desktop());
            self.set("monitor", index);
            self.set("res", mode);
            self.remember();
            true
        }
    }
    pub fn safe_window(&mut self) {
        self.set("mode", 0);
        if !self.select_display(0, [0; 3]) {
            self.set("monitor", unsafe { ds_monitor_current() });
            self.set("res", unsafe { ds_desktop() });
            self.remember();
        }
        unsafe {
            ds_apply(0, self.v("res"));
        }
    }
    pub fn read(p: &[Vec<Row>], software: bool) -> Self {
        let mut c = Self::defaults(p);
        if let Some(s) = fs::read(dir().join("settings.json"))
            .ok()
            .and_then(|b| serde_json::from_slice::<Self>(&b).ok())
        {
            for row in p.iter().flatten() {
                if let Some(&v) = s.values.get(&row.k) {
                    if v >= row.lo && v <= row.hi && c.values.contains_key(&row.k) {
                        c.set(&row.k, v)
                    }
                }
            }
            // Preserve old mute and gain choices when upgrading from the combined channels.
            for (key, old) in [("ui", "fx"), ("interaction", "fx"), ("speech", "volume")] {
                if !s.values.contains_key(key) {
                    c.set(key, c.v(old));
                }
            }
            if !s.values.contains_key("ambience") && c.v("fx") == 0 {
                c.set("ambience", 0);
            }
            if !c.select_display(c.v("monitor"), s.display) {
                c.set("monitor", unsafe { ds_monitor_current() });
                c.set("res", unsafe { ds_desktop() });
                c.remember();
            }
        } else if software {
            // Only seed new profiles. Never override a saved choice on GPU changes.
            c.set("preset", 0);
            c.apply_preset(0);
            c.set("scale", 50);
            c.set("cap", 1);
            if let Some(i) = (0..unsafe { ds_count() })
                .find(|&i| unsafe { ds_width(i) == 1280 && ds_height(i) == 720 })
            {
                c.set("res", i);
                c.remember();
            }
        }
        c
    }
    pub fn adjust(&mut self, r: &Row, dir: i32) {
        if r.bind() || r.action() || r.choices == UNAV {
            return;
        }
        let old = self.v(&r.k);
        let mut v = old + dir * r.step;
        if r.slider() {
            v = v.clamp(r.lo, r.hi)
        } else if v > r.hi {
            v = r.lo
        } else if v < r.lo {
            v = r.hi
        }
        self.set(&r.k, v);
        if r.k == "res" || r.k == "mode" {
            unsafe {
                if self.v("mode") == 2 {
                    let mut idx = self.v("res");
                    if r.k == "mode" && ds_hz(idx) == 0 {
                        idx = ds_desktop()
                    }
                    for _ in 0..ds_count() {
                        if ds_hz(idx) > 0 || idx == ds_desktop() {
                            break;
                        }
                        idx = (idx + dir).rem_euclid(ds_count())
                    }
                    self.set("res", idx)
                }
            }
            self.remember()
        }
        if r.k == "preset" && v < 4 {
            self.apply_preset(v);
        }
    }
    fn apply_preset(&mut self, v: i32) {
        for k in ["tex", "shader", "distance", "foliage", "effects", "bloom"] {
            self.set(k, v)
        }
        for k in ["shadow", "reflect"] {
            self.set(k, if v == 0 { 0 } else { v + 1 })
        }
        self.set("aa", [0, 1, 1, 2][v as usize]);
        self.set("vign", if v > 0 { 1 } else { 0 });
        self.set("grain", 0);
        self.set("rt", if v == 3 { 1 } else { 0 });
    }
    pub fn rebind(&mut self, k: &str, val: i32) -> bool {
        let p = k.starts_with('1') as i32;
        if (p == 0
            && (!(32..=348).contains(&val) && !(500..=506).contains(&val)
                || val == 256 && k != "0_back"
                || val >= 500 && BIND[..10].iter().any(|(a, _, _, _)| k == format!("0_{a}"))))
            || p == 1 && (!(1..=17).contains(&val) || val == 14)
        {
            return false;
        }
        let old = self.v(k);
        let offset = if BIND[..10]
            .iter()
            .any(|(a, _, _, _)| k == format!("{p}_{a}"))
        {
            0
        } else {
            10
        };
        for (name, _, _, _) in &BIND[offset..offset + 10] {
            let other = format!("{p}_{name}");
            if self.v(&other) == val {
                self.set(&other, old)
            }
        }
        self.set(k, val);
        true
    }
    pub fn press(&self, i: usize) -> bool {
        let k = BIND[i].0;
        hit(self.v(&format!("0_{k}"))) || pad(self.v(&format!("1_{k}")))
    }
    pub fn key(&self, i: usize, p: bool) -> String {
        keyname(self.v(&format!("{}_{}", p as i32, BIND[i].0)), p)
    }
    pub fn audio(&self, focused: bool, ambient: bool) {
        let v = |s| self.v(s) as f32 / 100.;
        let gains = [
            v("music"),
            v("fx"),
            v("interaction"),
            v("ui"),
            v("volume"),
            v("speech"),
            if ambient { v("ambience") } else { 0. },
        ];
        unsafe {
            mix_levels(
                if !focused && self.v("mute") == 1 {
                    0.
                } else {
                    v("master")
                },
                &gains,
                self.v("duck"),
                self.v("range"),
            )
        }
    }
    pub fn render_size(&self) -> (i32, i32) {
        let scale = self.v("scale") as f32 / 100.;
        let [w, h, _] = self.display;
        let aspect = unsafe { GetScreenWidth() as f32 / GetScreenHeight().max(1) as f32 };
        let height = (h as f32).min(w as f32 / aspect) * scale;
        let height = height.min(4320.).min(7680. / aspect);
        ((height * aspect).round() as i32, height.round() as i32)
    }
    pub fn draw_world(&self, t: f32) -> bool {
        let (w, h) = self.render_size();
        let mut p = [
            "fov",
            "tex",
            "shadow",
            "reflect",
            "shader",
            "distance",
            "foliage",
            "effects",
            "motion",
            "aa",
            "bloom",
            "vign",
            "sharp",
            "brightness",
            "saturation",
            "color",
            "grain",
            "filter",
        ]
        .map(|k| self.v(k));
        p[2] -= 1;
        p[3] -= 1;
        unsafe {
            garden_rt(self.v("rt"));
            world_render(t, w, h, p.as_ptr()) != 0
        }
    }
}
pub fn dir() -> PathBuf {
    if std::env::args().any(|a| a == "--verify") {
        return PathBuf::from(format!("verify-profile-{}", std::process::id()));
    }
    let absolute = |name| {
        std::env::var_os(name)
            .map(PathBuf::from)
            .filter(|p| p.is_absolute())
    };
    #[cfg(windows)]
    let base = absolute("LOCALAPPDATA");
    #[cfg(target_os = "macos")]
    let base = absolute("HOME").map(|p| p.join("Library/Application Support"));
    #[cfg(target_os = "linux")]
    let base = absolute("XDG_CONFIG_HOME").or_else(|| absolute("HOME").map(|p| p.join(".config")));
    base.unwrap_or_else(std::env::temp_dir).join("YozakuraPC")
}
pub fn write(name: &str, c: &impl Serialize) -> io::Result<()> {
    let d = dir();
    fs::create_dir_all(&d)?;
    let tmp = d.join(format!("{}.{}.tmp", name, std::process::id()));
    let mut f = fs::File::create(&tmp)?;
    serde_json::to_writer_pretty(&mut f, c)?;
    f.sync_all()?;
    drop(f);
    fs::rename(tmp, d.join(name))
}
