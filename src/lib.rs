//! Home Invasions on PengVIn: gives the author's code (`upstream/`, through `port/platform.cpp`) the game, the screen, the sound and the settings.

mod beam;
mod marks;
mod notice;
mod phone;
mod purse;
mod route;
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
/// What the table of VI Interiors begins with: its size, and since pengvin.4 this tag, where there were zeros before.
const TABLE_TAG: u32 = u32::from_le_bytes(*b"VIIN");
const TABLE_HEAD: usize = 8;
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
    fn hi_frame();
    fn hi_end();
}

static HOST: OnceLock<Host> = OnceLock::new();
static SETTINGS: OnceLock<Vec<Setting>> = OnceLock::new();
static FOLDERS: OnceLock<[CString; 2]> = OnceLock::new();
static INTERIORS: AtomicUsize = AtomicUsize::new(0);
static STARTED: AtomicBool = AtomicBool::new(false);
/// The player asked for a job.
static ASKED: AtomicBool = AtomicBool::new(false);

struct Setting {
    name: &'static str,
    id: ConfigId,
    kind: Kind,
}

#[derive(Clone, Copy)]
enum Kind {
    Switch,
    Number,
    /// One of some words, by its number.
    Choice,
}

fn host() -> Option<&'static Host> {
    HOST.get()
}

/// Whether the table of VI Interiors is at this address, with a function in every place. Any mod can send the event that names it.
fn is_table(address: usize, is_readable: impl Fn(usize, usize) -> bool) -> bool {
    let size = TABLE_HEAD + FUNCTIONS.len() * size_of::<usize>();
    if !address.is_multiple_of(align_of::<usize>()) || !is_readable(address, size) {
        return false;
    }
    // SAFETY: aligned, and readable as far as the table goes.
    let (said, tag, functions) = unsafe {
        let head = address as *const u32;
        (head.read() as usize, head.add(1).read(), ((address + TABLE_HEAD) as *const [usize; FUNCTIONS.len()]).read())
    };
    said >= size && (tag == TABLE_TAG || tag == 0) && functions.iter().all(|function| is_readable(*function, 1))
}

