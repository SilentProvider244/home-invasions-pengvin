//! The alarm's two sounds and Marlow's voice, at a place in the world.

use std::sync::{Mutex, OnceLock};

use pengvin_mod::Host;

use crate::{host, warn};

struct Clip {
    name: &'static str,
    rate: u32,
    channels: u16,
    samples: Vec<f32>,
}

/// What plays: PengVIn plays a sound once, so it is started again whenever it ends.
struct Playing {
    id: i32,
    clip: usize,
    at: [f32; 3],
    range: f32,
    volume: f32,
    voice: u32,
}

static CLIPS: OnceLock<Vec<Clip>> = OnceLock::new();
/// What Marlow says, by the number of the line: the first is 1. A file that is missing is silent, there is the subtitle.
static LINES: OnceLock<Vec<Option<Clip>>> = OnceLock::new();
/// The voice that is speaking, and where its sound is.
static SPEAKS: Mutex<u32> = Mutex::new(0);
const LINE_COUNT: usize = 22;
const HEARD_FROM: f32 = 25.0;

static PLAYING: Mutex<(i32, Option<Playing>)> = Mutex::new((0, None));

fn playing() -> std::sync::MutexGuard<'static, (i32, Option<Playing>)> {
    PLAYING.lock().unwrap_or_else(|broken| broken.into_inner())
}

/// Reads a WAV file with samples of 16 bits.
fn read(name: &'static str, file: &[u8]) -> Option<Clip> {
    let two = |at: usize| Some(u16::from_le_bytes(file.get(at..at + 2)?.try_into().ok()?));
    let four = |at: usize| Some(u32::from_le_bytes(file.get(at..at + 4)?.try_into().ok()?));
    if file.get(..4)? != b"RIFF" || file.get(8..12)? != b"WAVE" {
        return None;
    }
    let (mut at, mut form) = (12, None);
    loop {
        let (kind, size) = (file.get(at..at + 4)?, four(at + 4)? as usize);
        match kind {
            b"fmt " if two(at + 8)? == 1 && two(at + 22)? == 16 => form = Some((two(at + 10)?, four(at + 12)?)),
            b"data" => {
                let (channels, rate) = form?;
                let data = &file[at + 8..(at + 8 + size).min(file.len())];
                let samples = data.chunks_exact(2).map(|two| f32::from(i16::from_le_bytes([two[0], two[1]])) / 32768.0).collect();
                return Some(Clip { name, rate, channels, samples });
            }
            _ => {}
        }
        at += 8 + size + size % 2;
    }
}

pub fn load(host: &Host) {
    let folder = std::path::Path::new(host.mod_dir()).join("HomeInvasions");
    let clips = ["beep.wav", "siren.wav"].into_iter().filter_map(|name| {
        let clip = std::fs::read(folder.join(name)).ok().and_then(|file| read(name, &file));
        if clip.is_none() {
            warn(&format!("{name} cannot be read, so it is silent"));
        }
        clip
    });
    let _ = CLIPS.set(clips.collect());
    let lines: Vec<_> = (1..=LINE_COUNT).map(|line| std::fs::read(folder.join(format!("voices/{line:02}.wav"))).ok().and_then(|file| read("voice", &file))).collect();
    let silent = lines.iter().filter(|line| line.is_none()).count();
    if silent > 0 {
        warn(&format!("{silent} of Marlow's {LINE_COUNT} lines have no sound, they are subtitles only"));
    }
    let _ = LINES.set(lines);
}

fn start(sound: &mut Playing) {
    let (Some(host), Some(clip)) = (host(), CLIPS.get().and_then(|clips| clips.get(sound.clip))) else { return };
    let [x, y, z] = sound.at;
    sound.voice = host.audio().spatial_play_at(&clip.samples, clip.rate, clip.channels, x, y, z, 2.0, sound.range, sound.volume).unwrap_or(0);
}

/// Starts a sound that goes on until it is stopped; its number, or 0.
pub fn play(name: &str, at: [f32; 3], range: f32, volume: f32) -> i32 {
    let Some(clip) = CLIPS.get().and_then(|clips| clips.iter().position(|clip| clip.name == name)) else { return 0 };
    let mut now = playing();
    end(&mut now.1);
    now.0 += 1;
    let mut sound = Playing { id: now.0, clip, at, range, volume, voice: 0 };
    listener();
    start(&mut sound);
    now.1 = Some(sound);
    now.0
}

