# Milestones and acceptance gates

M0: identify hardware revision, inspect original firmware and recovery path; test portable core on host and ARM compiler. Do not modify the device.

M1: verify reversible RAM execution on actual hardware. Upstream reports DFU entry requiring modified firmware; no DFU attempt until recovery path and backup are documented. No assumed addresses.

M2: validate clocks, RAM, LED, buttons and watchdog; document register provenance and test on actual device.

M3: read-only storage first, USB mass storage, FAT filesystem, audio output and battery monitoring. Prevent concurrent host/device filesystem writes.

M4: incremental music indexing, playlists, playback state and streaming decoders. Start with WAV/MP3/FLAC; AAC/ALAC/Vorbis/Opus follow verified CPU/RAM/power measurements. Detect unsupported streams, never claim a container signature is codec validation.

M5: power profiling, shuffle order, metadata and safe removal. Test corrupt files, interrupted transfers and low battery.

M6: persistent boot only after validated original firmware restoration and recovery; release only hardware-tested builds.

## Release policy
No flashable artifacts before M6. ARM object artifacts are compile evidence only. Keep unlicensed research source out of the independent repository. No device serials, credentials or proprietary firmware in Git.
