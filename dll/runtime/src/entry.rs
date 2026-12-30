//! How the DLL starts under Darner. Darner loads the mods first and maps the game a moment later, inside its
//! own process, so a small thread asks ViceHook where the game is, checks that it is the supported build,
//! tells Darner that this mod has the keyboard and mouse, and then starts the runtime.

use core::ffi::c_void;
use core::sync::atomic::{AtomicUsize, Ordering};

use vicekeys_host::{fs, log, sys, win};

#[link(name = "kernel32", kind = "raw-dylib")]
extern "system" {
    fn GetModuleHandleW(name: *const u16) -> *mut c_void;
    fn GetProcAddress(module: *mut c_void, name: *const u8) -> *mut c_void;
    fn GetModuleFileNameW(module: *mut c_void, out: *mut u16, size: u32) -> u32;
    fn CreateThread(security: usize, stack: usize, start: extern "system" fn(usize) -> u32, param: usize, flags: u32, id: *mut u32) -> *mut c_void;
    fn CreateDirectoryW(path: *const u16, security: usize) -> i32;
    fn SetEnvironmentVariableW(name: *const u16, value: *const u16) -> i32;
    fn CloseHandle(handle: *mut c_void) -> i32;
    fn Sleep(ms: u32);
}

const BUILD_TIME_STAMP: u32 = 0x6AF7_83D4;
const BUILD_IMAGE_SIZE: u32 = 0x0B06_D000;
/// The start of the game's input update: there once the game's code is mapped.
const INPUT_UPDATE: (usize, [u8; 8]) = (0x041C_B8E0, [0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x0D]);

static SELF: AtomicUsize = AtomicUsize::new(0);

fn wide<const N: usize>(s: &str) -> [u16; N] {
    let mut out = [0u16; N];
    for (o, c) in out[..N - 1].iter_mut().zip(s.encode_utf16()) {
        *o = c;
    }
    out
}

/// `<mods>\ViceKeys\`, the folder the keys and logs are in.
unsafe fn own_folder() -> alloc::vec::Vec<u16> {
    let mut path = [0u16; 1024];
    let n = GetModuleFileNameW(SELF.load(Ordering::Relaxed) as *mut c_void, path.as_mut_ptr(), 1024) as usize;
    let end = path[..n.min(1023)].iter().rposition(|&c| c == b'\\' as u16).map_or(0, |i| i + 1);
    let mut dir = path[..end].to_vec();
    dir.extend("ViceKeys\\".encode_utf16());
    dir
}

/// ViceHook's word for where the game is, once it is there and is the supported build.
unsafe fn game() -> Result<usize, &'static str> {
    let hook = GetModuleHandleW(wide::<16>("ViceHook.dll").as_ptr());
    if hook.is_null() {
        return Err("ViceHook.dll is not loaded");
    }
    let f = GetProcAddress(hook, c"getGameImage".as_ptr().cast());
    if f.is_null() {
        return Err("this ViceHook has no getGameImage");
    }
    let image: extern "C" fn(*mut usize) -> *mut c_void = core::mem::transmute(f);
    let mut size = 0usize;
    let base = image(&mut size) as usize;
    if base == 0 || size < BUILD_IMAGE_SIZE as usize {
        return Err("the game is not loaded yet");
    }
    let mut head = [0u8; 8];
    if !vicekeys_host::os::read_memory(base + INPUT_UPDATE.0, &mut head) || head != INPUT_UPDATE.1 {
        return Err("the game's code is not the supported build's");
    }
    let nt = base + ((base + 0x3C) as *const u32).read_unaligned() as usize;
    if ((nt + 8) as *const u32).read_unaligned() != BUILD_TIME_STAMP {
        return Err("the game is another build than the supported one");
    }
    Ok(base)
}

/// `name = value` in settings.ini is "off".
fn switched_off(settings: &str, name: &str) -> bool {
    settings.lines().filter_map(|l| l.split_once('=')).any(|(k, v)| k.trim() == name && v.trim().eq_ignore_ascii_case("off"))
}

extern "system" fn start(_: usize) -> u32 {
    // SAFETY: documented Windows calls; the game's image is checked before anything in it is used.
    unsafe {
        win::init_system();
        let folder = own_folder();
        let mut path = folder.clone();
        path.push(0);
        CreateDirectoryW(path.as_ptr(), 0);
        sys::set_dir(folder);
        log::open();
        log::set_enabled(true);
        fs::init();
        log::line(format_args!("ViceKeys {}", env!("CARGO_PKG_VERSION")));
        let settings = fs::read("settings.ini", 1 << 16).unwrap_or_default();
        let settings = alloc::string::String::from_utf8_lossy(&settings).into_owned();
        if switched_off(&settings, "play") {
            log::line(format_args!("play = off in settings.ini: the launcher's own keys stay on"));
            return 0;
        }
        // Darner asks for its switch about 11 s after the mods load, so it is only claimed in time. Other launchers
        // may show a window of their own first: there is no hurry there.
        let mut marker = own_folder();
        marker.extend("..\\..\\game-folder.txt\0".encode_utf16());
        let darner = fs::read_path(marker.as_ptr(), 1 << 16).is_some();
        log::line(format_args!("launcher: {}", if darner { "Darner" } else { "another one" }));
        let most = if darner { 9000 } else { 600_000 };
        let mut waited = 0;
        let base = loop {
            match game() {
                Ok(base) => break base,
                Err(why) if waited >= most => {
                    log::line(format_args!("not started: {why}. The launcher's own keys stay on"));
                    return 0;
                }
                Err(_) => {
                    Sleep(25);
                    waited += 25;
                }
            }
        };
        SetEnvironmentVariableW(wide::<24>("DARNER_PC_CONTROLS").as_ptr(), wide::<16>("external").as_ptr());
        log::line(format_args!("the game was found after {waited} ms; DARNER_PC_CONTROLS=external for this run"));
        crate::start(base, !switched_off(&settings, "key_pictures"));
    }
    0
}

#[no_mangle]
pub extern "system" fn vicekeys_dll_main(module: *mut c_void, reason: u32, _reserved: *mut c_void) -> i32 {
    if reason == 1 {
        SELF.store(module as usize, Ordering::Relaxed);
        // SAFETY: the thread runs once the loader is done with this DLL, which Darner keeps loaded.
        unsafe {
            let t = CreateThread(0, 0, start, 0, 0, core::ptr::null_mut());
            if !t.is_null() {
                CloseHandle(t);
            }
        }
    }
    1
}
