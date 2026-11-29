# ShuffleOS

Independent firmware research for iPod shuffle 4G (A1373 / S5L8443).

Goal: USB drag-and-drop music, no iTunes, native playback of MP3, AAC, ALAC, WAV, AIFF, FLAC, Ogg Vorbis and Opus, subject to hardware profiling.

## Current milestone: M0
- Portable audio container signature probe and host tests.
- Compile the same freestanding core for a provisional ARMv7-A target.
- No bootable image, no hardware drivers, no NAND writes. CPU target is provisional until verified.
- Upstream research reference: https://github.com/NyanSatan/S5Late-8723 (no explicit license; not vendored).
- All builds run on GitHub-hosted Actions. No self-hosted runner.

See [roadmap](docs/ROADMAP.md). Do not flash any CI artifact.

Hardware evidence and read-only inventory: [docs/HARDWARE.md](docs/HARDWARE.md).

Portable PCM16 WAV stream reader and MSE observations: [docs/MSE_AND_AUDIO.md](docs/MSE_AND_AUDIO.md).

PCM playback pipeline and ARM QEMU verification: [docs/PLAYBACK.md](docs/PLAYBACK.md).

MP3 streaming decoder and generic PCM interface: [docs/MP3.md](docs/MP3.md).

FLAC decoder and read-only FAT32 prototype: [docs/STORAGE_FLAC.md](docs/STORAGE_FLAC.md).

Native-rate PCM and AIFF: [docs/PCM_RATES.md](docs/PCM_RATES.md).

See [integrated music session](docs/SESSION.md), [extended reference codecs](docs/EXTENDED_CODECS.md), and [music library](docs/LIBRARY.md).

Rust-first firmware migration: [architecture and verification](docs/RUST_MIGRATION.md).
