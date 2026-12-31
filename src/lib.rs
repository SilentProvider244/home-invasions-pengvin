//! Home Invasions on PengVIn: gives the author's code (`upstream/`, through `port/platform.cpp`) the game, the screen, the sound and the settings.

mod sound;
mod tasks;

use std::ffi::{CStr, CString, c_char, c_void};
use std::sync::OnceLock;
use std::sync::atomic::{AtomicBool, AtomicUsize, Ordering};

use pengvin_mod::config::ConfigId;
use pengvin_mod::{Host, LogLevel, NativeMod, Utf8, declare_mod};

const NOTICE_MS: u32 = 7_000;
const ASK: &str = "vi-interiors.ask";
const ANSWER: &str = "vi-interiors.api";
/// The functions of VI Interiors, in the order of its table.
const FUNCTIONS: [&str; 13] = [
    "ViInteriorsApi",
    "ViInteriorCount",
    "ViInteriorName",
    "ViInteriorPlace",
    "ViPlayerInterior",
    "ViInteriorPeople",
    "ViInteriorMarkers",
    "ViInteriorPeopleAway",
    "ViInteriorPeopleYours",
    "ViInteriorLocked",
    "ViInteriorLock",
    "ViInteriorLockAs",
    "ViInteriorUnlock",
];

unsafe extern "C" {
    fn hi_start() -> bool;
    fn hi_script();
    fn hi_end();
}

static HOST: OnceLock<Host> = OnceLock::new();
static SETTINGS: OnceLock<Vec<Setting>> = OnceLock::new();
static FOLDERS: OnceLock<[CString; 2]> = OnceLock::new();
static INTERIORS: AtomicUsize = AtomicUsize::new(0);
static STARTED: AtomicBool = AtomicBool::new(false);

struct Setting {
    name: &'static str,
    id: ConfigId,
    is_number: bool,
}

fn host() -> Option<&'static Host> {
    HOST.get()
}

fn warn(message: &str) {
    if let Some(host) = host() {
        host.log(LogLevel::Warn, message);
    }
}

fn settings(host: &Host) -> Vec<Setting> {
    let config = host.config();
    let later = "Takes effect at the next start. / Gilt ab dem nächsten Start.";
    let switches = [
        ("police", "Police and stars / Polizei und Sterne", "Alarms and calls bring the police. / Alarm und Anrufe holen die Polizei.", true),
        ("residents", "Residents react / Bewohner reagieren", "They flee, hide, fight or call the police. / Sie fliehen, verstecken sich, kämpfen oder rufen an.", true),
        ("nobody_home", "Homes can be empty / Häuser können leer sein", "People go out at their hours. / Bewohner sind zu ihren Zeiten weg.", true),
        ("dogs", "Dogs / Hunde", "Some homes have one. / Manche Häuser haben einen.", true),
        ("safes", "Safes / Tresore", "Some homes have one. / Manche Häuser haben einen.", true),
        ("alarms", "Alarms / Alarmanlagen", "Some homes have one. / Manche Häuser haben eine.", true),
        ("messages", "Messages / Hinweise", "Tips in the corner of the screen. / Hinweise in der Bildschirmecke.", true),
        ("door_icons", "Keep VI Interiors' doors on the map / Türen von VI Interiors auf der Karte lassen", later, false),
        ("debug", "Detailed log / Ausführliches Log", "Only to look for a fault. / Nur zur Fehlersuche.", false),
    ];
    let mut all = Vec::new();
    for (name, label, about, first) in switches {
        all.extend(config.register_bool(name, label, about, first, None, 0).map(|id| Setting { name, id, is_number: false }));
    }
    for (name, label, about, first, most, step) in [
        ("alarm_volume", "Alarm volume (%) / Lautstärke des Alarms (%)", "", 50, 100, 5),
        ("empty_for_minutes", "Minutes until a home has loot again / Minuten bis es wieder Beute gibt", "336 is a week in the game. / 336 sind eine Woche im Spiel.", 336, 2016, 48),
    ] {
        all.extend(config.register_int(name, label, about, first, 0, most, step, None, 0).map(|id| Setting { name, id, is_number: true }));
    }
    all
}

struct HomeInvasions;

impl NativeMod for HomeInvasions {
    fn init(host: Host) -> Result<Self, String> {
        let host = HOST.get_or_init(|| host);
        let own = host.data_dir().to_owned();
        let interiors = std::path::Path::new(&own).with_file_name("vi-interiors");
        let folder = |path: &str| CString::new(path).map_err(|_| "the data folder's name is not text");
        let _ = FOLDERS.set([folder(&own)?, folder(interiors.to_str().ok_or("the data folder's name is not text")?)?]);
        let _ = SETTINGS.set(settings(host));
        sound::load(host);
        // SAFETY: the folders and settings it asks for are there.
        if !unsafe { hi_start() } {
            return Err("the mod did not start".into());
        }
        Ok(Self)
    }

    fn register(&self, host: Host) -> Result<(), String> {
        unsafe extern "C" fn answered(_: usize, _: Utf8, table: Utf8) {
            // SAFETY: the text is there for the call.
            let address = unsafe { table.text(32) }.and_then(|text| usize::from_str_radix(text.trim_matches('"'), 16).ok());
            if let Some(address) = address.filter(|address| *address != 0) {
                INTERIORS.store(address, Ordering::Release);
            }
        }
        host.events().subscribe(ANSWER, answered, 0).ok_or("PengVIn does not let the mod hear of VI Interiors")?;
        Ok(())
    }

