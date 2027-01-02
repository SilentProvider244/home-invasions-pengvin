//! What the mod puts on the map: a mark with a name of its own.

use std::ffi::{CStr, c_char};

use crate::tasks::call;

const BLIP_ADD_FOR_COORDS: u64 = 0x0969_2FFD_AAB2_62AC;
const DOES_BLIP_EXIST: u64 = 0xBF7F_4C4E_327D_05E8;
const REMOVE_BLIP: u64 = 0xB855_5AB5_0D3C_3625;
const BLIP_ADD_MODIFIER: u64 = 0x40E9_21D0_99D2_C9B5;
const BLIP_SET_TEXT: u64 = 0x6D50_6409_F43F_5177;
const SET_BLIP_SPRITE: u64 = 0xF812_ADA3_8B08_B2CD;
const SET_BLIP_SCALE: u64 = 0x84D0_5DA8_2C78_BBE9;
/// The pink of the game's own missions, by its name, for the line. The mark has it from its style.
pub const COLOUR: u32 = 0x0490_DEB3;
/// One of the game's own rules for marks: what is drawn on it is golden. The native that gives a mark another colour does nothing here.
const GOLDEN: u32 = 0x1AD0_5544;
/// The style of the game's own homes, and of VI Interiors' doors.
const HOME: u32 = hash(b"blip_style_safehouse");
/// A house, as the game has it for homes of its own.
const HOUSE: u32 = hash(b"blip_house");
/// A little larger than the others, so that it covers the door that VI Interiors has at the same place.
const SCALE: f32 = 1.3;
const STYLE: u32 = hash(b"blip_style_objective");
/// What the game's own missions give the place to drive to: with it come the route in a car, the point on the radar, and the arrow over the place.
/// The distance under that arrow comes only with a mission. It has a look of its own, so nothing of it is changed here.
const DESTINATION: u32 = hash(b"blip_style_objective_parking_spot");
/// The place is on the ground; the arrow is for what is above it.
const ABOVE: f32 = 1.0;
/// A picture that the game has: with the name of one that it does not have, a mark is there and cannot be seen. VI Interiors has the same for its doors.
const PICTURE: u32 = hash(b"blip_door");
/// Has the radar show a mark only when it is near, then at its edge too. The large map shows it anyway.
const SHORT_RANGE: u32 = hash(b"blip_modifier_short_range");
/// Keeps a mark off the radar: what is near but not in its picture would stick to its edge.
const LARGE_MAP: u32 = hash(b"blip_modifier_pause_map_only");

/// The game's 32-bit hash of a name in small letters.
pub const fn hash(name: &[u8]) -> u32 {
    let (mut hash, mut at) = (0u32, 0);
    while at < name.len() {
        hash = hash.wrapping_add(name[at] as u32);
        hash = hash.wrapping_add(hash << 10);
        hash ^= hash >> 6;
        at += 1;
    }
    hash = hash.wrapping_add(hash << 3);
    hash ^= hash >> 11;
    hash.wrapping_add(hash << 15)
}

/// A text as the game's scripts hand it over: an object that gives its words when it is asked.
#[repr(C)]
struct Text {
    functions: *const [unsafe extern "win64" fn(*const Text, u32) -> *const c_char; 8],
    words: *const c_char,
}

#[repr(C)]
struct TextValue {
    unused: [u64; 3],
    text: *const Text,
}

unsafe extern "win64" fn words(text: *const Text, _: u32) -> *const c_char {
    // SAFETY: the game gives the object back that it was given, during the call.
    unsafe { (*text).words }
}

unsafe extern "win64" fn no_words(_: *const Text, _: u32) -> *const c_char {
    std::ptr::null()
}

static TEXT: [unsafe extern "win64" fn(*const Text, u32) -> *const c_char; 8] = [no_words, no_words, no_words, words, no_words, no_words, no_words, no_words];

/// What a mark is for.
#[derive(Clone, Copy, PartialEq)]
pub enum Look {
    Job,
    /// The player is led there, as the game's missions do it.
    Led,
    Villa,
}

/// Puts a mark on the map; 0 if the game does not. The radar shows it only when it is near, unless it is the one that the player is led to; a villa never.
///
/// # Safety
/// On the script thread.
pub unsafe fn add(mut at: [f32; 3], name: &CStr, look: Look) -> u32 {
    let led = look == Look::Led;
    if led {
        at[2] += ABOVE;
    }
    let [x, y, z] = at.map(|value| u64::from(value.to_bits()));
    let text = Text { functions: &raw const TEXT, words: name.as_ptr() };
    let value = TextValue { unused: [0; 3], text: &raw const text };
    // SAFETY: the caller's; a style and a 16-byte place, a mark's number and a rule, and a text, of which the game makes its own copy.
    unsafe {
        let mark = call(BLIP_ADD_FOR_COORDS, &[u64::from(match look { Look::Led => DESTINATION, Look::Villa => HOME, Look::Job => STYLE }), x | y << 32, z]).map_or(0, |made| made[0] as u32);
        if mark != 0 {
            call(BLIP_SET_TEXT, &[u64::from(mark), &raw const value as u64]);
            if led {
                return mark;
            }
            call(SET_BLIP_SPRITE, &[u64::from(mark), u64::from(if look == Look::Villa { HOUSE } else { PICTURE }), 0]);
            if look == Look::Villa {
                call(BLIP_ADD_MODIFIER, &[u64::from(mark), u64::from(GOLDEN)]);
            }
            call(SET_BLIP_SCALE, &[u64::from(mark), u64::from(SCALE.to_bits())]);
            call(BLIP_ADD_MODIFIER, &[u64::from(mark), u64::from(if look == Look::Villa { LARGE_MAP } else { SHORT_RANGE })]);
        }
        mark
    }
}

/// # Safety
/// On the script thread.
pub unsafe fn exists(mark: u32) -> bool {
    // SAFETY: the caller's.
    mark != 0 && unsafe { call(DOES_BLIP_EXIST, &[u64::from(mark)]) }.is_some_and(|there| there[0] as u8 != 0)
}

/// # Safety
/// On the script thread.
pub unsafe fn remove(mark: u32) {
    let mut mark = u64::from(mark);
    // SAFETY: the caller's; the native takes the number's address.
    unsafe {
        if exists(mark as u32) {
            call(REMOVE_BLIP, &[&raw mut mark as u64]);
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn names_are_hashed_as_the_game_does() {
        assert_eq!((HOME, HOUSE), (0xFA79_D23F, 0x9386_A142));
        // Read from a mission of the game while it led to a place.
        assert_eq!((STYLE, DESTINATION), (0x1857_A152, 0x7137_B254));
        assert_eq!((LARGE_MAP, SHORT_RANGE), (0xB170_E8AF, 0x5252_1B55));
        assert_eq!((hash(b"blip_modifier_short_range"), hash(b"blip_style_safehouse")), (0x5252_1B55, 0xFA79_D23F));
    }

    #[test]
    fn the_game_finds_the_words() {
        let text = Text { functions: &raw const TEXT, words: c"Auftrag".as_ptr() };
        // SAFETY: the text above, asked as the game asks.
        let found = unsafe { CStr::from_ptr(((*text.functions)[3])(&raw const text, 0)) };
        assert_eq!(found, c"Auftrag");
        assert_eq!(std::mem::offset_of!(TextValue, text), 0x18);
    }
}
