//! PCM16 WAV reader over an arbitrary bounded source.
use crate::{Error,player::{Block,Decoder}};
pub trait Source{fn size(&self)->u32;fn read(&mut self,offset:u32,out:&mut[u8])->Result<(),Error>;}
pub struct Wave<S>{source:S,offset:u32,remaining:u32,start:u32,total:u32,rate:u32,channels:u16}
fn u16le(b:&[u8])->u16{u16::from_le_bytes([b[0],b[1]])}
fn u32le(b:&[u8])->u32{u32::from_le_bytes([b[0],b[1],b[2],b[3]])}
impl<S:Source> Wave<S>{
    pub fn open(mut source:S)->Result<Self,Error>{
        let mut head=[0;12];source.read(0,&mut head)?;
        if &head[..4]!=b"RIFF"||&head[8..]!=b"WAVE"{return Err(Error::Invalid)}
        let end=u32le(&head[4..]).checked_add(8).ok_or(Error::Bounds)?;
        if end>source.size()||end<12{return Err(Error::Bounds)}
        let mut off=12;let mut fmt=None;let mut data=None;
        for _ in 0..1024{
            if off==end{break}
            if end-off<8{return Err(Error::Invalid)}
            let mut b=[0;8];source.read(off,&mut b)?;
            let n=u32le(&b[4..]);let start=off+8;
            let next=start.checked_add(n).and_then(|v|v.checked_add(n&1)).ok_or(Error::Bounds)?;
            if next>end{return Err(Error::Bounds)}
            if &b[..4]==b"fmt "{
                if n<16||fmt.is_some(){return Err(Error::Invalid)}
                let mut f=[0;16];source.read(start,&mut f)?;
                let ch=u16le(&f[2..]);let rate=u32le(&f[4..]);
                if u16le(&f)!=1||!matches!(ch,1|2)||rate==0||rate>384000||u16le(&f[14..])!=16{return Err(Error::Unsupported)}
                if u16le(&f[12..])!=ch*2||u32le(&f[8..])!=rate*u32::from(ch)*2{return Err(Error::Invalid)}
                fmt=Some((ch,rate));
            }else if &b[..4]==b"data"{
                if data.is_some(){return Err(Error::Invalid)}
                data=Some((start,n));
            }
            off=next;
        }
        if off!=end{return Err(Error::Capacity)}
        let (channels,rate)=fmt.ok_or(Error::Invalid)?;let (offset,remaining)=data.ok_or(Error::Invalid)?;
        if remaining% (u32::from(channels)*2)!=0{return Err(Error::Invalid)}
        Ok(Self{source,offset,remaining,start:offset,total:remaining,rate,channels})
    }
    pub fn rate(&self)->u32{self.rate}
    pub fn seek(&mut self,frame:u64)->Result<(),Error>{
        let bytes=frame.checked_mul(u64::from(self.channels)*2).ok_or(Error::Bounds)?;
        if bytes>u64::from(self.total){return Err(Error::Bounds)}
        self.offset=self.start+bytes as u32;self.remaining=self.total-bytes as u32;Ok(())
    }
}
impl<S:Source> Decoder for Wave<S>{
    fn pull(&mut self,pcm:&mut[i16])->Result<Block,Error>{
        let channels=usize::from(self.channels);
        let frames=(pcm.len().min(128)/channels).min(self.remaining as usize/(channels*2));
        let count=frames*channels;let bytes=count*2;let mut b=[0;256];
        self.source.read(self.offset,&mut b[..bytes])?;
        for (p,s) in pcm[..count].iter_mut().zip(b[..bytes].chunks_exact(2)){*p=i16::from_le_bytes([s[0],s[1]])}
        self.offset+=bytes as u32;self.remaining-=bytes as u32;
        Ok(Block{frames,channels:self.channels,rate:self.rate})
    }
}