/// The address in the event: sixteen hexadecimal digits in quotes.
fn address_in(text: &str) -> Option<usize> {
    let digits = text.strip_prefix('"')?.strip_suffix('"')?;
    (digits.len() == 16 && digits.bytes().all(|digit| digit.is_ascii_hexdigit())).then(|| usize::from_str_radix(digits, 16).ok())?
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
        ("who_is_home", "Tell me who is home / Zeigen, wer zu Hause ist", "At the door, a tip tells of people and dogs inside. On in the original. / An der Tür verrät ein Hinweis Leute und Hunde im Haus. Im Original an.", false),
        ("door_icons", "Keep VI Interiors' doors on the map / Türen von VI Interiors auf der Karte lassen", later, false),
        ("debug", "Detailed log / Ausführliches Log", "Only to look for a fault. / Nur zur Fehlersuche.", false),
    ];
    let mut all = Vec::new();
    for (name, label, about, first) in switches {
        all.extend(config.register_bool(name, label, about, first, None, 0).map(|id| Setting { name, id, kind: Kind::Switch }));
    }
    let (label, about) = ("Loot / Beute", "How much lies in a home; normal is as in the original. For homes you have not entered yet. / Wie viel in einem Haus liegt; normal ist wie im Original. Gilt für Häuser, die du noch nicht betreten hast.");
    let amounts = ["Normal / normal", "More / mehr", "A lot / viel"];
    all.extend(config.register_choice("loot", label, about, &amounts, 0, None, 0).map(|id| Setting { name: "loot", id, kind: Kind::Choice }));
    let (label, about) = ("Glint on loot / Beute schimmert", "A small light on what you can take, near you and on your floor. Not in the original. / Ein kleines Licht auf dem, was du mitnehmen kannst, in deiner Nähe und auf deinem Stockwerk. Gibt es im Original nicht.");
    let strengths = ["Off / aus", "Subtle / leicht", "Clear / deutlich"];
    all.extend(config.register_choice("glint", label, about, &strengths, 0, None, 0).map(|id| Setting { name: "glint", id, kind: Kind::Choice }));
    for (name, label, about, first, most, step) in [
        ("alarm_volume", "Alarm volume (%) / Lautstärke des Alarms (%)", "", 50, 100, 5),
        ("marlow_volume", "Marlow's voice (%) / Marlows Stimme (%)", "0 leaves only the subtitle. / 0 lässt nur den Untertitel.", 80, 100, 5),
        ("empty_for_minutes", "Minutes until a home has loot again / Minuten bis es wieder Beute gibt", "336 is a week in the game. / 336 sind eine Woche im Spiel.", 336, 2016, 48),
    ] {
        all.extend(config.register_int(name, label, about, first, 0, most, step, None, 0).map(|id| Setting { name, id, kind: Kind::Number }));
    }
    let about = "A yellow house on the large map for each of the fourteen villas, and on the radar when you are near. Gone while there is nothing left in one. Not in the original. / Ein gelbes Haus auf der großen Karte für jede der vierzehn Villen, und auf dem Radar in der Nähe. Weg, solange dort nichts mehr zu holen ist.";
    all.extend(config.register_bool("villa_marks", "Villas on the map / Villen auf der Karte", about, true, None, 0).map(|id| Setting { name: "villa_marks", id, kind: Kind::Switch }));
    let about = "Somebody wants a certain thing out of a certain home and pays for it at another door. Not in the original. / Jemand will etwas Bestimmtes aus einem bestimmten Haus und bezahlt dafür an einer anderen Tür. Gibt es im Original nicht.";
    all.extend(config.register_bool("jobs", "Break-in jobs / Einbruch-Aufträge", about, false, None, 0).map(|id| Setting { name: "jobs", id, kind: Kind::Switch }));
    let about = "The pink line to a job, when you ask for the way, and the arrow with the distance over its door, as in the game's missions. Off while one of those is on. / Die pinke Linie zum Auftrag, wenn du nach dem Weg fragst, und der Pfeil mit der Entfernung über der Tür, wie in den Missionen des Spiels. Solange eine davon läuft, bleibt beides aus.";
    all.extend(config.register_bool("job_line", "Way to the job, as in missions / Weg zum Auftrag wie in Missionen", about, true, None, 0).map(|id| Setting { name: "job_line", id, kind: Kind::Switch }));
    let about = "With the jobs switched on: he waits at the door, takes the thing and pays you in cash. Off: your money lies at the door. / Wenn die Aufträge an sind: Er wartet an der Tür, nimmt die Ware und bezahlt dich bar. Aus: Dein Geld liegt an der Tür.";
    all.extend(config.register_bool("marlow", "Meet Marlow in person / Marlow persönlich treffen", about, true, None, 0).map(|id| Setting { name: "marlow", id, kind: Kind::Switch }));
    unsafe extern "C" fn asked(_: usize, _: ConfigId) {
        ASKED.store(true, Ordering::Relaxed);
    }
    let about = "With the jobs switched on. Another one than the one you have, if you have not taken anything yet. / Wenn die Aufträge an sind. Ersetzt den jetzigen, solange du noch nichts genommen hast.";
    config.register_button("job_now", "Ask for a job now / Jetzt nach einem Auftrag fragen", about, asked, 0);
    unsafe extern "C" fn way(_: usize, _: ConfigId) {
        phone::WAY.fetch_max(1, Ordering::Relaxed);
    }
    let about = "Draws a line on the map to the home, or to the door where you hand the thing over. / Zeichnet eine Linie auf die Karte, zum Haus oder zu der Tür, an der du die Sache abgibst.";
    config.register_button("job_way", "Show the way to the job / Weg zum Auftrag zeigen", about, way, 0);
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
            let address = unsafe { table.text(32) }.and_then(address_in);
            let Some(host) = crate::host() else { return };
            match address.filter(|address| is_table(*address, |at, size| host.memory().is_readable(at, size))) {
                Some(address) => INTERIORS.store(address, Ordering::Release),
                None => warn("what came as the functions of VI Interiors is not that, and is not used"),
            }
        }
        host.events().subscribe(ANSWER, answered, 0).ok_or("PengVIn does not let the mod hear of VI Interiors")?;
        phone::register(host);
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
        if player_ready {
            phone::tick();
            // SAFETY: the script thread; the author's script waits in its fiber meanwhile.
            unsafe { hi_frame() };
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
        for line in notice::lines(&unsafe { text(message) }) {
            host.toast(&line, NOTICE_MS);
        }
    }
}

/// The author's `Vector3` and `Entity`: packed, so at any address.
type Vector3 = [f32; 4];
type Entity = [u64; 2];

