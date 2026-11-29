//! Container hints, not decoder validation.
#[repr(u32)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Hint { Unknown, Flac, Ogg, Wave, Aiff, IsoBmff, Id3, MpegOrAdts }
pub fn probe(p: &[u8]) -> Hint {
    if p.starts_with(b"fLaC") { Hint::Flac }
    else if p.starts_with(b"OggS") { Hint::Ogg }
    else if p.starts_with(b"RIFF") && p.get(8..12)==Some(b"WAVE") { Hint::Wave }
    else if p.starts_with(b"FORM") && matches!(p.get(8..12),Some(b"AIFF"|b"AIFC")) { Hint::Aiff }
    else if p.get(4..8)==Some(b"ftyp") { Hint::IsoBmff }
    else if p.len()>=10 && p.starts_with(b"ID3") { Hint::Id3 }
    else if p.len()>=2 && p[0]==255 && p[1]&0xe0==0xe0 { Hint::MpegOrAdts }
    else { Hint::Unknown }
}
#[repr(u32)]
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum Format { Unknown, Wav, Mp3, Flac, Aiff, Opus, Aac, AlacOrAac, Vorbis, Wma, Ape }
pub fn classify(path: &[u8], p: &[u8]) -> Format {
    if p.starts_with(b"fLaC") { return Format::Flac; }
    if p.starts_with(b"RIFF") && p.get(8..12)==Some(b"WAVE") { return Format::Wav; }
    if p.starts_with(b"FORM") && p.get(8..12)==Some(b"AIFF") { return Format::Aiff; }
    if p.get(4..8)==Some(b"ftyp") { return Format::AlacOrAac; }
    if p.starts_with(b"MAC ") { return Format::Ape; }
    if p.starts_with(&[0x30,0x26,0xb2,0x75,0x8e,0x66,0xcf,0x11,0xa6,0xd9,0,0xaa,0,0x62,0xce,0x6c]) { return Format::Wma; }
    if p.starts_with(b"OggS") && p.len()>=28 && p[4]==0 && p[26]!=0 {
        if let Some(packet)=p.get(27+usize::from(p[26])..) {
            if packet.starts_with(b"OpusHead") { return Format::Opus; }
            if packet.starts_with(b"\x01vorbis") { return Format::Vorbis; }
        }
    }
    if p.len()>=2 && p[0]==255 && p[1]&0xf6==0xf0 { return Format::Aac; }
    if p.starts_with(b"ID3") || (p.len()>=2 && p[0]==255 && p[1]&0xe0==0xe0) {
        let ext=path.rsplit(|&b|b==b'/').next().and_then(|s|s.iter().rposition(|&b|b==b'.').map(|i|&s[i+1..]));
        if let Some(ext)=ext {
            if ext.eq_ignore_ascii_case(b"aac") {return Format::Aac;}
            if ext.eq_ignore_ascii_case(b"mp3") {return Format::Mp3;}
        }
    }
    Format::Unknown
}
