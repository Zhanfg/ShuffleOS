use crate::Error;
fn tag(p:&[u8])->Result<Option<(usize,u32)>,Error>{
    if p.len()<7 || p[0]!=b'[' || !p[1].is_ascii_digit(){return Ok(None)}
    let mut i=1;let mut min=0u32;
    while let Some(&b)=p.get(i).filter(|b|b.is_ascii_digit()){
        if min>9999{return Err(Error::Invalid)}
        min=min*10+u32::from(b-b'0');i+=1;
    }
    if p.get(i)!=Some(&b':'){return Ok(None)} i+=1;
    let a=*p.get(i).ok_or(Error::Invalid)?;
    let b=*p.get(i+1).ok_or(Error::Invalid)?;
    if !a.is_ascii_digit()||!b.is_ascii_digit(){return Err(Error::Invalid)}
    let sec=u32::from(a-b'0')*10+u32::from(b-b'0');i+=2;
    if sec>=60{return Err(Error::Invalid)}
    let mut frac=0;let mut scale=100;let mut count=0;
    if p.get(i)==Some(&b'.'){
        i+=1;
        while let Some(&b)=p.get(i).filter(|b|b.is_ascii_digit()){
            count+=1;if count>3{return Err(Error::Invalid)}
            frac+=u32::from(b-b'0')*scale;scale/=10;i+=1;
        }
        if count==0{return Err(Error::Invalid)}
    }
    if p.get(i)!=Some(&b']'){return Err(Error::Invalid)}
    let ms=min.checked_mul(60000).and_then(|v|v.checked_add(sec*1000+frac)).ok_or(Error::Bounds)?;
    Ok(Some((i+1,ms)))
}
/// Validate all leading timestamps before emitting any borrowed text.
pub fn line(mut p:&[u8],mut visit:impl FnMut(u32,&[u8])->i32)->Result<i32,Error>{
    if p.len()>4096{return Err(Error::Capacity)}
    if p.starts_with(b"\xef\xbb\xbf"){p=&p[3..];}
    while matches!(p.last(),Some(b'\r'|b'\n')){p=&p[..p.len()-1];}
    let mut times=[0u32;32];let mut n=0;let mut at=0;
    while let Some((used,ms))=tag(&p[at..])?{
        *times.get_mut(n).ok_or(Error::Capacity)?=ms;n+=1;at+=used;
    }
    for &ms in &times[..n]{let r=visit(ms,&p[at..]);if r!=0{return Ok(r)}}
    Ok(0)
}
