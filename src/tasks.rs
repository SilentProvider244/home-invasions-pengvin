//! Calls of the game's natives, and what ViceHook does with several of them: making a thing or a person, giving a weapon, and a button with words.

use std::sync::Mutex;
use std::sync::atomic::{AtomicBool, Ordering};

use crate::{host, warn};

const GET_CURRENT_LANGUAGE: u64 = 0x397C_A033_246E_825A;
/// What the native gives for German: the hash of the language's short name, "de" or "de-de"; 2 is its number in older lists.
const GERMAN: [u64; 3] = [0x64CB_58DA, 0x2FCD_635A, 2];

const CREATE_PED: u64 = 0x84FA_C91E_D5FE_7B56;
const SET_ENTITY_VISIBLE: u64 = 0x37B2_7ED0_E86B_4B03;
/// The type of the task that makes a person, as the running script's program names it.
const PED_TASK: u64 = 0x50C4_00F3_3D4A_0D55;
const OBJECT_TASK: u64 = 0x5A67_CA80_1EB4_3EC7;
const VEHICLE_TASK: u64 = 0xB160_382E_3F59_FF92;
const GIVE_TASK: u64 = 0x8DD8_5191_8FCD_CCA4;
const CREATE_OBJECT: u64 = 0xB5D9_3148_0F97_5EE7;
const GIVE_ITEM: u64 = 0xF6B9_0B9A_3B4F_8493;
const HAS_PED_GOT_WEAPON: u64 = 0x770B_D743_7213_4FD0;
/// `(button, text)`, and the lock that the game's native for it holds.
const SET_PROMPT: usize = 0x20F_48D0;
const SET_PROMPT_START: [u8; 13] = [0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x89, 0xD3, 0xE8];
const PROMPT_LOCK: usize = 0xAAD_44E0;
const LOCK: usize = 0x4B40;
const UNLOCK: usize = 0x4D9_DAB0;
/// The game's functions that hold on to a task and let go of it: `(holder of 16 bytes, task)`.
const PIN: usize = 0x381_A110;
const UNPIN: usize = 0x205_D410;
/// Gives what one wears a name of 12 bytes, for the native that makes a person: `(where to, model, outfit)`.
const OUTFIT: usize = 0x279_46F0;
const OUTFIT_START: [u8; 16] = [0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xCE, 0x48, 0xB8, 0, 0, 0, 0, 0, 0];
/// That name for whatever the game likes.
const ANY_OUTFIT: [u64; 2] = [0, 0xFF0F_0403];
const MOST_FRAMES: u32 = 300;
/// State of a task that is done.
const IS_DONE: u64 = 5;

static IS_GERMAN: AtomicBool = AtomicBool::new(false);

/// Asks the game for its language.
///
/// # Safety
/// On the script thread.
pub unsafe fn ask_language() {
    // SAFETY: the caller's; the native takes nothing.
    let language = unsafe { call(GET_CURRENT_LANGUAGE, &[]) }.map(|found| found[0] & 0xFFFF_FFFF);
    IS_GERMAN.store(language.is_some_and(|language| GERMAN.contains(&language)), Ordering::Relaxed);
}

pub fn is_german() -> bool {
    IS_GERMAN.load(Ordering::Relaxed)
}

/// Gives the frame back to the game, from the mod's fiber.
pub fn next_frame() -> bool {
    host().is_some_and(|host| host.fibers().wait(0.0))
}

pub fn read(address: usize, out: &mut [u8]) -> bool {
    host().is_some_and(|host| host.memory().read(address, out))
}

/// # Safety
/// On the script thread; the arguments must be what the native takes.
pub unsafe fn call(native: u64, arguments: &[u64]) -> Option<[u64; 16]> {
    let natives = host()?.natives();
    let mut results = [0; 16];
    // SAFETY: the caller's.
    (natives.exists(native) && unsafe { natives.invoke(native, arguments, &mut results) }).then_some(results)
}

/// Reads one value of the game's, if it can be read.
fn value(address: usize) -> Option<u64> {
    let mut bytes = [0; 8];
    (address > 0x1_0000 && read(address, &mut bytes)).then(|| u64::from_le_bytes(bytes))
}

fn short(address: usize) -> Option<u32> {
    value(address & !7).map(|both| if address & 4 == 0 { both as u32 } else { (both >> 32) as u32 })
}

