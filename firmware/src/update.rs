//! Transport-neutral update transaction. Actual signature/storage backend
//! must be independently implemented and validated before any hardware use.
use crate::Error;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Phase{Idle,Receiving,Verified,Trial,Committed,Rollback}
#[derive(Clone,Copy)]
pub struct Manifest{pub target:u32,pub sequence:u64,pub bytes:u32,pub digest:[u8;32]}
pub trait Backend{
    /// Verify a canonical signed representation binding *all* manifest fields.
    fn authenticate(&mut self,manifest:&Manifest,signature:&[u8;64])->Result<(),Error>;
    fn begin(&mut self,manifest:&Manifest)->Result<(),Error>;
    fn append(&mut self,offset:u32,data:&[u8])->Result<(),Error>;
    fn verify_staged(&mut self,manifest:&Manifest)->Result<(),Error>;
    fn activate_trial(&mut self,manifest:&Manifest)->Result<(),Error>;
    fn commit(&mut self,sequence:u64)->Result<(),Error>;
    fn rollback(&mut self)->Result<(),Error>;
}
pub struct Update{phase:Phase,target:u32,minimum:u64,manifest:Option<Manifest>,received:u32}
impl Update{
    pub const fn new(target:u32,minimum:u64)->Self{Self{phase:Phase::Idle,target,minimum,manifest:None,received:0}}
    pub fn phase(&self)->Phase{self.phase}
    pub fn start(&mut self,b:&mut impl Backend,m:Manifest,sig:&[u8;64])->Result<(),Error>{
        if self.phase!=Phase::Idle||m.target!=self.target||m.sequence<=self.minimum||m.bytes==0||m.bytes>16*1024*1024{return Err(Error::Invalid)}
        b.authenticate(&m,sig)?;b.begin(&m)?;self.manifest=Some(m);self.received=0;self.phase=Phase::Receiving;Ok(())
    }
    pub fn feed(&mut self,b:&mut impl Backend,offset:u32,data:&[u8])->Result<(),Error>{
        let m=self.manifest.ok_or(Error::Invalid)?;
        if self.phase!=Phase::Receiving||offset!=self.received||data.is_empty()||data.len()>65536||data.len()> (m.bytes-self.received) as usize{return Err(Error::Bounds)}
        b.append(offset,data)?;self.received+=data.len() as u32;Ok(())
    }
    pub fn finish(&mut self,b:&mut impl Backend)->Result<(),Error>{
        let m=self.manifest.ok_or(Error::Invalid)?;
        if self.phase!=Phase::Receiving||self.received!=m.bytes{return Err(Error::Invalid)}
        b.verify_staged(&m)?;self.phase=Phase::Verified;Ok(())
    }
    pub fn trial(&mut self,b:&mut impl Backend)->Result<(),Error>{
        if self.phase!=Phase::Verified{return Err(Error::Invalid)}
        b.activate_trial(&self.manifest.ok_or(Error::Invalid)?)?;self.phase=Phase::Trial;Ok(())
    }
    pub fn confirm(&mut self,b:&mut impl Backend)->Result<(),Error>{
        if self.phase!=Phase::Trial{return Err(Error::Invalid)}
        let sequence=self.manifest.ok_or(Error::Invalid)?.sequence;b.commit(sequence)?;self.minimum=sequence;self.phase=Phase::Committed;Ok(())
    }
    pub fn abort(&mut self,b:&mut impl Backend)->Result<(),Error>{
        if !matches!(self.phase,Phase::Receiving|Phase::Verified|Phase::Trial){return Err(Error::Invalid)}
        b.rollback()?;self.phase=Phase::Rollback;Ok(())
    }
}
