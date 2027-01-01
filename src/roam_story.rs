//! A short, replayable night patrol. Only the quest flags are persisted.
use crate::ffi::{mix_stop_voice, play};

// A single world anchor stays put when control passes to the other hero.
const PARTNER: (f32, f32) = (0.58, 5.94710);
pub const POINTS: [(f32, f32, &str); 10] = [
    (PARTNER.0, PARTNER.1, "Муцуми"),
    (PARTNER.0, PARTNER.1, "Тайё"),
    (-20., -12., "Беседка"),
    (20., -12., "Святилище"),
    (13.45, 21.6, "Старая сакура"),
    (0., -18., "Двери особняка"),
    (0., -24., "Письмо"),
    (-8., 9., "Фонарь"),
    (-17., 18., "Скамья у пруда"),
    (23., 6., "Восточная скамья"),
];

const SEALS: u32 = 7;
const OPEN: u32 = 8;
const LETTER: u32 = 16;
const MUTSUMI: u32 = 32;
const TAIYO: u32 = 64;
const BOTH: u32 = MUTSUMI | TAIYO;

#[derive(Default)]
pub struct Story {
    pub flags: u32,
    scene: Option<Scene>,
    selected: usize,
}

#[derive(Clone, Copy)]
enum Scene {
    Voice(i32),
    Locked,
    Route,
    Letter,
    Lantern,
    LanternBack,
    Pond,
    PondBack,
    East,
    EastBack,
}
use Scene::*;

type Caption<'a> = (&'a str, &'a str, [&'a str; 2], usize);

impl Story {
    pub fn objective(&self) -> String {
        let count = (self.flags & SEALS).count_ones();
        if count < 3 {
            return format!("Найдите три печати в саду: {count} / 3");
        }
        if self.flags & OPEN == 0 {
            return "Идите к особняку за мостом".into();
        }
        if self.flags & LETTER == 0 {
            return "Прочтите письмо в особняке".into();
        }
        match self.flags & BOTH {
            0 => "Покажите письмо напарнику на мосту",
            MUTSUMI => "Расскажите о письме Тайё",
            TAIYO => "Расскажите о письме Муцуми",
            _ => "Патруль завершён. Исследуйте сад",
        }
        .into()
    }

