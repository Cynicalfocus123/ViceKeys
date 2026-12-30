//! vicekeys-runtime: the keyboard & mouse plug-in's code, linked into the user's own copy of the game
//! by vicekeys-patch. The copy's entry point runs [`vicekeys_start`] first, then the game's own entry, so
//! everything here is in place before any game code runs (the boot-time UI included).
//!
//! - keycaps in prompts and our icon library, from start-up ([`glyphs`]);
//! - the controls (vicekeys-controls, built on vicekeys-host), started on the game's first UI file lookup:
//!   a game thread, after the game's own start-up code has filled its tables.
//!
//! Written from the public PE / Win32 documentation; no third-party code.

#![cfg_attr(not(test), no_std)]

extern crate alloc;

#[path = "../../controls/src/config.rs"]
#[allow(dead_code)]
mod config;
mod glyphs;
mod icons;
#[cfg(not(test))]
mod entry;

use vicekeys_host::{fs, hook, hooks, lock, log, win};

#[cfg(not(test))]
#[global_allocator]
static HEAP: vicekeys_host::heap::Heap = vicekeys_host::heap::Heap;

/// Starts everything on the game mapped at `base` (checked by entry.rs).
pub(crate) fn start(base: usize, pictures: bool) {
    if !hooks::set_game_base(base) {
        return;
    }
    if !win::report() {
        log::line(format_args!("windows functions missing; ViceKeys stays off"));
        return;
    }
    // With the pictures the controls start on the game's first UI file lookup, a game thread after its own
    // start-up code; without them (or when that hook does not go in) right here.
    // SAFETY: the mapped supported image; every site's bytes are checked first.
    if !(pictures && unsafe { glyphs::install(base) }) {
        start_controls();
    }
}

/// Starts the controls (once; from the glyph hooks, on a game thread).
pub(crate) fn start_controls() {
    if vicekeys_controls::runtime::start() {
        log::line(format_args!("controls: started (their log: vicekeys-run<N>.log)"));
    }
}

#[cfg(not(test))]
#[panic_handler]
fn panic(info: &core::panic::PanicInfo) -> ! {
    log::set_enabled(true);
    log::line(format_args!("PANIC: {info}"));
    loop {
        core::hint::spin_loop();
    }
}