    fn tick(&self, _frame: u32, _dt: f64, player_ready: bool) {
        sound::listen();
        if player_ready && !STARTED.swap(true, Ordering::Relaxed) {
            unsafe extern "C" fn script(_: usize) {
                // SAFETY: the script thread, in the fiber the mod waits in.
                unsafe {
                    tasks::ask_language();
                    hi_script();
                }
            }
            if host().is_none_or(|host| host.fibers().spawn(script, 0).is_none()) {
                warn("the mod is off: PengVIn does not start its fiber");
            }
        }
    }

    fn shutdown(&self) {
        // SAFETY: sets a flag only.
        unsafe { hi_end() };
        sound::stop_all();
    }
}

declare_mod!(HomeInvasions);

// ---- For port/platform.cpp

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_native(id: u64, cells: *const u64, count: u32, results: *mut u64) -> bool {
    // SAFETY: the caller's arrays: `count` values, and room for sixteen.
    unsafe {
        match tasks::call(id, std::slice::from_raw_parts(cells, count as usize)) {
            Some(found) => {
                results.copy_from_nonoverlapping(found.as_ptr(), found.len());
                true
            }
            None => false,
        }
    }
}

#[unsafe(no_mangle)]
extern "C" fn hi_wait(ms: u32) -> bool {
    host().is_some_and(|host| host.fibers().wait(f64::from(ms)))
}

unsafe fn text(text: *const c_char) -> String {
    // SAFETY: the caller's text ends with a zero.
    unsafe { CStr::from_ptr(text) }.to_string_lossy().into_owned()
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_log(line: *const c_char) {
    if let Some(host) = host() {
        // SAFETY: a text.
        host.log(LogLevel::Info, &unsafe { text(line) });
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_toast(message: *const c_char) {
    if let Some(host) = host() {
        // SAFETY: a text.
        host.toast(&unsafe { text(message) }, NOTICE_MS);
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_spawn(kind: i32, model: u64, at: *const f32, heading: f32, out: *mut u64) -> bool {
    // SAFETY: three numbers, room for two values, and the mod's fiber.
    unsafe {
        let at = [*at, *at.add(1), *at.add(2)];
        let made = if kind == 0 { tasks::spawn_object(model, at) } else { tasks::spawn_ped(model, at, heading) };
        out.copy_from_nonoverlapping(made.unwrap_or_default().as_ptr(), 2);
        made.is_some()
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_give(ped: *const u64, weapon: u32) -> bool {
    // SAFETY: two values, and the mod's fiber.
    unsafe { tasks::give([*ped, *ped.add(1)], weapon) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_prompt(button: i32, words: *const c_char) {
    // SAFETY: a text, on the script thread.
    unsafe { tasks::prompt(button, &text(words)) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_play(name: *const c_char, at: *const f32, range: f32, volume: f32) -> i32 {
    // SAFETY: a text and three numbers.
    unsafe { sound::play(&text(name), [*at, *at.add(1), *at.add(2)], range, volume) }
}

#[unsafe(no_mangle)]
extern "C" fn hi_stop(id: i32) -> bool {
    sound::stop(id)
}

#[unsafe(no_mangle)]
extern "C" fn hi_volume(id: i32, volume: f32) -> bool {
    sound::volume(id, volume)
}

#[unsafe(no_mangle)]
extern "C" fn hi_key(vk: i32) -> bool {
    host().is_some_and(|host| host.input().is_key_down(vk as u8))
}

#[unsafe(no_mangle)]
extern "C" fn hi_focused() -> bool {
    host().is_some_and(|host| host.input().window_focused())
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_setting(name: *const c_char, first: i32) -> i32 {
    // SAFETY: a text.
    let name = unsafe { text(name) };
    let setting = SETTINGS.get().and_then(|all| all.iter().find(|setting| setting.name == name));
    match (host(), setting) {
        (Some(host), Some(setting)) if setting.is_number => host.config().get_int(setting.id) as i32,
        (Some(host), Some(setting)) => host.config().get_bool(setting.id).into(),
        _ => first,
    }
}

/// A function of VI Interiors, or null while there is none.
#[unsafe(no_mangle)]
unsafe extern "C" fn hi_interiors(name: *const c_char) -> *const c_void {
    if INTERIORS.load(Ordering::Acquire) == 0
        && let Some(host) = host()
    {
        host.events().emit(ASK, "", 0);
    }
    let table = INTERIORS.load(Ordering::Acquire);
    // SAFETY: a text.
    let name = unsafe { text(name) };
    let Some(at) = FUNCTIONS.iter().position(|function| *function == name).filter(|_| table != 0) else { return std::ptr::null() };
    let place = 8 + at * 8;
    // SAFETY: VI Interiors gave the address of its table, which stays for as long as the game runs and begins with its size.
    unsafe {
        if (*(table as *const u32) as usize) < place + 8 { std::ptr::null() } else { *((table + place) as *const *const c_void) }
    }
}

#[unsafe(no_mangle)]
extern "C" fn hi_folder(which: i32) -> *const c_char {
    FOLDERS.get().map_or(c"/nowhere".as_ptr(), |folders| folders[usize::from(which != 0)].as_ptr())
}

#[unsafe(no_mangle)]
extern "C" fn hi_german() -> bool {
    tasks::is_german()
}
