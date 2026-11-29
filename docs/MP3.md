# MP3 decoding

minimp3 (lieff/minimp3) pinned to commit 48e3a085f0e1a99446b34614e1e7f17f09dc2e82, CC0-1.0, vendored with license. No SIMD, Layer III only, scalar floating-point implementation. The wrapper provides bounded streaming input and caller-owned PCM workspace; actual S5L8443 RAM, stack and real-time performance are not established. ID3v2/v1 skipping is basic; no gapless trimming, free-format guarantee, corruption recovery or seeking. Sample-rate/channel changes are rejected.

The generic decoder callback feeds the existing player and preserves backpressure. WAV compatibility is retained. Cloud tests encode synthetic tones using FFmpeg and compare decoded PCM waveform to FFmpeg; ARM cross-compilation is not hardware performance proof. QEMU existing playback test remains WAV-only unless explicitly extended. No hardware flash output.

First FFmpeg test exposed the expected untrimmed Xing/LAME delay and padding: 47,232 vs 44,100 frames at 44.1 kHz. Tests distinguish tagged fixtures (up to 1105 samples of codec delay plus two MPEG frames of metadata/alignment) and no-Xing fixtures (exact length required); both must pass waveform and amplitude checks. This is not a gapless implementation.
