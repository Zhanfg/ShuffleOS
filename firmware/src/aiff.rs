//! Native AIFF PCM16/24 decoder, not AIFC. Sample rates are integer Hz.
use crate::{Error,wave::Source,player::{Block,Decoder}};
pub struct Aiff<S>{source:S,offset:u32,remaining:u32,start:u32,total:u32,rate:u32,channels:u16,bits:u16}
fn u16be(b:&[u8])->u16{u16::from_be_bytes([b[0],b[1]])}
fn u32be(b:&[u8])->u32{u32::from_be_bytes([b[0],b[1],b[2],b[3]])}
fn rate80(p:&[u8])->Result<u32,Error>{
    let exp=u16be(p);
    if exp&0x8000!=0||!(16383..=16401).contains(&exp){return Err(Error::Unsupported)}
    let mant=u64::from_be_bytes(p[2..10].try_into().map_err(|_|Error::Invalid)?);
    if mant>>63!=1{return Err(Error::Invalid)}
    let shift=63-u32::from(exp-16383);
    if mant&((1u64<<shift)-1)!=0{return Err(Error::Unsupported)}
    let hz=(mant>>shift) as u32;
    if hz==0||hz>384000{return Err(Error::Unsupported)}Ok(hz)
}
impl<S:Source> Aiff<S>{
    pub fn open(mut source:S)->Result<Self,Error>{
        let mut h=[0;12];source.read(0,&mut h)?;
        if &h[..4]!=b"FORM"||&h[8..]!=b"AIFF"{return Err(Error::Unsupported)}
        let end=u32be(&h[4..]).checked_add(8).ok_or(Error::Bounds)?;
        if end<12||end>source.size(){return Err(Error::Bounds)}
        let mut at=12;let mut comm=None;let mut data=None;
        for _ in 0..1024{
            if at==end{break}
            if end-at<8{return Err(Error::Invalid)}
            let mut h=[0;8];source.read(at,&mut h)?;let n=u32be(&h[4..]);let start=at+8;
            let next=start.checked_add(n).and_then(|v|v.checked_add(n&1)).ok_or(Error::Bounds)?;
            if next>end{return Err(Error::Bounds)}
            if &h[..4]==b"COMM"{
                if comm.is_some()||n<18{return Err(Error::Invalid)}
                let mut c=[0;18];source.read(start,&mut c)?;
                let ch=u16be(&c);let frames=u32be(&c[2..]);let bits=u16be(&c[6..]);let rate=rate80(&c[8..])?;
                if !matches!(ch,1|2)||!matches!(bits,16|24){return Err(Error::Unsupported)}
                comm=Some((ch,frames,bits,rate));
            }else if &h[..4]==b"SSND"{
                if data.is_some()||n<8{return Err(Error::Invalid)}
                let mut b=[0;8];source.read(start,&mut b)?;let skip=u32be(&b);
                if skip>n-8||u32be(&b[4..])!=0{return Err(Error::Unsupported)}
                data=Some((start+8+skip,n-8-skip));
            }
            at=next;
        }
        if at!=end{return Err(Error::Capacity)}
        let (channels,frames,bits,rate)=comm.ok_or(Error::Invalid)?;let (offset,available)=data.ok_or(Error::Invalid)?;
        let remaining=frames.checked_mul(u32::from(channels)*u32::from(bits/8)).ok_or(Error::Bounds)?;
        if remaining!=available{return Err(Error::Invalid)}
        Ok(Self{source,offset,remaining,start:offset,total:remaining,rate,channels,bits})
    }
    pub fn rate(&self)->u32{self.rate}
    pub fn seek(&mut self,frame:u64)->Result<(),Error>{
        let bytes=frame.checked_mul(u64::from(self.channels)*u64::from(self.bits/8)).ok_or(Error::Bounds)?;
        if bytes>u64::from(self.total){return Err(Error::Bounds)}
        self.offset=self.start+bytes as u32;self.remaining=self.total-bytes as u32;Ok(())
    }
}
impl<S:Source> Decoder for Aiff<S>{
    fn pull(&mut self,pcm:&mut[i16])->Result<Block,Error>{
        let ch=usize::from(self.channels);let width=usize::from(self.bits/8);
        let frames=(pcm.len().min(128)/ch).min(self.remaining as usize/(ch*width));let count=frames*ch;let bytes=count*width;
        let mut b=[0;384];self.source.read(self.offset,&mut b[..bytes])?;
        for (p,s) in pcm[..count].iter_mut().zip(b[..bytes].chunks_exact(width)){*p=i16::from_be_bytes([s[0],s[1]]);}
        self.offset+=bytes as u32;self.remaining-=bytes as u32;
        Ok(Block{frames,channels:self.channels,rate:self.rate})
    }
}
