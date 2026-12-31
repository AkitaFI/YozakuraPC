#![cfg_attr(windows, windows_subsystem = "windows")]
mod captions;
mod ffi;
mod menu;
mod settings;
fn main() {
    menu::run();
}
