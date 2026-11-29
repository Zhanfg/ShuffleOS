//! Two-slot resume journal. Backend selects safe dedicated storage; no NAND
//! addresses are implied. CRC detects torn writes, not malicious changes.
use crate::Error;
pub const RECORD_BYTES:usize=40;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Resume{pub sequence:u64,pub library_id:u64,pub track_id:u64,pub frame:u64}
pub fn crc32(p:&[u8])->u32{
    let mut c=!0u32;
    for &b in p{c^=u32::from(b);for _ in 0..8{c=(c>>1)^(0xedb88320u32&(0u32.wrapping_sub(c&1)));}}
    !c
}
impl Resume{
    pub fn encode(self)->[u8;RECORD_BYTES]{
        let mut p=[0;RECORD_BYTES];p[..4].copy_from_slice(b"SRJ1");
        for (i,v) in [self.sequence,self.library_id,self.track_id,self.frame].into_iter().enumerate(){let a=4+i*8;p[a..a+8].copy_from_slice(&v.to_le_bytes());}
        let c=crc32(&p[..36]);p[36..].copy_from_slice(&c.to_le_bytes());p
    }
    pub fn decode(p:&[u8;RECORD_BYTES])->Option<Self>{
        if &p[..4]!=b"SRJ1"||crc32(&p[..36])!=u32::from_le_bytes(p[36..].try_into().ok()?){return None}
        let u=|a:usize|u64::from_le_bytes(p[a..a+8].try_into().unwrap_or([0;8]));
        let r=Self{sequence:u(4),library_id:u(12),track_id:u(20),frame:u(28)};
        (r.sequence!=0).then_some(r)
    }
}
pub trait Slots{
    fn read(&mut self,slot:usize,out:&mut[u8;RECORD_BYTES])->Result<(),Error>;
    fn write(&mut self,slot:usize,data:&[u8;RECORD_BYTES])->Result<(),Error>;
    fn flush(&mut self)->Result<(),Error>;
}
pub fn load(s:&mut impl Slots)->Result<Option<(usize,Resume)>,Error>{
    let mut latest:Option<(usize,Resume)>=None;
    for i in 0..2{let mut b=[0;RECORD_BYTES];s.read(i,&mut b)?;
        if let Some(r)=Resume::decode(&b){if latest.is_none_or(|(_,v)|r.sequence>v.sequence){latest=Some((i,r));}}
    }Ok(latest)
}
pub fn save(s:&mut impl Slots,library_id:u64,track_id:u64,frame:u64)->Result<Resume,Error>{
    let old=load(s)?;let slot=old.map_or(0,|(i,_)|1-i);
    let sequence=old.map_or(Some(1),|(_,r)|r.sequence.checked_add(1)).ok_or(Error::Bounds)?;
    let r=Resume{sequence,library_id,track_id,frame};let bytes=r.encode();
    s.write(slot,&bytes)?;s.flush()?;let mut readback=[0;RECORD_BYTES];s.read(slot,&mut readback)?;
    if readback!=bytes{return Err(Error::Io)}Ok(r)
}
