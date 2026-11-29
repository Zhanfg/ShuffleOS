#![no_std]
#![deny(unsafe_op_in_unsafe_fn)]
#[cfg(all(feature = "ffi", not(target_os = "none")))]
extern crate std;
pub mod audio;
pub mod lyrics;
pub mod player;
pub mod fat;
pub mod fat_write;
pub mod fx;
pub mod hal;
pub mod kernel;
pub mod library;
pub mod wave;
pub mod aiff;
pub mod mix;
pub mod update;
pub mod msc;
pub mod system;
pub mod journal;
pub mod boot;
pub mod tuning;
pub mod metadata;
#[cfg(feature = "ffi")]
mod ffi;
#[cfg(feature = "ffi")]
mod virtual_test;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Error {
    Invalid,
    Io,
    Bounds,
    Unsupported,
    Cycle,
    Capacity,
}

#[cfg(all(feature = "ffi", not(test), target_os = "none"))]
#[panic_handler]
fn panic(_: &core::panic::PanicInfo<'_>) -> ! {
    // No board-specific reset register assumptions.
    loop { core::hint::spin_loop(); }
}