/// The program of the script that runs now. The thread's own block of memory has its context, whose fifth function gives it.
fn program() -> Option<usize> {
    let host = host()?;
    let context = value(host.memory().title_tls_block().checked_add(0x1478)?)? as usize;
    let function = value(value(context)? as usize + 0x20)? as usize;
    let title = host.title_base();
    if !(title..title + host.title_image_size() as usize).contains(&function) {
        return None;
    }
    // SAFETY: a function of the game's that takes only the context, on its own thread.
    let program = unsafe { host.memory().call_win64(function, &[context as u64]) }.ok()? as usize;
    (program != 0).then_some(program)
}

/// The number that this script's program has for a type. It is looked for once in a program, as that is a long list.
fn number_of(kind: u64) -> Option<u32> {
    static KNOWN: Mutex<Option<(usize, u64, u32)>> = Mutex::new(None);
    let program = program()?;
    let mut known = KNOWN.lock().unwrap_or_else(|broken| broken.into_inner());
    if let Some((_, _, number)) = known.filter(|(of, what, _)| (*of, *what) == (program, kind)) {
        return Some(number);
    }
    let number = look_up(program, kind)?;
    *known = Some((program, kind, number));
    Some(number)
}

fn look_up(program: usize, kind: u64) -> Option<u32> {
    const RECORD: usize = 136;
    let (count, table) = (short(program + 0x144)?, value(program + 0x148)? as usize);
    for entry in (0..count.min(64) as usize).map(|at| table + at * 24) {
        let (module, first, end) = (value(entry)? as usize, short(entry + 0x10)?, short(entry + 0x14)?);
        let Some(records) = value(module + 0x30).filter(|records| *records != 0) else { continue };
        if end <= first || end - first > 200_000 {
            continue;
        }
        let mut names = vec![0; (end - first) as usize * RECORD];
        if !read(records as usize, &mut names) {
            continue;
        }
        let is_it = |record: &[u8]| record[0x10..0x18] == kind.to_le_bytes();
        if let Some(at) = names.chunks_exact(RECORD).position(is_it) {
            return Some(first + at as u32);
        }
    }
    None
}

/// Where a held task is now.
fn task_at(handle: u32) -> Option<usize> {
    let heap = value(host()?.memory().title_tls_block().checked_add(0x1470)?)? as usize;
    let (slots, size) = (value(heap + 0x1610)? as usize, short(heap + 0x161C)? as usize);
    if !(8..=0x1000).contains(&size) {
        return None;
    }
    let task = value(slots + (handle >> 4 & 0xFF_FFFF) as usize * size)? & 0x00FF_FFFF_FFFF_FFFF;
    (task != 0).then_some(task as usize)
}

/// Waits until the game has done a task, and gives what it made.
unsafe fn finish(task: usize) -> Option<[u64; 2]> {
    let host = host()?;
    let base = host.title_base();
    let mut holder = [0u64; 4];
    let mut hold = |function: usize, task: usize| {
        // SAFETY: the game's own functions for this, on its script thread; the holder is there until the end.
        unsafe { host.memory().call_win64(base + function, &[holder.as_mut_ptr() as u64, task as u64]) }.ok().map(|_| holder[0] as u32)
    };
    if !host.memory().is_readable(task, 0x40) {
        return None;
    }
    let handle = hold(PIN, task).filter(|handle| *handle != 0)?;
    for _ in 0..MOST_FRAMES {
        if let Some(at) = task_at(handle)
            && value(at + 0x10).is_some_and(|state| state >> 16 & 0xFF == IS_DONE)
        {
            let result = (value(at + 0x20), value(at + 0x28), value(at + 0x30));
            hold(UNPIN, 0);
            return match result {
                (Some(0), Some(a), Some(b)) => Some([a, b]),
                _ => None,
            };
        }
        if !next_frame() {
            break;
        }
    }
    hold(UNPIN, 0);
    None
}

fn number_or_say(kinds: &[u64]) -> Option<u64> {
    static TOLD: AtomicBool = AtomicBool::new(false);
    let number = kinds.iter().find_map(|kind| number_of(*kind));
    if number.is_none() && !TOLD.swap(true, Ordering::Relaxed) {
        warn("nothing can be made: the script that runs does not know the task for it");
    }
    number.map(u64::from)
}

fn cells([x, y, z]: [f32; 3]) -> [u64; 2] {
    [u64::from(x.to_bits()) | u64::from(y.to_bits()) << 32, u64::from(z.to_bits())]
}

