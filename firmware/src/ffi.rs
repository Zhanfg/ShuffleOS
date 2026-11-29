//! Only this module crosses the C boundary. C callers must provide valid
//! pointers, initialized structs, and callbacks which never unwind/re-enter.
use core::ffi::c_void;
use core::slice;
use crate::{audio,lyrics,player,fx,Error};
type Pull=unsafe extern "C" fn(*mut c_void,*mut i16,usize,*mut usize,*mut u16,*mut u32)->i32;
type Sink=unsafe extern "C" fn(*mut c_void,*const i16,usize,u16,u32)->i32;
type Visit=unsafe extern "C" fn(*mut c_void,u32,*const u8,usize)->i32;
struct D(Pull,*mut c_void);
impl player::Decoder for D{
    fn pull(&mut self,pcm:&mut [i16])->Result<player::Block,Error>{
        let mut b=player::Block{frames:0,channels:0,rate:0};
        let r=unsafe{(self.0)(self.1,pcm.as_mut_ptr(),pcm.len(),&mut b.frames,&mut b.channels,&mut b.rate)};
        if r==0{Ok(b)}else{Err(Error::Io)}
    }
}
struct S(Sink,*mut c_void);
impl player::Sink for S{
    fn submit(&mut self,pcm:&[i16],b:player::Block)->Result<bool,Error>{
        match unsafe{(self.0)(self.1,pcm.as_ptr(),b.frames,b.channels,b.rate)}{0=>Ok(true),1=>Ok(false),_=>Err(Error::Io)}
    }
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_step(state:*mut player::State,pull:Option<Pull>,dc:*mut c_void,sink:Option<Sink>,sc:*mut c_void)->u32{
    let (Some(p),Some(s))=(pull,sink)else{return 3};
    if state.is_null(){return 3}
    // State contains only the PCM region and counters; decoder context may
    // refer to the separate C WAV struct, never to State itself.
    unsafe{&mut *state}.step(&mut D(p,dc),&mut S(s,sc)) as u32
}
#[no_mangle]
pub extern "C" fn shuffle_rs_state_size()->usize{core::mem::size_of::<player::State>()}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_probe(p:*const u8,n:usize)->u32{
    if p.is_null()||n>isize::MAX as usize{return 0}
    audio::probe(unsafe{slice::from_raw_parts(p,n)}) as u32
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_lyrics(p:*const u8,n:usize,visit:Option<Visit>,ctx:*mut c_void)->i32{
    let Some(visit)=visit else{return -1};
    if p.is_null()||n>4096{return -1}
    lyrics::line(unsafe{slice::from_raw_parts(p,n)},|ms,text|unsafe{visit(ctx,ms,text.as_ptr(),text.len())}).unwrap_or(-1)
}
#[no_mangle]
pub extern "C" fn shuffle_rs_fx_size()->usize{core::mem::size_of::<fx::Fx>()}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fx_init(s:*mut fx::Fx,preset:u32)->i32{
    if s.is_null(){return -1}
    match fx::Fx::new(preset){Ok(v)=>{unsafe{s.write(v)};0},Err(_)=>-1}
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fx_process(s:*mut fx::Fx,p:*mut i16,n:usize,ch:u16,rate:u32)->i32{
    if s.is_null()||p.is_null()||n>128{return -1}
    unsafe{&mut *s}.process(unsafe{slice::from_raw_parts_mut(p,n)},ch,rate).map_or(-1,|_|0)
}
