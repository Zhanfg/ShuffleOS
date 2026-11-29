# Extended decoder reference path

The pinned FFmpeg 8.1.1 source commit 239f2c733de417201d7ad3b3b8b0d9b63285b2b1 is built in GitHub Actions as a restricted ARM Linux executable, without network or GPL/nonfree options. It is not linked to ShuffleOS and is not distributed as firmware. The source remains under upstream LGPL terms. Tests cover AAC ADTS and M4A, ALAC M4A, Vorbis Ogg, WMA v2 ASF, and a public FFmpeg FATE APE test fixture. This is a reference and feasibility path, not an embedded decoder implementation or a claim about S5L8443 performance. No third-party test media or binaries are uploaded.

Next: port selected demuxers/decoders into bounded firmware APIs, remove OS/runtime dependencies, check memory/time budgets, and verify on real hardware. WMA Pro, lossless, DRM, HE-AAC, multichannel and APE version coverage are not established.

An optional ARM Linux reference adapter now uses custom AVIO read/seek callbacks with the same FAT32 reader and player API. It is not included in the firmware session or distributed as an executable. It validates actual file-to-PCM integration for remaining formats; the FFmpeg allocation/runtime dependency remains a blocker for the device.