fn end(sound: &mut Option<Playing>) {
    if let (Some(sound), Some(host)) = (sound.take(), host())
        && sound.voice != 0
    {
        host.audio().spatial_stop_voice(sound.voice);
    }
}

pub fn stop(id: i32) -> bool {
    let mut now = playing();
    let is_it = now.1.as_ref().is_some_and(|sound| sound.id == id);
    if is_it {
        end(&mut now.1);
    }
    is_it
}

pub fn stop_all() {
    end(&mut playing().1);
    hush();
}

/// Marlow says a line, instead of the one before. How long it is, in milliseconds; 0 if it has no sound.
pub fn say(line: i32, [x, y, z]: [f32; 3], volume: f32) -> u32 {
    hush();
    let clip = usize::try_from(line - 1).ok().and_then(|at| LINES.get()?.get(at)?.as_ref());
    let (Some(host), Some(clip)) = (host(), clip) else { return 0 };
    if volume <= 0.0 {
        return 0;
    }
    listener();
    let voice = host.audio().spatial_play_at(&clip.samples, clip.rate, clip.channels, x, y, z, 2.0, HEARD_FROM, volume).unwrap_or(0);
    *SPEAKS.lock().unwrap_or_else(|broken| broken.into_inner()) = voice;
    if voice == 0 { 0 } else { (clip.samples.len() as u64 * 1000 / u64::from(clip.rate.max(1) * u32::from(clip.channels.max(1)))) as u32 }
}

/// He stops in the middle of it.
pub fn hush() {
    let voice = std::mem::take(&mut *SPEAKS.lock().unwrap_or_else(|broken| broken.into_inner()));
    if let Some(host) = host().filter(|_| voice != 0) {
        host.audio().spatial_stop_voice(voice);
    }
}

/// Whether a voice of his still sounds, so that the camera has to be told.
fn speaks(host: &Host) -> bool {
    let voice = *SPEAKS.lock().unwrap_or_else(|broken| broken.into_inner());
    voice != 0 && host.audio().spatial_is_playing(voice)
}

pub fn volume(id: i32, volume: f32) -> bool {
    let mut now = playing();
    let Some(sound) = now.1.as_mut().filter(|sound| sound.id == id) else { return false };
    sound.volume = volume;
    host().is_some_and(|host| host.audio().spatial_set_volume(sound.voice, volume))
}

/// Tells PengVIn where the camera is and looks.
fn listener() {
    const FORWARD: usize = 1;
    let Some(host) = host() else { return };
    let read = |address: usize, out: &mut [u8]| host.memory().read(address, out);
    let title = pengvin_mod::title::Scene { base: host.title_base(), read: &read, write: &|_, _| false };
    if let Some(pose) = title.camera() {
        let ([x, y, z], [ahead_x, ahead_y, _]) = (pose.position, pose.rows[FORWARD]);
        host.audio().spatial_set_listener(x, y, z, f64::from(-ahead_x).atan2(f64::from(ahead_y)) as f32);
    }
}

/// Every frame.
pub fn listen() {
    let mut now = playing();
    if let (Some(sound), Some(host)) = (now.1.as_mut(), host()) {
        listener();
        if !host.audio().spatial_is_playing(sound.voice) {
            start(sound);
        }
    } else if let Some(host) = host()
        && speaks(host)
    {
        listener();
    }
}

#[cfg(test)]
mod tests {
    #[test]
    fn the_sounds_can_be_read() {
        for name in ["beep.wav", "siren.wav"] {
            let file = std::fs::read(format!("{}/dist/home-invasions/HomeInvasions/{name}", env!("CARGO_MANIFEST_DIR"))).unwrap();
            let clip = super::read(name, &file).unwrap();
            let seconds = clip.samples.len() as f32 / f32::from(clip.channels) / clip.rate as f32;
            assert!(seconds > 0.2 && clip.samples.iter().any(|sample| sample.abs() > 0.05), "{name}: {seconds} s");
        }
    }
}
