//! Bulk-only transport command core. The caller owns USB endpoints, framing,
 //! stalls and reset recovery. Only a validated exported block device is used.
use crate::{hal::BlockDevice,Error};
const MAX:usize=4096;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Reply{pub tag:u32,pub residue:u32,pub status:u8,pub bytes:usize}
impl Reply{
    pub fn csw(self)->[u8;13]{
        let mut b=[0;13];b[..4].copy_from_slice(b"USBS");b[4..8].copy_from_slice(&self.tag.to_le_bytes());
        b[8..12].copy_from_slice(&self.residue.to_le_bytes());b[12]=self.status;b
    }
}
pub struct Msc{sense:[u8;3]}
impl Default for Msc{fn default()->Self{Self::new()}}
impl Msc{
    pub const fn new()->Self{Self{sense:[0;3]}}
    pub fn reset(&mut self){self.sense=[0;3]}
    /// One CBW plus complete bounded data phase. Malformed CBW requires
    /// transport reset, not a success response. Never accesses real NAND by itself.
    pub fn execute(&mut self,d:&mut impl BlockDevice,cbw:&[u8],out:&[u8],input:&mut[u8])->Result<Reply,Error>{
        if cbw.len()!=31||&cbw[..4]!=b"USBC"||cbw[12]&0x7f!=0||cbw[13]!=0||!(1..=16).contains(&cbw[14]){return Err(Error::Invalid)}
        let tag=u32::from_le_bytes(cbw[4..8].try_into().map_err(|_|Error::Invalid)?);
        let len=u32::from_le_bytes(cbw[8..12].try_into().map_err(|_|Error::Invalid)?) as usize;
        if len>MAX{return Err(Error::Capacity)}
        let block=d.sector_size();if !matches!(block,512|4096){return Err(Error::Unsupported)}
        let inbound=cbw[12]&128!=0;
        if (inbound&&(!out.is_empty()||input.len()<len))||(!inbound&&out.len()!=len){return Err(Error::Bounds)}
        let c=&cbw[15..15+usize::from(cbw[14])];
        let mut reply=Reply{tag,residue:len as u32,status:0,bytes:0};
        let mut data=[0u8;36];
        let expected=match c[0]{0x00|0x03|0x12=>6,0x25|0x28|0x2a|0x35=>10,_=>1};
        if c.len()<expected{return Err(Error::Invalid)}

        let n=match c[0]{
            0x00=>{if len!=0{return Err(Error::Invalid)}0}
            0x12=>{
                if !inbound||c[1]!=0||c[2]!=0{return Err(Error::Invalid)}
                data[1]=0x80;data[2]=5;data[3]=2;data[4]=31;
                data[8..16].copy_from_slice(b"SHUFFLE ");data[16..32].copy_from_slice(b"Virtual storage ");data[32..36].copy_from_slice(b"0001");
                36.min(usize::from(c[4]))
            }
            0x03=>{
                if !inbound||c[1]!=0{return Err(Error::Invalid)}
                data[0]=0x70;data[2]=self.sense[0];data[7]=10;data[12]=self.sense[1];data[13]=self.sense[2];self.sense=[0;3];
                18.min(usize::from(c[4]))
            }
            0x25=>{
                if !inbound||len!=8||d.sector_count()==0||c[8]&1!=0{return Err(Error::Invalid)}
                data[..4].copy_from_slice(&(d.sector_count()-1).to_be_bytes());data[4..8].copy_from_slice(&(block as u32).to_be_bytes());8
            }
            0x28|0x2a=>{
                let read=c[0]==0x28;
                let lba=u32::from_be_bytes(c[2..6].try_into().map_err(|_|Error::Invalid)?);
                let count=u32::from(u16::from_be_bytes([c[7],c[8]]));
                if inbound!=read||count as usize*block!=len{return Err(Error::Invalid)}
                if lba.checked_add(count).is_none_or(|e|e>d.sector_count()){self.sense=[5,0x21,0];reply.status=1;return Ok(reply)}
                let mut buffer=[0u8;4096];let sector=&mut buffer[..block];
                for i in 0..count{
                    let at=i as usize*block;
                    let r=if read{
                        let r=d.read_sector(lba+i,sector);
                        if r.is_ok(){input[at..at+block].copy_from_slice(sector);}
                        r
                    }else{sector.copy_from_slice(&out[at..at+block]);d.write_sector(lba+i,sector)};
                    if r.is_err(){self.sense=[3,0x11,0];reply.status=1;return Ok(reply)}
                    reply.residue-=block as u32;if read{reply.bytes+=block;}
                }
                return Ok(reply)
            }
            0x35=>{if len!=0{return Err(Error::Invalid)}if d.flush().is_err(){self.sense=[3,0x0c,0];reply.status=1;}0}
            _=>{self.sense=[5,0x20,0];reply.status=1;0}
        };
        let n=n.min(len);if n!=0{input[..n].copy_from_slice(&data[..n]);reply.bytes=n;reply.residue-=n as u32;}
        Ok(reply)
    }
}
