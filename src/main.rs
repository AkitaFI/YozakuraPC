#![cfg_attr(windows, windows_subsystem = "windows")]
mod ffi;
mod menu;
mod settings;
fn main() {
    menu::run();
}
