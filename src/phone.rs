//! Marlow in the phone: who has the jobs writes there, and it can be read again.
//!
//! The contact is made by `scripts/home_invasions_phone.luau`, which VISE runs, if the game has VISE. What Marlow wrote goes there as an event of VISE's,
//! and what the player answers comes back as one. Without VISE nothing of this happens, and the mod says it on the screen.

use std::ffi::c_void;
use std::fmt::Write;
use std::sync::atomic::{AtomicBool, AtomicI32, AtomicU32, Ordering};
use std::sync::{Mutex, MutexGuard};
use std::time::{Duration, Instant};

use pengvin_mod::events::EVENT_EXCLUDE_SELF;
use pengvin_mod::{Host, LogLevel, Utf8};

use crate::{ASKED, host, tasks};

const SCRIPTS: &str = "scripts";
const ANSWERS: &str = "home_invasions:answer";
static MISSION: AtomicBool = AtomicBool::new(false);
/// The phone keeps this many; older ones are left out.
const MOST: usize = 12;
/// Told again from time to time, as VISE may have loaded the script anew.
const AGAIN: Duration = Duration::from_secs(15);

/// The player asked for the way: 1 with the button in the menu, 2 on the phone.
pub static WAY: AtomicI32 = AtomicI32::new(0);
/// The last payments that the script has made, and has not made.
static PAID: AtomicI32 = AtomicI32::new(0);
static REFUSED: AtomicI32 = AtomicI32::new(0);
/// The script has answered: there is a phone for it.
static HERE: AtomicBool = AtomicBool::new(false);
/// The last letter that the script has put into the phone.
static KNOWN: AtomicU32 = AtomicU32::new(0);

struct Letter {
    number: u32,
    text: String,
    replies: i32,
    /// It was read before, so the phone does not ring.
    again: bool,
}

struct Letters {
    all: Vec<Letter>,
    next: u32,
    told: Option<Instant>,
}

static LETTERS: Mutex<Letters> = Mutex::new(Letters { all: Vec::new(), next: 1, told: None });

fn letters() -> MutexGuard<'static, Letters> {
    LETTERS.lock().unwrap_or_else(|broken| broken.into_inner())
}

/// Marlow writes; without a text it is only asked whether there is a phone.
pub fn write(text: Option<&str>, replies: i32, again: bool) -> bool {
    if let Some(text) = text {
        let mut letters = letters();
        let number = letters.next;
        letters.next += 1;
        letters.all.push(Letter { number, text: text.into(), replies, again });
        let extra = letters.all.len().saturating_sub(MOST);
        letters.all.drain(..extra);
        letters.told = None;
    }
    HERE.load(Ordering::Relaxed)
}

/// Every frame, on the script thread.
pub fn tick() {
    let Some(host) = host() else { return };
    let text = {
        let mut letters = letters();
        if letters.told.is_some_and(|told| told.elapsed() < AGAIN) {
            return;
        }
        letters.told = Some(Instant::now());
        event(&letters.all, KNOWN.load(Ordering::Relaxed), tasks::is_german())
    };
    host.events().emit("vise:emit_event", &text, EVENT_EXCLUDE_SELF);
}

/// Answers on the phone who asked there for the way. The second text has `{street}` in it, for the name of the street at the place.
pub fn tell_way(text: &str, near: Option<(&str, [f32; 3])>) {
    if let Some(host) = host() {
        host.events().emit("vise:emit_event", &way_event(text, near), EVENT_EXCLUDE_SELF);
    }
}

