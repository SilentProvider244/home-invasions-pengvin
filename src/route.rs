//! The line to the job on the radar and on the large map, in the colour of its mark. It is a route of the game's own, as its missions have.
//!
//! The player's waypoint is left alone. Its route is not drawn for a player on foot either: the game leaves out every route there that has
//! [`NOT_ON_FOOT`], and the waypoint's has it, as have those of its missions. Without that mark the line is there on foot and in a car.
//! In a car the game leads to the mark by itself, see marks.rs; then this line is not needed.

use std::ffi::c_void;
use std::sync::atomic::{AtomicI32, Ordering};

use crate::marks::COLOUR;
use crate::tasks::call;

const INIT_PARAMS: u64 = 0x899A_7A8A_EDA4_3CE7;
const START: u64 = 0x4099_BB3C_F947_ADCE;
const STOP: u64 = 0xFD65_655F_BAC6_75BE;
const HAS: u64 = 0xA622_71C0_366E_CBA9;
const IS_PENDING: u64 = 0x985F_76BA_EAD4_B959;
/// The game has room for four routes, 0 to 3; any other number stops it. 0 is the waypoint's, and other mods have 2.
const SLOTS: [i32; 1] = [3];
/// Where the game puts its route to a mark.
const TO_A_MARK: i32 = 1;
/// What of the route's marks is wanted. The game's own scripts give 1, 4, 9 or 11.
const MARKS: u32 = 1;
#[cfg(test)]
const NOT_ON_FOOT: u32 = 2;
/// A target that is a place: what the game's list of types calls it.
const PLACE: u64 = 0x97EA_D593_B2EF_6F44;
const NONE: i32 = -1;

/// Where the line of this mod is. Only that one is ever taken away.
static OURS: AtomicI32 = AtomicI32::new(NONE);

/// Of a type the game reads only its number.
#[repr(C)]
struct Type {
    unread: [u64; 2],
    number: u64,
}

static PLACE_TYPE: Type = Type { unread: [0; 2], number: PLACE };

/// The place is read as 16 bytes that have to lie on a multiple of 16, 8 bytes after the type.
#[repr(C, align(16))]
struct Target {
    unused: u64,
    of: *const Type,
    place: [u64; 2],
    entity: [u64; 2],
}

/// What the game's start of a route reads.
#[repr(C, align(16))]
struct Params {
    head: [u32; 2],
    slot: i32,
    between: [u32; 4],
    colour: u32,
    marks: u32,
    more: u32,
    settings: *const c_void,
    target: *const *const Type,
    rest: [u64; 2],
}

/// # Safety
/// On the script thread; the slot is one of the four.
unsafe fn used(slot: i32) -> bool {
    // SAFETY: the caller's. If the game does not say, it is not touched.
    unsafe { [HAS, IS_PENDING].iter().any(|ask| call(*ask, &[slot as u64]).is_none_or(|is| is[0] as u8 != 0)) }
}

/// Whether the line is there.
///
/// # Safety
/// On the script thread.
pub unsafe fn there() -> bool {
    let slot = OURS.load(Ordering::Relaxed);
    // SAFETY: the caller's.
    slot != NONE && unsafe { used(slot) }
}

/// Whether the game itself has a route to a mark. It draws that one in a car only.
///
/// # Safety
/// On the script thread.
pub unsafe fn games() -> bool {
    // SAFETY: the caller's.
    unsafe { used(TO_A_MARK) }
}

/// # Safety
/// On the script thread.
pub unsafe fn stop() {
    // SAFETY: the caller's; only a route that is there, as the game does not look.
    unsafe {
        if there() {
            call(STOP, &[OURS.load(Ordering::Relaxed) as u64]);
        }
    }
    OURS.store(NONE, Ordering::Relaxed);
}

/// Draws the line to a place, instead of the one before. False if the game has no room for it now.
///
/// # Safety
/// On the script thread.
pub unsafe fn start([x, y, z]: [f32; 3]) -> bool {
    // SAFETY: the caller's; the game fills in its own values and copies what the target says while it starts the route.
    unsafe {
        stop();
        let Some(slot) = SLOTS.into_iter().find(|slot| !used(*slot)) else { return false };
        let [x, y, z] = [x, y, z].map(|value| u64::from(value.to_bits()));
        let target = Target { unused: 0, of: &raw const PLACE_TYPE, place: [x | y << 32, z], entity: [0; 2] };
        let mut params: Params = std::mem::zeroed();
        let reference = &raw mut params;
        if call(INIT_PARAMS, &[&raw const reference as u64]).is_none() {
            return false;
        }
        (*reference).slot = slot;
        (*reference).colour = COLOUR;
        (*reference).marks = MARKS;
        (*reference).settings = std::ptr::null();
        (*reference).target = &raw const target.of;
        let started = call(START, &[&raw const reference as u64]).is_some();
        if started {
            OURS.store(slot, Ordering::Relaxed);
        }
        started
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::{align_of, offset_of, size_of};

    #[test]
    fn the_game_finds_what_it_reads() {
        assert_eq!((offset_of!(Params, slot), offset_of!(Params, colour), offset_of!(Params, marks)), (0x08, 0x1C, 0x20));
        assert_eq!((offset_of!(Params, settings), offset_of!(Params, target), size_of::<Params>()), (0x28, 0x30, 0x50));
        assert_eq!((offset_of!(Target, place) - offset_of!(Target, of), offset_of!(Target, entity) - offset_of!(Target, of)), (0x08, 0x18));
        assert_eq!((offset_of!(Target, place) % 16, align_of::<Target>(), offset_of!(Type, number)), (0, 16, 0x10));
    }

    #[test]
    fn the_line_is_drawn_on_foot_and_never_in_a_slot_of_others() {
        assert_eq!(MARKS & NOT_ON_FOOT, 0);
        assert!(SLOTS.iter().all(|slot| (0..4).contains(slot) && ![0, TO_A_MARK, 2].contains(slot)));
    }
}
