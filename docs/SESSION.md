# Integrated music session

Five existing decoder paths (WAV, AIFF, MP3, FLAC, Opus) use one FAT-backed music session, shared codec-state union, caller-owned arena, pause/resume, stop, Q15 attenuation and stable output backpressure. Unsupported formats are rejected explicitly, not silently treated as playable. The FAT scan emits an ephemeral index; persistent resume, playlists and shuffle ordering are still separate work. Session memory is not a verified device RAM budget: CI uses a 256 KiB shared arena and records the actual structure size. No hardware DSP selected; no NAND writes, USB MSC or DAC code.

GitHub CI creates a real FAT32 image containing all five native software paths and one AAC track to verify explicit unsupported-format handling. Run host and ARM Linux QEMU, not real hardware. This is a portable playback integration test, not a flashable system.