/// What is to be done now, for the line of the game's missions. False if there is no script for it.
pub fn goal(text: &str) -> bool {
    let Some(host) = host().filter(|_| HERE.load(Ordering::Relaxed)) else { return false };
    let text = format!(r#"{{"name":"home_invasions:goal","payload":{{"text":{}}}}}"#, quoted(text));
    host.events().emit("vise:emit_event", &text, EVENT_EXCLUDE_SELF);
    true
}

/// Has the script pay into the player's bank account, once. False if there is no script for it.
pub fn pay(number: i32, amount: i32) -> bool {
    let Some(host) = host().filter(|_| HERE.load(Ordering::Relaxed)) else { return false };
    let text = format!(r#"{{"name":"home_invasions:pay","payload":{{"n":{number},"amount":{amount}}}}}"#);
    host.events().emit("vise:emit_event", &text, EVENT_EXCLUDE_SELF);
    true
}

/// The same with cash, into the wallet.
pub fn cash(number: i32, amount: i32) -> bool {
    let Some(host) = host().filter(|_| HERE.load(Ordering::Relaxed)) else { return false };
    let text = format!(r#"{{"name":"home_invasions:pay","payload":{{"n":{number},"amount":{amount},"cash":true}}}}"#);
    host.events().emit("vise:emit_event", &text, EVENT_EXCLUDE_SELF);
    true
}

/// A line of the game's subtitles. False if there is no script for it.
pub fn subtitle(text: &str, ms: i32) -> bool {
    let Some(host) = host().filter(|_| HERE.load(Ordering::Relaxed)) else { return false };
    let text = format!(r#"{{"name":"home_invasions:subtitle","payload":{{"text":{},"ms":{ms}}}}}"#, quoted(text));
    host.events().emit("vise:emit_event", &text, EVENT_EXCLUDE_SELF);
    true
}

/// What came of it: 0 is not known yet, 1 paid, 2 not paid.
pub fn paid(number: i32) -> i32 {
    if PAID.load(Ordering::Relaxed) == number { 1 } else if REFUSED.load(Ordering::Relaxed) == number { 2 } else { 0 }
}

fn way_event(text: &str, near: Option<(&str, [f32; 3])>) -> String {
    let mut out = format!("{{\"name\":\"home_invasions:way\",\"payload\":{{\"text\":{}", quoted(text));
    if let Some((near, [x, y, z])) = near {
        _ = write!(out, ",\"near\":{},\"x\":{x:.2},\"y\":{y:.2},\"z\":{z:.2}", quoted(near));
    }
    out.push_str("}}");
    out
}

fn quoted(text: &str) -> String {
    let mut out = String::from("\"");
    for letter in text.chars() {
        match letter {
            '"' | '\\' => out.extend(['\\', letter]),
            letter if u32::from(letter) < 0x20 => _ = write!(out, "\\u{:04x}", u32::from(letter)),
            letter => out.push(letter),
        }
    }
    out.push('"');
    out
}

fn event(all: &[Letter], known: u32, german: bool) -> String {
    let words = if german {
        ["Einbruch-Aufträge", "Ruf nicht an. Schreib.", "Zeig mir den Weg", "Gib mir einen anderen"]
    } else {
        ["Break-in jobs", "Don't call. Write.", "Show me the way", "Give me another one"]
    };
    let mut out = String::from(r#"{"name":"home_invasions:letters","payload":{"#);
    for (name, text) in ["subtitle", "no_calls", "way", "other"].iter().zip(words) {
        _ = write!(out, "\"{name}\":{},", quoted(text));
    }
    out.push_str("\"items\":[");
    for (at, letter) in all.iter().enumerate() {
        let comma = if at > 0 { "," } else { "" };
        let old = letter.again || letter.number <= known;
        _ = write!(out, "{comma}{{\"n\":{},\"text\":{},\"replies\":{},\"old\":{old}}}", letter.number, quoted(&letter.text), letter.replies);
    }
    out.push_str("]}}");
    out
}

fn number(payload: &str) -> u32 {
    let digits = payload.split("\"n\":").nth(1).unwrap_or_default().trim_start();
    digits[..digits.bytes().take_while(u8::is_ascii_digit).count()].parse().unwrap_or(0)
}

/// Whether a mission of the game is on.
pub fn mission() -> bool {
    MISSION.load(Ordering::Relaxed)
}

/// What the script says: `{"id":"way"}`, `{"id":"other"}`, `{"id":"mission","n":1}` while one is on, or `{"id":"here","n":3}` with the last letter that it has.
fn answered(payload: &str) {
    let says = |word: &str| payload.contains(&format!("\"{word}\""));
    if says("way") {
        WAY.store(2, Ordering::Relaxed);
    } else if says("other") {
        ASKED.store(true, Ordering::Relaxed);
    } else if says("paid") {
        PAID.store(number(payload) as i32, Ordering::Relaxed);
    } else if says("refused") {
        REFUSED.store(number(payload) as i32, Ordering::Relaxed);
    } else if says("mission") {
        MISSION.store(number(payload) != 0, Ordering::Relaxed);
    } else if says("here") {
        KNOWN.fetch_max(number(payload), Ordering::Relaxed);
        if !HERE.swap(true, Ordering::Relaxed)
            && let Some(host) = host()
        {
            host.log(LogLevel::Info, "marlow is in the phone");
        }
    }
}

// ---- VISE's own interface for a mod, from its public header, as far as it is used here.

#[repr(C)]
#[derive(Clone, Copy)]
struct Text {
    data: *const u8,
    len: usize,
}

impl Text {
    const fn new(text: &'static str) -> Self {
        Self { data: text.as_ptr(), len: text.len() }
    }
}

type EventFn = unsafe extern "C" fn(*mut c_void, Text, Text);

/// The beginning of `vise_host_api_v1`.
#[repr(C)]
struct Vise {
    size: u32,
    major: u16,
    minor: u16,
    ctx: *mut c_void,
    /// log, register_tick, unregister_tick, query_capability, register_ui, unregister_ui, invoke_native, invoke_interface, resolve_native_name,
    /// is_menu_open, target_image
    others: [usize; 11],
    subscribe_event: Option<unsafe extern "C" fn(*mut c_void, Text, EventFn, *mut c_void, *mut u64) -> i32>,
}

/// `vise_plugin_info_v1`.
#[repr(C)]
struct Info {
    size: u32,
    major: u16,
    minor: u16,
    name: Text,
    version: Text,
    author: Text,
}

const OK: i32 = 0;
const FAILED: i32 = 1;

unsafe extern "C" fn vise_says(_: *mut c_void, _: Text, payload: Text) {
    if payload.data.is_null() || payload.len > 4096 {
        return;
    }
    // SAFETY: VISE's text, there for this call.
    if let Ok(payload) = std::str::from_utf8(unsafe { std::slice::from_raw_parts(payload.data, payload.len) }) {
        answered(payload);
    }
}

unsafe extern "C" fn vise_start(vise: *const c_void, info: *mut c_void) -> i32 {
    // SAFETY: VISE hands over its own table and a structure to fill, both there for this call.
    let (vise, info) = unsafe { (vise.cast::<Vise>().as_ref(), info.cast::<Info>().as_mut()) };
    let Some(vise) = vise.filter(|vise| vise.size as usize >= size_of::<Vise>() && vise.major == 1 && vise.minor >= 3) else { return FAILED };
    if let Some(info) = info {
        *info = Info {
            size: size_of::<Info>() as u32,
            major: 1,
            minor: 3,
            name: Text::new("home-invasions"),
            version: Text::new(env!("CARGO_PKG_VERSION")),
            author: Text::new("SilentProvider244"),
        };
    }
    let mut handle = 0;
    // SAFETY: as its header says; the function stays for as long as the game runs.
    let subscribed = vise.subscribe_event.is_some_and(|subscribe| unsafe { subscribe(vise.ctx, Text::new(ANSWERS), vise_says, std::ptr::null_mut(), &raw mut handle) } == OK);
    if subscribed { OK } else { FAILED }
}

unsafe extern "C" fn vise_stop(_: *const c_void) {
    HERE.store(false, Ordering::Relaxed);
}

fn tell_vise(host: Host) {
    let dir = host.mod_dir();
    let plugin = format!(
        r#"{{"name":"home-invasions","dir":{},"init":"{:#x}","shutdown":"{:#x}"}}"#,
        quoted(dir),
        vise_start as *const () as usize,
        vise_stop as *const () as usize
    );
    host.events().emit("vise:register_plugin", &plugin, EVENT_EXCLUDE_SELF);
    let scripts = std::path::Path::new(dir).join(SCRIPTS);
    if let Some(scripts) = scripts.to_str().filter(|_| scripts.is_dir()) {
        host.events().emit("vise:register_scripts", &format!(r#"{{"name":"home-invasions","dir":{}}}"#, quoted(scripts)), EVENT_EXCLUDE_SELF);
    }
}

/// VISE may start before this mod or after it: it hears of it now, and again when it says that it is ready.
pub fn register(host: Host) {
    unsafe extern "C" fn ready(_: usize, _: Utf8, _: Utf8) {
        if let Some(host) = crate::host() {
            tell_vise(*host);
        }
    }
    host.events().subscribe("vise:ready", ready, 0);
    tell_vise(host);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_letter_is_told_once_and_then_known() {
        let all = [Letter { number: 3, text: "a \"b\" ä\n".into(), replies: 2, again: false }, Letter { number: 4, text: "c".into(), replies: 0, again: true }];
        let text = event(&all, 0, true);
        assert!(text.contains(r#"[{"n":3,"text":"a \"b\" ä\u000a","replies":2,"old":false},{"n":4,"text":"c","replies":0,"old":true}]}}"#), "{text}");
        assert!(text.contains(r#""way":"Zeig mir den Weg""#));
        assert!(event(&all, 3, false).contains(r#""replies":2,"old":true"#));
    }

    #[test]
    fn the_way_is_told_with_its_place() {
        assert_eq!(way_event("a \"b\"", None), r#"{"name":"home_invasions:way","payload":{"text":"a \"b\""}}"#);
        let text = way_event("a", Some(("a {street}", [-621.51, 1559.64, 2.03])));
        assert_eq!(text, r#"{"name":"home_invasions:way","payload":{"text":"a","near":"a {street}","x":-621.51,"y":1559.64,"z":2.03}}"#);
    }

    #[test]
    fn answers_are_understood() {
        answered(r#"{"n":7,"id":"here"}"#);
        assert!(HERE.load(Ordering::Relaxed) && KNOWN.load(Ordering::Relaxed) == 7);
        answered(r#"{"id":"here","n": 5.0}"#);
        assert_eq!(KNOWN.load(Ordering::Relaxed), 7);
        assert_eq!(WAY.load(Ordering::Relaxed), 0);
        answered(r#"{"id":"way"}"#);
        assert!(WAY.load(Ordering::Relaxed) == 2 && !ASKED.load(Ordering::Relaxed));
        answered(r#"{"n":41.0,"id":"paid"}"#);
        answered(r#"{"id":"refused","n":42}"#);
        assert_eq!([41, 42, 43].map(paid), [1, 2, 0]);
        answered(r#"{"id":"other"}"#);
        assert!(ASKED.swap(false, Ordering::Relaxed));
    }

    #[test]
    fn the_table_of_vise_is_laid_out_as_its_header_says() {
        assert_eq!((std::mem::offset_of!(Vise, ctx), std::mem::offset_of!(Vise, subscribe_event)), (8, 16 + 11 * 8));
    }
}