/// What the game calls an outfit of a model; any, if it cannot be asked.
unsafe fn outfit_of(model: u64, outfit: u32) -> [u64; 2] {
    let Some(host) = host().filter(|_| outfit != 0) else { return ANY_OUTFIT };
    let (function, mut starts, mut name) = (host.title_base() + OUTFIT, [0; 16], [0u64; 4]);
    if !read(function, &mut starts) || starts != OUTFIT_START {
        return ANY_OUTFIT;
    }
    // SAFETY: the game's own function for this, on its script thread; it writes 12 bytes.
    let done = unsafe { host.memory().call_win64(function, &[name.as_mut_ptr() as u64, model, u64::from(outfit)]) }.is_ok();
    if done && name[0] as u32 == outfit { [name[0], name[1] & 0xFFFF_FFFF] } else { ANY_OUTFIT }
}

/// Makes a person, which takes a few frames.
///
/// # Safety
/// In the mod's fiber on the script thread, as the two below.
pub unsafe fn spawn_ped(model: u64, at: [f32; 3], heading: f32, seen: bool, outfit: u32) -> Option<[u64; 2]> {
    let ([a, b], number) = (cells(at), number_or_say(&[PED_TASK])?);
    // SAFETY: the caller's.
    let [wears, more] = unsafe { outfit_of(model, outfit) };
    // As ViceHook asks for it, with flags as the game's own scripts give them.
    let values = [model, a, b, u64::from(heading.to_bits()), 1, 0, 1, 0, wears, more, 1, 0, 0, number];
    // SAFETY: the caller's; the values are what the native takes.
    unsafe {
        let task = call(CREATE_PED, &values)?[0] as usize;
        let made = finish(task).filter(|made| *made != [0; 2])?;
        // The game makes them unseen. To hide them once more would count twice, and then to show them once is not enough.
        if seen {
            call(SET_ENTITY_VISIBLE, &[made[0], made[1], 1]);
        }
        Some(made)
    }
}

/// Makes a thing.
///
/// # Safety
/// As [`spawn_ped`].
pub unsafe fn spawn_object(model: u64, at: [f32; 3]) -> Option<[u64; 2]> {
    let ([a, b], number) = (cells(at), number_or_say(&[OBJECT_TASK])?);
    // SAFETY: the caller's; the values are what the native takes.
    unsafe {
        let task = call(CREATE_OBJECT, &[model, a, b, 0, 1, 0, 0, 0, 0, 0, number])?[0] as usize;
        finish(task).filter(|made| *made != [0; 2])
    }
}

/// Gives a person a weapon, as the game's own cheats do.
///
/// # Safety
/// As [`spawn_ped`].
pub unsafe fn give(ped: [u64; 2], weapon: u32) -> bool {
    let Some(number) = number_or_say(&[GIVE_TASK, VEHICLE_TASK]) else { return false };
    let request = [0, 0, 0, 0, weapon, 0, 2, u32::MAX, 0, 0xE4DF_46D5, 0, 0u32];
    let mut values = [0; 10];
    values[..2].copy_from_slice(&ped);
    for (cell, two) in values[2..8].iter_mut().zip(request.chunks_exact(2)) {
        *cell = u64::from(two[0]) | u64::from(two[1]) << 32;
    }
    values[9] = number;
    // SAFETY: the caller's; the values are what the natives take.
    unsafe {
        let Some(task) = call(GIVE_ITEM, &values).map(|made| made[0] as usize) else { return false };
        finish(task).is_some() && call(HAS_PED_GOT_WEAPON, &[ped[0], ped[1], u64::from(weapon), 0, 0]).is_some_and(|found| found[0] & 0xFFFF_FFFF != 0)
    }
}

/// Gives one of the game's buttons words of our own, as VISE does: the native for it knows only the game's texts, so this is the function behind
/// it, under the same lock.
///
/// # Safety
/// On the script thread.
pub unsafe fn prompt(button: i32, words: &str) {
    let (Some(host), Ok(words)) = (host(), std::ffi::CString::new(words)) else { return };
    let base = host.title_base();
    let mut there = [0; 13];
    if words.as_bytes().len() > 255 || !read(base + SET_PROMPT, &mut there) || there != SET_PROMPT_START {
        return warn("a button has no words: the game's function for it is not as expected");
    }
    let lock = (base + PROMPT_LOCK) as u64;
    // SAFETY: the game's own functions, with what they take, on its script thread.
    unsafe {
        let run = |function: usize, values: &[u64]| host.memory().call_win64(base + function, values).is_ok();
        if run(LOCK, &[lock]) {
            run(SET_PROMPT, &[button as u64, words.as_ptr() as u64]);
            run(UNLOCK, &[lock]);
        }
    }
}
