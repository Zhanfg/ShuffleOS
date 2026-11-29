//! Bounded cooperative event queue; no scheduler heap or interrupt assumptions.
use crate::Error;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Event{Toggle,Next,Previous,UsbAttach,UsbEject,Tick,Stop}
pub struct Queue<const N:usize>{slots:[Option<Event>;N],read:usize,len:usize}
impl<const N:usize> Default for Queue<N>{fn default()->Self{Self::new()}}
impl<const N:usize> Queue<N>{
    pub const fn new()->Self{Self{slots:[None;N],read:0,len:0}}
    pub fn push(&mut self,e:Event)->Result<(),Error>{
        if self.len==N{return Err(Error::Capacity)}
        self.slots[(self.read+self.len)%N]=Some(e);self.len+=1;Ok(())
    }
    pub fn pop(&mut self)->Option<Event>{
        if self.len==0{return None}
        let e=self.slots[self.read].take();self.read=(self.read+1)%N;self.len-=1;e
    }
}
/// Wrap-safe periodic deadlines; caller intervals must be below 2^31 ms.
pub struct Timer{deadline:u32,period:u32}
impl Timer{
    pub fn new(now:u32,period:u32)->Result<Self,Error>{
        if period==0||period>=0x80000000{return Err(Error::Invalid)}
        Ok(Self{deadline:now.wrapping_add(period),period})
    }
    pub fn poll(&mut self,now:u32)->bool{
        if now.wrapping_sub(self.deadline)>=0x80000000{return false}
        self.deadline=now.wrapping_add(self.period);true
    }
}
