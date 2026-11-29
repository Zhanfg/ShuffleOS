//! Borrowed, bounded Vorbis comment and ID3v2 lyric parsing. UTF-8/Latin-1
//! text is returned with its encoding marker. No allocation or transcoding.
use crate::Error;
pub fn vorbis_lyrics(mut data:&[u8],mut visit:impl FnMut(&[u8])->i32)->Result<i32,Error>{
    fn take<'a>(p:&mut &'a[u8])->Result<&'a[u8],Error>{
        let len=u32::from_le_bytes(p.get(..4).ok_or(Error::Bounds)?.try_into().map_err(|_|Error::Bounds)?) as usize;
        let out=p.get(4..4usize.checked_add(len).ok_or(Error::Bounds)?).ok_or(Error::Bounds)?;
        *p=&p[4+len..];Ok(out)
    }
    if data.len()>1024*1024{return Err(Error::Capacity)}
    let _=take(&mut data)?;
    let count=u32::from_le_bytes(data.get(..4).ok_or(Error::Bounds)?.try_into().map_err(|_|Error::Bounds)?);
    if count>4096{return Err(Error::Capacity)}data=&data[4..];
    for _ in 0..count{
        let field=take(&mut data)?;
        if let Some(i)=field.iter().position(|&x|x==b'='){
            if field[..i].eq_ignore_ascii_case(b"lyrics")||field[..i].eq_ignore_ascii_case(b"unsyncedlyrics"){
                core::str::from_utf8(&field[i+1..]).map_err(|_|Error::Invalid)?;
                let r=visit(&field[i+1..]);if r!=0{return Ok(r)}
            }
        }
    }Ok(0)
}
fn syncsafe(b:&[u8])->Result<usize,Error>{
    if b.len()!=4||b.iter().any(|x|x&128!=0){return Err(Error::Invalid)}
    Ok(b.iter().fold(0usize,|a,&v|(a<<7)|usize::from(v)))
}
/// Return full USLT/SYLT frame payload including encoding, language and descriptor.
/// Compressed, encrypted, unsynchronized, extended headers rejected explicitly.
pub fn id3_lyrics(data:&[u8],mut visit:impl FnMut(bool,&[u8])->i32)->Result<i32,Error>{
    if data.len()<10||&data[..3]!=b"ID3"||!matches!(data[3],3|4)||data[5]!=0{return Err(Error::Unsupported)}
    let size=syncsafe(&data[6..10])?;if size>1024*1024{return Err(Error::Capacity)}
    let mut p=data.get(10..10+size).ok_or(Error::Bounds)?;
    for _ in 0..4096{
        if p.is_empty()||p[0]==0{return Ok(0)}
        if p.len()<10{return Err(Error::Bounds)}
        let len=if data[3]==4{syncsafe(&p[4..8])?}else{u32::from_be_bytes(p[4..8].try_into().map_err(|_|Error::Bounds)?) as usize};
        let end=10usize.checked_add(len).ok_or(Error::Bounds)?;
        let body=p.get(10..end).ok_or(Error::Bounds)?;
        if &p[..4]==b"USLT"||&p[..4]==b"SYLT"{
            if p[8]!=0||p[9]!=0||body.len()<4{return Err(Error::Unsupported)}
            let r=visit(&p[..4]==b"SYLT",body);if r!=0{return Ok(r)}
        }
        p=&p[end..];
    }Err(Error::Capacity)
}