/// # Safety
/// There is a `Vector3`, at any address.
unsafe fn place(at: *const Vector3) -> [f32; 3] {
    // SAFETY: the caller's.
    let [x, y, z, _] = unsafe { at.read_unaligned() };
    [x, y, z]
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_spawn(kind: i32, model: u64, at: *const Vector3, heading: f32, out: *mut Entity) -> bool {
    // SAFETY: a place, room for an entity, and the mod's fiber.
    unsafe {
        let at = place(at);
        let made = if kind == 0 { tasks::spawn_object(model, at) } else { tasks::spawn_ped(model, at, heading, true, 0) };
        out.write_unaligned(made.unwrap_or_default());
        made.is_some()
    }
}

/// A person in one of the outfits of their model, whom nobody sees yet.
#[unsafe(no_mangle)]
unsafe extern "C" fn hi_cast(model: u64, outfit: u32, at: *const Vector3, out: *mut Entity) -> bool {
    // SAFETY: a place, room for an entity, and the mod's fiber.
    unsafe {
        let made = tasks::spawn_ped(model, place(at), 0.0, false, outfit);
        out.write_unaligned(made.unwrap_or_default());
        made.is_some()
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_give(ped: *const Entity, weapon: u32) -> bool {
    // SAFETY: an entity, and the mod's fiber.
    unsafe { tasks::give(ped.read_unaligned(), weapon) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_prompt(button: i32, words: *const c_char) {
    // SAFETY: a text, on the script thread.
    unsafe { tasks::prompt(button, &text(words)) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_play(name: *const c_char, at: *const Vector3, range: f32, volume: f32) -> i32 {
    // SAFETY: a text and a place.
    unsafe { sound::play(&text(name), place(at), range, volume) }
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
        (Some(host), Some(setting)) => match setting.kind {
            Kind::Switch => host.config().get_bool(setting.id).into(),
            Kind::Number => host.config().get_int(setting.id) as i32,
            Kind::Choice => host.config().get_choice(setting.id).min(2) as i32,
        },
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
    // SAFETY: `is_table` found the table there, with all of these functions; it stays for as long as the game runs.
    unsafe { *((table + TABLE_HEAD + at * size_of::<usize>()) as *const *const c_void) }
}

#[unsafe(no_mangle)]
extern "C" fn hi_folder(which: i32) -> *const c_char {
    FOLDERS.get().map_or(c"/nowhere".as_ptr(), |folders| folders[usize::from(which != 0)].as_ptr())
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_mark(at: *const Vector3, name: *const c_char, look: i32) -> u32 {
    // SAFETY: a place and a text, on the script thread.
    unsafe { marks::add(place(at), CStr::from_ptr(name), match look { 1 => marks::Look::Led, 2 => marks::Look::Villa, _ => marks::Look::Job }) }
}

/// How much cash still fits into the wallet; -1 if the game cannot be asked.
#[unsafe(no_mangle)]
extern "C" fn hi_room() -> i64 {
    // SAFETY: the author's script calls it, on the script thread.
    unsafe { purse::room() }.unwrap_or(-1)
}

#[unsafe(no_mangle)]
extern "C" fn hi_bank(number: i32, amount: i32) -> bool {
    phone::pay(number, amount)
}

#[unsafe(no_mangle)]
extern "C" fn hi_cash(number: i32, amount: i32) -> bool {
    phone::cash(number, amount)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_subtitle(words: *const c_char, ms: i32) -> bool {
    // SAFETY: a text.
    let words = unsafe { text(words) };
    phone::subtitle(&words, ms)
}

#[unsafe(no_mangle)]
extern "C" fn hi_banked(number: i32) -> i32 {
    phone::paid(number)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_line(at: *const Vector3) -> bool {
    // SAFETY: a place, or null, on the script thread.
    unsafe {
        if at.is_null() {
            route::stop();
            return false;
        }
        route::start(place(at))
    }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_speak(line: i32, at: *const Vector3) -> u32 {
    // SAFETY: a place.
    let (at, percent) = unsafe { (place(at), hi_setting(c"marlow_volume".as_ptr(), 80)) };
    sound::say(line, at, percent as f32 / 100.0)
}

#[unsafe(no_mangle)]
extern "C" fn hi_hush() {
    sound::hush();
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_goal(words: *const c_char) -> bool {
    // SAFETY: a text.
    let words = unsafe { text(words) };
    phone::goal(&words)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_beam(at: *const Vector3) -> bool {
    // SAFETY: a place on the ground, or null, on the script thread.
    unsafe {
        if at.is_null() {
            beam::remove();
            return false;
        }
        beam::put(place(at))
    }
}

#[unsafe(no_mangle)]
extern "C" fn hi_lined() -> bool {
    // SAFETY: the author's script calls it, on the script thread.
    unsafe { route::there() }
}

#[unsafe(no_mangle)]
extern "C" fn hi_games_line() -> bool {
    // SAFETY: the author's script calls it, on the script thread.
    unsafe { route::games() }
}

#[unsafe(no_mangle)]
extern "C" fn hi_mission() -> bool {
    phone::mission()
}

#[unsafe(no_mangle)]
extern "C" fn hi_marked(mark: u32) -> bool {
    // SAFETY: the author's script calls it, on the script thread.
    unsafe { marks::exists(mark) }
}

#[unsafe(no_mangle)]
extern "C" fn hi_unmark(mark: u32) {
    // SAFETY: as above.
    unsafe { marks::remove(mark) }
}

/// What is in `test.txt` in the mod's folder. No release has that file; with it a run can try a job out.
#[unsafe(no_mangle)]
extern "C" fn hi_test() -> *const c_char {
    static TEXT: OnceLock<CString> = OnceLock::new();
    let read = || {
        let path = std::path::Path::new(host()?.mod_dir()).join("test.txt");
        CString::new(std::fs::read_to_string(path).ok()?).ok()
    };
    TEXT.get_or_init(|| read().unwrap_or_default()).as_ptr()
}

#[unsafe(no_mangle)]
extern "C" fn hi_asked() -> bool {
    ASKED.swap(false, Ordering::Relaxed)
}

#[unsafe(no_mangle)]
extern "C" fn hi_way() -> i32 {
    phone::WAY.swap(0, Ordering::Relaxed)
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_told(words: *const c_char, near: *const c_char, at: *const [f32; 3]) {
    // SAFETY: a text, and another with its place, or null for both.
    unsafe { phone::tell_way(&text(words), (!near.is_null()).then(|| text(near)).as_deref().zip(at.as_ref().copied())) }
}

#[unsafe(no_mangle)]
unsafe extern "C" fn hi_letter(words: *const c_char, replies: i32, again: bool) -> bool {
    // SAFETY: a text, or null.
    let words = (!words.is_null()).then(|| unsafe { text(words) });
    phone::write(words.as_deref(), replies, again)
}

#[unsafe(no_mangle)]
extern "C" fn hi_german() -> bool {
    tasks::is_german()
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Two numbers of eight bytes at an address that only four divide, as in the author's `Strong`.
    #[repr(C, align(8))]
    struct Packed([u32; 9]);

    #[test]
    fn what_the_author_packed_can_be_at_any_address() {
        let mut room = Packed([u32::MAX; 9]);
        let out = (&raw mut room.0[1]).cast::<Entity>();
        assert_eq!(out as usize % 8, 4);
        let mut at = Packed([0; 9]);
        for (number, value) in [1.5f32, -2.0, 30.25, 9.0].into_iter().enumerate() {
            at.0[number + 1] = value.to_bits();
        }
        let at = (&raw const at.0[1]).cast::<Vector3>();
        // SAFETY: a place, and room for an entity; without PengVIn nothing is made.
        unsafe {
            assert_eq!(place(at), [1.5, -2.0, 30.25]);
            assert!(!hi_spawn(0, 1, at, 0.0, out) && !hi_give(out, 1));
            assert_eq!(hi_play(c"none".as_ptr(), at, 1.0, 1.0), 0);
        }
        assert_eq!(room.0, [u32::MAX, 0, 0, 0, 0, u32::MAX, u32::MAX, u32::MAX, u32::MAX]);
    }

    #[repr(C, align(8))]
    struct Table {
        head: [u32; 2],
        functions: [usize; FUNCTIONS.len()],
    }

    #[test]
    fn only_the_table_of_vi_interiors_is_used() {
        const FUNCTION: usize = 0x5000;
        let size = size_of::<Table>() as u32;
        let mut table = Table { head: [size, TABLE_TAG], functions: [FUNCTION; FUNCTIONS.len()] };
        let at = &raw mut table;
        let address = at as usize;
        let there = |at: usize, len: usize| at == FUNCTION || (at >= address && at - address + len <= size as usize);
        assert!(is_table(address, there));
        for (head, fits) in [([size, 0], true), ([size + 8, TABLE_TAG], true), ([size - 8, TABLE_TAG], false), ([size, 7], false), ([0, 0], false)] {
            // SAFETY: the table above.
            unsafe { (*at).head = head };
            assert_eq!(is_table(address, there), fits, "{head:?}");
        }
        // SAFETY: as above.
        unsafe { (*at).head = [size, TABLE_TAG] };
        for wrong in [0, 8, 0x10, address + 1, address + 4, address + 8, usize::MAX - 7] {
            assert!(!is_table(wrong, there), "{wrong:#x}");
        }
        // SAFETY: as above.
        unsafe { (*at).functions[12] = 0 };
        assert!(!is_table(address, there), "a place without a function");
    }

    #[test]
    fn the_event_has_sixteen_digits_in_quotes() {
        assert_eq!(address_in("\"00007f0012345678\""), Some(0x7f00_1234_5678));
        for wrong in ["", "\"", "\"\"", "00007f0012345678", "\"7f0012345678\"", "\"+0007f0012345678\"", "\"0000zf0012345678\""] {
            assert_eq!(address_in(wrong), None, "{wrong}");
        }
    }
}
