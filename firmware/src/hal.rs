//! Hardware-independent interfaces. No guessed S5L8443 registers.
use crate::{fat::Sectors, Error};
pub trait BlockDevice: Sectors {
    fn sector_count(&self) -> u32;
    fn write(&mut self,_lba:u32,_data:&[u8;512])->Result<(),Error>{Err(Error::Unsupported)}
    fn write_sector(&mut self,lba:u32,data:&[u8])->Result<(),Error>{
        if self.sector_size()!=512{return Err(Error::Unsupported)}
        self.write(lba,data.try_into().map_err(|_|Error::Bounds)?)
    }
    fn flush(&mut self)->Result<(),Error>;
}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Led { Off, Ready, Playing, Usb, Fault }
pub trait Board {
    fn ticks_ms(&self)->u32;
    fn led(&mut self,value:Led);
    fn battery_mv(&self)->Option<u16>;
}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Owner { Firmware, Usb, Fault }
/// All filesystem/cache access must cease before handing storage to a USB host.
pub struct Ownership { owner:Owner, generation:u32 }
impl Default for Ownership{fn default()->Self{Self::new()}}
impl Ownership{
    pub const fn new()->Self{Self{owner:Owner::Firmware,generation:0}}
    pub fn owner(&self)->Owner{self.owner}
    pub(crate) fn fault(&mut self){self.owner=Owner::Fault;}
    pub fn generation(&self)->u32{self.generation}
    pub fn export(&mut self,dev:&mut impl BlockDevice)->Result<(),Error>{
        if self.owner!=Owner::Firmware{return Err(Error::Invalid)}
        if let Err(e)=dev.flush(){self.owner=Owner::Fault;return Err(e)}
        self.owner=Owner::Usb;Ok(())
    }
    pub fn reclaim(&mut self,dev:&mut impl BlockDevice)->Result<(),Error>{
        if self.owner!=Owner::Usb{return Err(Error::Invalid)}
        if let Err(e)=dev.flush(){self.owner=Owner::Fault;return Err(e)}
        self.generation=self.generation.wrapping_add(1);self.owner=Owner::Firmware;Ok(())
    }
}
