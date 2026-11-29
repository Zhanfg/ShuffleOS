# Ogg Opus software path

Reference libopus 1.5.2, pinned official release SHA-256 65c1d2f78b9f2fb20082c38cbe47c951ad5839345876e46941612ee87f9a7ce1; BSD-3-Clause, source obtained from Xiph in CI. Host and ARM Linux builds use fixed-point libopus, no hardware assumption. Library uses caller-provided decoder arena; wrapper has fixed 8192-byte packet and 120-ms stereo PCM buffers. The linked codec may need additional stack/heap or platform functions; freestanding link remains unverified.

Ogg page CRC, sequence, serial, continuation, single stream, OpusHead/Tags, pre-skip and final granule trimming. Output 48 kHz PCM16 (Opus decode API clock), no rate conversion. Mapping family 0 mono/stereo; rejects chained/multiplexed streams, nonzero header gain, oversized packets/tags and nonstandard header layout. No seeking, no replaygain, no network. Tests exercise FFmpeg generated files, compare length and waveform with FFmpeg, and reject corrupted CRC. No iPod hardware playback claim.
