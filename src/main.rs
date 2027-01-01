#![cfg_attr(windows, windows_subsystem = "windows")]
mod action;
mod captions;
mod ffi;
mod menu;
mod patrol;
mod roam;
mod roam_hud;
mod roam_story;
mod settings;
fn main() {
    menu::run();
}
