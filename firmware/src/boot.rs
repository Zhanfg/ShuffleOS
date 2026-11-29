//! Virtual image envelope, explicitly not an iPod IMG1 or DFU payload.
use crate::{journal::crc32,Error};
pub const HEADER:usize=32;
pub const MAX_IMAGE:usize=16*1024*1024;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Image<'a>{pub sequence:u64,pub payload:&'a[u8]}
impl<'a> Image<'a>{
    pub fn parse(data:&'a[u8])->Result<Self,Error>{
        if data.len()<HEADER||&data[..8]!=b"SHUFVRT1"{return Err(Error::Invalid)}
        let length=u32::from_le_bytes(data[8..12].try_into().map_err(|_|Error::Invalid)?) as usize;
        let seq=u64::from_le_bytes(data[12..20].try_into().map_err(|_|Error::Invalid)?);
        let crc=u32::from_le_bytes(data[20..24].try_into().map_err(|_|Error::Invalid)?);
        if seq==0||length==0||length>MAX_IMAGE||data[24..32]!=[0;8]||data.len()!=HEADER+length{return Err(Error::Invalid)}
        let payload=&data[HEADER..];
        if crc32(payload)!=crc{return Err(Error::Invalid)}
        Ok(Self{sequence:seq,payload})
    }
}
