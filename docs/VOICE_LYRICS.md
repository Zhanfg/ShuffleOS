# Voice and lyric device primitives

Device-side voice_find resolves a host-generated root /Voice/<basename.ext>.opus prompt using FAT32 traversal (ASCII case-insensitive; exact non-ASCII bytes). The host importer uses flat Music names; arbitrary duplicate basenames in nested folders are not disambiguated. Lookup can be slow; no persistent index. The caller can pass the returned file to the existing Opus session, but button routing, music ducking/resume, concurrent mixing and on-device TTS are not implemented.

lrc_line is a bounded UTF-8 line parser with multiple leading [mm:ss], [mm:ss.f/ff/fff] timestamps, CRLF and BOM handling. It emits borrowed text and milliseconds to a callback; no heap. Metadata/offset tags are ignored, no enhanced word timing, sorting or playback synchronization. On-device embedded ID3/Vorbis tag extraction is not implemented. Host importer handles embedded lyrics and sidecar preservation separately.