    pub fn prompt(&self, index: usize) -> &'static str {
        match index {
            0 | 1 if self.flags & LETTER != 0 && self.flags & (MUTSUMI << index) == 0 => {
                if index == 0 {
                    "Показать письмо Муцуми"
                } else {
                    "Показать письмо Тайё"
                }
            }
            0 => "Поговорить с Муцуми",
            1 => "Поговорить с Тайё",
            2..=6 if self.flags & (1 << (index - 2)) != 0 => "",
            2..=4 => "Взять печать",
            5 if self.flags & SEALS != SEALS => "Осмотреть замок",
            5 => "Открыть двери особняка",
            6 if self.flags & OPEN != 0 => "Прочитать письмо",
            7 => "Осмотреть фонарь",
            8 => "Прочесть надпись на скамье",
            9 => "Передохнуть у пруда",
            _ => "",
        }
    }

    pub fn close(&mut self) {
        if matches!(self.scene, Some(Voice(_))) {
            unsafe { mix_stop_voice() }
        }
        self.scene = None;
        self.selected = 0;
    }

    pub fn choose(&mut self) {
        if self.scene.is_some() {
            self.selected ^= 1
        }
    }

    pub fn interact(&mut self, index: usize) {
        let next = if let Some(current) = self.scene {
            let answer = self.selected;
            self.close();
            self.answer(current, answer)
        } else {
            if self.prompt(index).is_empty() {
                return;
            }
            match index {
                0 | 1 => Some(self.greet(index)),
                2..=4 => {
                    self.flags |= 1 << (index - 2);
                    play(69);
                    None
                }
                5 if self.flags & SEALS != SEALS => Some(Locked),
                5 => {
                    self.flags |= OPEN;
                    play(70);
                    None
                }
                6 => {
                    self.flags |= LETTER;
                    Some(Letter)
                }
                7 => Some(Lantern),
                8 => Some(Pond),
                9 => Some(East),
                _ => None,
            }
        };
        self.scene = next;
        if let Some(Voice(id)) = next {
            play(id)
        }
    }

    fn greet(&mut self, index: usize) -> Scene {
        if self.flags & LETTER != 0 {
            self.flags |= MUTSUMI << index;
            return Voice(if index == 0 { 74 } else { 78 });
        }
        let id = match (index, self.flags & SEALS) {
            (0, 0) => 64,
            (1, 0) => 65,
            (0, SEALS) => 73,
            (1, SEALS) if self.flags & OPEN == 0 => 77,
            (1, SEALS) => 76,
            (0, _) => 71,
            (_, _) => 75,
        };
        Voice(id)
    }

    fn answer(&self, scene: Scene, choice: usize) -> Option<Scene> {
        let next = match (scene, choice) {
            (Voice(64), 0) => Voice(71),
            (Voice(64), 1) => Voice(72),
            (Voice(65), 0) => Voice(75),
            (Voice(65), 1) => Voice(76),
            (Voice(71), 0) => Voice(72),
            (Voice(72 | 75), 0) | (Locked, 0) => Route,
            (Voice(73), 0) => Route,
            (Voice(77), 0) => Voice(76),
            (Voice(74 | 78), 0) => Letter,
            (Voice(76), 0) if self.flags & SEALS != SEALS => Voice(75),
            (Voice(76), 0) => Route,
            (Lantern, 0) => LanternBack,
            (Pond, 0) => PondBack,
            (East, 0) => EastBack,
            (Letter | LanternBack | PondBack | EastBack, 0) => Route,
            _ => return None,
        };
        Some(next)
    }

    fn route(&self) -> &'static str {
        match self.flags {
            f if f&1==0=>"Перейдите мост и поверните налево. Беседка стоит в конце дорожки, на западном берегу пруда.",
            f if f&2==0=>"Святилище стоит на северо-востоке. Перейдите мост и сверните направо к алтарю.",
            f if f&4==0=>"От южных ворот пройдите на восток. Печать лежит у корней старой сакуры.",
            f if f&OPEN==0=>"Перейдите по красному мосту на север и идите прямо, к дверям особняка.",
            f if f&LETTER==0=>"Зайдите в особняк с юга. Письмо лежит в глубине зала, прямо напротив входа.",
            f if f&BOTH!=BOTH=>"Напарник ждёт на Лунном мосту. Покажите ему письмо.",
            _=>"Ночной патруль окончен. Можно пройтись по берегу, полюбоваться луной и поговорить с друзьями.",
        }
    }

    pub fn dialog(&self) -> Option<Caption<'_>> {
        let current = self.scene?;
        let (speech,choices)=match current{
            Voice(64)=>("Видишь огоньки у воды?",["Да. Что там?","Где искать печати?"]),
            Voice(65)=>("А… Так это ты.",["Ты что-то заметил?","Где здесь особняк?"]),
            Voice(71)=>("На дверях три пустых гнезда. Найди для них печати, и мы узнаем, что спрятано в доме.",["У тебя есть зацепка?","Загляну за мост."]),
            Voice(72)=>("В западной беседке мы прятались от дождя. Загляни туда и под старую сакуру к востоку от ворот.",["Свериться с маршрутом","Спасибо, Муцуми."]),
            Voice(73)=>("Как хорошо, что ты здесь. Заходи в дом, а я полюбуюсь луной ещё немного.",["Свериться с маршрутом","Увидимся у моста."]),
            Voice(74)=>("И всё-таки он сдержал обещание. Оставим письмо здесь, чтобы в следующем году снова его найти.",["Прочесть письмо ещё раз","Давай. До следующей весны!"]),
            Voice(75)=>("Я нашёл следы у восточного святилища. Кто-то прошёл под воротами и положил что-то на алтарь.",["Свериться с маршрутом","Пойду проверю."]),
            Voice(76)=>("Дорога вдоль берега идёт по кругу. Если потеряешься, найди красный мост. Дом к северу от него.",if self.flags & SEALS!=SEALS{["Что на дальнем берегу?","Я запомню."]}else{["Свериться с маршрутом","Спасибо за помощь."]}),
            Voice(77)=>("У тебя все три печати! Подойди к дверям особняка. Думаю, они теперь откроются.",["Напомни дорогу к дому.","Иду открывать!"]),
            Voice(78)=>("Когда мы были маленькими, я закопал здесь капсулу времени. Не думал, что она так обрадуется.",["Прочесть письмо ещё раз","Для неё это многое значит."]),
            Voice(_)=>return None,
            Locked=>("В замке три углубления в форме цветка. У каждого свой знак: крыша, ворота и ветвь сакуры.",["Где искать печати?","Отойти от дверей"]),
            Route=>(self.route(),["В путь","Отложить записи"]),
            Letter=>("«Муцуми, обещаю: когда сакура снова зацветёт, я обязательно приду на наш мост. Даже если пройдёт сто весен. Тайё»",["Куда дальше?","Сложить письмо"]),
            Lantern=>("Вместо стекла в фонаре тонкая бумага. Изнутри проступает силуэт ласточки с крошечным конвертом в клюве.",["Заглянуть с другой стороны","Оставить фонарь в покое"]),
            LanternBack=>("На обороте детским почерком выведено: «Если дома темно, зажги свет у моста. Я пойму, что ты ждёшь».",["Свериться с маршрутом","Вернуться на дорожку"]),
            Pond=>("На спинке вырезаны две маленькие звезды. Между досками застрял свёрнутый вчетверо листок.",["Развернуть листок","Оставить его на месте"]),
            PondBack=>("На листке — детская карта сада. Вместо дома нарисован торт, а на месте моста две фигурки держатся за руки.",["Свериться с маршрутом","Положить листок обратно"]),
            East=>("Здесь ветра почти нет. С противоположного берега доносится тихий перезвон, а по воде расходятся круги.",["Прислушаться","Продолжить прогулку"]),
            EastBack=>("Ветер задел сразу два колокольчика. На миг кажется, будто один позвал, а второй ему ответил.",["Свериться с маршрутом","Подняться со скамьи"]),
        };
        let title = match current {
            Voice(64 | 71..=74) => POINTS[0].2,
            Voice(_) => POINTS[1].2,
            Locked => POINTS[5].2,
            Letter => "Письмо из капсулы времени",
            Route => "Записи патруля",
            Lantern | LanternBack => POINTS[7].2,
            Pond | PondBack => POINTS[8].2,
            East | EastBack => POINTS[9].2,
        };
        Some((title, speech, choices, self.selected))
    }
}
