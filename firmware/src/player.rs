//! Heap-free state machine, used by native Rust and the legacy C bridge.
use crate::Error;
#[repr(u32)]
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Status{Progress,Wait,Eof,Error}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Block { pub frames:usize,pub channels:u16,pub rate:u32 }
pub trait Decoder { fn pull(&mut self, pcm:&mut [i16])->Result<Block,Error>; }
pub trait Sink { fn submit(&mut self,pcm:&[i16],block:Block)->Result<bool,Error>; }
#[repr(C)]
pub struct State {
    pub pcm:[i16;128],pub pending:usize,pub channels:u16,pub rate:u32,
    pub failed:i32,pub eof:i32,
}
impl Default for State{fn default()->Self{Self::new()}}
impl State {
    pub const fn new()->Self{Self{pcm:[0;128],pending:0,channels:0,rate:0,failed:0,eof:0}}
    pub fn step(&mut self,d:&mut impl Decoder,s:&mut impl Sink)->Status{
        if self.failed!=0{return Status::Error}
        if self.eof!=0{return Status::Eof}
        if self.pending==0 {
            match d.pull(&mut self.pcm){
                Ok(b) if b.frames==0=>{self.eof=1;return Status::Eof}
                Ok(b) if valid(b)=>{self.pending=b.frames;self.channels=b.channels;self.rate=b.rate}
                _=>{self.failed=1;return Status::Error}
            }
        }
        let b=Block{frames:self.pending,channels:self.channels,rate:self.rate};
        if !valid(b){self.failed=1;return Status::Error}
        match s.submit(&self.pcm[..b.frames*usize::from(b.channels)],b){
            Ok(true)=>{self.pending=0;Status::Progress}
            Ok(false)=>Status::Wait,
            Err(_)=>{self.failed=1;Status::Error}
        }
    }
}
fn valid(b:Block)->bool{matches!(b.channels,1|2)&&b.rate!=0&&b.frames<=128/usize::from(b.channels)}
