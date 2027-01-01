//! The column of pink light at the door that a job is about. It is a marker of the game's own, which stays until it is taken away.

use std::ffi::c_void;
use std::sync::atomic::{AtomicU32, Ordering};

use crate::marks::{COLOUR, hash};
use crate::tasks::call;

const CREATE: u64 = 0x3EE3_A8ED_B00C_611A;
const REMOVE: u64 = 0xAD5D_E3C4_D6CD_6A2C;
const CYLINDER: u32 = hash(b"markertype_cylinder");
/// Metres across and up, and how strong it is, from 0 to 1.
const WIDE: f32 = 1.1;
const HIGH: f32 = 3.2;
const STRONG: f32 = 0.55;

static OURS: AtomicU32 = AtomicU32::new(0);

/// Of a type the game reads only its number: that of a marker without a model.
#[repr(C)]
struct Type {
    unread: [u64; 2],
    number: u64,
}

static MARKER: Type = Type { unread: [0; 2], number: 0x5BEA_AD65_474B_79D6 };

/// What the game reads. The three places have to lie on a multiple of 16, and they are 8 bytes off in it.
#[repr(C, align(16))]
struct Params {
    before: u64,
    of: *const Type,
    kind: u32,
    nothing: [u32; 3],
    place: [f32; 4],
    colour: u32,
    nothing_more: [u32; 3],
    turned: [f32; 4],
    size: [f32; 4],
    strong: f32,
    rest: [u32; 7],
}

/// # Safety
/// On the script thread.
pub unsafe fn remove() {
    let marker = OURS.swap(0, Ordering::Relaxed);
    if marker != 0 {
        // SAFETY: the caller's; the number that the game gave.
        unsafe { call(REMOVE, &[u64::from(marker)]) };
    }
}

/// Puts the light there, instead of the one before. The place is on the ground.
///
/// # Safety
/// On the script thread.
pub unsafe fn put([x, y, z]: [f32; 3]) -> bool {
    // SAFETY: the caller's; laid out as the game reads it, which makes its own copy.
    unsafe {
        remove();
        let mut params: Params = std::mem::zeroed();
        params.of = &raw const MARKER;
        params.kind = CYLINDER;
        params.place = [x, y, z, 0.0];
        params.colour = COLOUR;
        params.size = [WIDE, WIDE, HIGH, 0.0];
        params.strong = STRONG;
        let made = call(CREATE, &[(&raw const params.of).cast::<c_void>() as u64]).map_or(0, |made| made[0] as u32);
        let good = made != 0 && made as i32 > 0;
        OURS.store(if good { made } else { 0 }, Ordering::Relaxed);
        good
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::offset_of;

    #[test]
    fn the_game_finds_what_it_reads() {
        let of = offset_of!(Params, of);
        assert_eq!([offset_of!(Params, kind), offset_of!(Params, place), offset_of!(Params, colour)].map(|at| at - of), [0x08, 0x18, 0x28]);
        assert_eq!([offset_of!(Params, turned), offset_of!(Params, size), offset_of!(Params, strong)].map(|at| at - of), [0x38, 0x48, 0x58]);
        assert_eq!((offset_of!(Params, place) % 16, offset_of!(Params, size) % 16, offset_of!(Type, number)), (0, 0, 0x10));
    }
}
