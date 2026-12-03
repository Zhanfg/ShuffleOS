# ShuffleOS

Independent firmware research for iPod shuffle 4G (A1373 / S5L8443).

Goal: USB drag-and-drop music, no iTunes, native playback of MP3, AAC, ALAC, WAV, AIFF, FLAC, Ogg Vorbis and Opus, subject to hardware profiling.

## Current milestone (M1)

- M0 is complete. Hardware identification, stock firmware inventory, portable core tests, and ARM compile checks are documented.
- The M1 read-only device evidence and ARMv6 RAM probe are merged. GitHub Actions builds and statically checks both RAM-only probe variants. [Bring-up research](docs/S5L8443_BRINGUP_RESEARCH.md)
- The first reversible device session is pending verification of the stock restore path on the session host and separate user confirmation for any Bootloader modification or forced DFU. The CPU target remains provisional until the probe reports the silicon MIDR. [M1 runbook](docs/M1_RUNBOOK.md)

See [roadmap](docs/ROADMAP.md). Do not flash any CI artifact.

Hardware evidence and read-only inventory: [docs/HARDWARE.md](docs/HARDWARE.md).

Portable PCM16 WAV stream reader and MSE observations: [docs/MSE_AND_AUDIO.md](docs/MSE_AND_AUDIO.md).

PCM playback pipeline and ARM QEMU verification: [docs/PLAYBACK.md](docs/PLAYBACK.md).

MP3 streaming decoder and generic PCM interface: [docs/MP3.md](docs/MP3.md).

FLAC decoder and read-only FAT32 prototype: [docs/STORAGE_FLAC.md](docs/STORAGE_FLAC.md).

Native-rate PCM and AIFF: [docs/PCM_RATES.md](docs/PCM_RATES.md).

See [integrated music session](docs/SESSION.md), [extended reference codecs](docs/EXTENDED_CODECS.md), and [music library](docs/LIBRARY.md).

Rust-first firmware migration: [architecture and verification](docs/RUST_MIGRATION.md).
