use crate::{ffi::CHIME, settings::Config};

#[derive(Clone, Copy, PartialEq)]
pub enum Kind {
    Dialogue,
    Animation,
}
pub struct Cue {
    pub at: f32,
    pub end: f32,
    pub kind: Kind,
    pub slot: i32,
    pub speaker: Option<&'static str>,
    pub text: &'static str,
}
impl Cue {
    pub fn visible(&self, cfg: &Config) -> bool {
        let key = match self.kind {
            Kind::Dialogue => "subdialog",
            Kind::Animation => "subscene",
        };
        cfg.v(key) == 1 && (self.speaker.is_some() || cfg.v("subsounds") == 1)
    }
}

pub const CUT: f32 = 6.9;
pub const DURATION: f32 = 13.5;
use Kind::*;
pub const PREVIEW: &[Cue] = &[
    Cue {
        at: 0.22,
        end: 1.6,
        kind: Dialogue,
        slot: CHIME,
        speaker: None,
        text: "[Звенит колокольчик]",
    },
    Cue {
        at: 1.6,
        end: 3.9,
        kind: Dialogue,
        slot: 58,
        speaker: Some("Илья"),
        text: "Ты тоже слышишь этот звон?",
    },
    Cue {
        at: 3.95,
        end: 6.8,
        kind: Dialogue,
        slot: 59,
        speaker: Some("Марк"),
        text: "Да. Кажется, он доносится из сада.",
    },
    Cue {
        at: CUT,
        end: 8.2,
        kind: Animation,
        slot: CHIME,
        speaker: None,
        text: "[Звон становится ближе]",
    },
    Cue {
        at: 8.2,
        end: 10.3,
        kind: Animation,
        slot: 60,
        speaker: Some("Илья"),
        text: "Смотри, на мосту!",
    },
    Cue {
        at: 10.4,
        end: 13.3,
        kind: Animation,
        slot: 61,
        speaker: Some("Марк"),
        text: "Это ветер качает колокольчик.",
    },
];

// Use the scene clock even without an audio device. A skipped frame may cross
// a cue boundary; never replay expired lines or tie speech to subtitle visibility.
pub fn current(cues: &[Cue], time: f32) -> Option<usize> {
    cues.iter().position(|c| c.at <= time && time < c.end)
}
