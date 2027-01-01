//! How much more cash the player can carry, as the game itself has it: the limit is not in this mod.
//!
//! The game keeps money as an item in the player's inventory. Before it books some, it looks for the places that take it and for how much fits into
//! each. Here it is asked only that, for the wallet, and nothing is booked. VISE asks the same way how much the bank account takes; the addresses
//! and the layout of the list are known from there and from Kerosene (ACDevkit, MIT). Each function is checked by its first bytes before it is used.

use std::ffi::c_void;

use crate::host;
use crate::tasks::read;

const INVENTORY: (usize, [u8; 8]) = (0x02ED_E700, [0x48, 0x8B, 0x05, 0x31, 0x87, 0xC7, 0x07, 0x48]);
const READY: (usize, [u8; 8]) = (0x0012_9270, [0x48, 0x89, 0xD0, 0x48, 0x85, 0xD2, 0x74, 0x0A]);
const DEFINITION: (usize, [u8; 8]) = (0x0333_8D40, [0x56, 0x48, 0x8B, 0x05, 0x58, 0xE8, 0x87, 0x07]);
const FIND_PLACES: (usize, [u8; 8]) = (0x008F_8C70, [0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57]);
const FREE: (usize, [u8; 8]) = (0x04D9_C130, [0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC]);
/// The names of the money and of the wallet, as the game's hash.
const CASH: u32 = 0x7C40_7083;
const WALLET: u32 = 0x96F2_DE61;
/// More than anybody can carry.
const ALL: i64 = 999_999_999;
/// What the game's list has room for before it takes memory of its own.
const OWN: usize = 4;

/// Of a place only these are read: whether it is one, how much fits, and its number.
#[repr(C)]
#[derive(Clone, Copy)]
struct Place {
    key: [u64; 2],
    item: [u64; 2],
    fits: i64,
    more: u64,
    number: u32,
    rest: u32,
}

#[repr(C, align(16))]
struct Places {
    room: u32,
    count: u32,
    first: *mut Place,
    own: [Place; OWN],
}

fn sum(places: &[Place]) -> i64 {
    places.iter().filter(|place| place.number != 0 && !place.key.contains(&0) && place.fits > 0).fold(0, |sum, place| (sum + place.fits.min(ALL)).min(ALL))
}

/// How much fits into the wallet; nothing if the game cannot be asked now, or is another version.
///
/// # Safety
/// On the script thread.
pub unsafe fn room() -> Option<i64> {
    let base = host()?.title_base();
    for (at, starts) in [INVENTORY, READY, DEFINITION, FIND_PLACES, FREE] {
        let mut bytes = [0; 8];
        if !read(base + at, &mut bytes) || bytes != starts {
            return None;
        }
    }
    let number = |at: usize| {
        let mut bytes = [0; 8];
        (at > 0x1_0000 && read(at, &mut bytes)).then(|| u64::from_le_bytes(bytes))
    };
    // SAFETY: the game's own functions, checked above, with what it gives them itself; the list is as large as it expects.
    unsafe {
        let inventory = std::mem::transmute::<usize, extern "win64" fn() -> usize>(base + INVENTORY.0)();
        let (id, storage, query) = (number(inventory + 0x0C)? as u32, number(inventory + 0x10)?, number(inventory + 0x198)?);
        if query < 0x1_0000 || std::mem::transmute::<usize, extern "win64" fn(u32, u64) -> u32>(base + READY.0)(id, storage) == 0 {
            return None;
        }
        let wallet = std::mem::transmute::<usize, extern "win64" fn(u32) -> *const c_void>(base + DEFINITION.0)(WALLET);
        if wallet.is_null() {
            return None;
        }
        let mut places: Places = std::mem::zeroed();
        let list = &raw mut places;
        (*list).room = OWN as u32;
        (*list).first = (&raw mut (*list).own).cast();
        type Find = extern "win64" fn(u64, u32, i64, *mut Places, *const c_void, *const c_void) -> u8;
        let found = std::mem::transmute::<usize, Find>(base + FIND_PLACES.0)(query, CASH, ALL, list, wallet, std::ptr::null());
        let (first, count) = ((*list).first, (*list).count as usize);
        // No place at all is a full wallet.
        let fits = if found == 0 || first.is_null() || count == 0 { 0 } else { sum(std::slice::from_raw_parts(first, count.min(64))) };
        if !first.is_null() && first != (&raw mut (*list).own).cast() {
            std::mem::transmute::<usize, extern "win64" fn(*mut c_void)>(base + FREE.0)(first.cast());
        }
        Some(fits)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::mem::{offset_of, size_of};

    #[test]
    fn the_list_is_laid_out_as_the_game_has_it() {
        assert_eq!((size_of::<Place>(), offset_of!(Place, fits), offset_of!(Place, number)), (0x38, 0x20, 0x30));
        assert_eq!((offset_of!(Places, count), offset_of!(Places, first), offset_of!(Places, own)), (4, 8, 0x10));
    }

    #[test]
    fn only_places_that_are_there_count() {
        let place = Place { key: [1, 2], item: [0; 2], fits: 300, more: 0, number: 7, rest: 0 };
        let none = [Place { number: 0, ..place }, Place { key: [0, 2], ..place }, Place { fits: -5, ..place }];
        assert_eq!((sum(&[place, place]), sum(&none), sum(&[])), (600, 0, 0));
        assert_eq!(sum(&[Place { fits: i64::MAX, ..place }, place]), ALL);
    }
}
