# Smart import and VoiceEngine host tool

Use Python 3 with mutagen, FFmpeg/ffprobe and optionally eSpeak NG. Example:

    python3 tools/smart_import.py --destination /path/to/music-volume --mode hifi --voice --language en album.flac

Default Hi-Fi is 160 kbps Opus VBR, 192/128/96/64 alternatives. Preserve existing lossy files by default; explicit --allow-lossy-transcode is required to re-encode them. Never downmix stereo. Retain the original if conversion is larger. Lossless mode attempts FLAC with decoded PCM hash and rate verification, not a promise that every source can be compressed. Source remains intact. Exclusive destination writes, collision checks and rollback on caught failures; not crash-atomic across power loss. Plain lyrics become OpusTags, structured ID3 SYLT/USLT metadata and opaque values use a JSON sidecar where needed. External UTF-8 LRC is copied. No cover-art transfer on transcoding. Voice is generated on the host as mono Opus 16 kbps, in /Voice/Track.opus.opus (music filename including extension followed by .opus). Device scanning excludes the root Voice directory; device lookup and mixing not implemented by this tool. No on-device encoding or TTS.

The host tool may preserve audio the firmware cannot yet decode. Use only supported formats for device playback. Tests use synthetic audio, not personal music. No physical NAND access in CI.

OpusTags are capped with a 6000-byte metadata budget and no padding, to remain within the embedded decoder packet limit. Lyrics exceeding the budget use the sidecar; floating-point sources are not converted in lossless mode.
