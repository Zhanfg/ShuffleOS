//! Voice prompt mixing at a common sample rate, no resampling or allocation.
use crate::Error;
pub fn voice(music:&mut[i16],prompt:&[i16],channels:u16,gain_q15:u16)->Result<(),Error>{
    let c=usize::from(channels);
    if !matches!(c,1|2)||music.len()%c!=0||prompt.len()!=music.len()/c||gain_q15>32768{return Err(Error::Invalid)}
    for (frame,&v) in music.chunks_exact_mut(c).zip(prompt){
        for s in frame{*s=((i32::from(*s)*i32::from(gain_q15))/32768+i32::from(v)).clamp(-32768,32767) as i16;}
    }Ok(())
}

/// A decoded mono prompt, to be consumed only after the output sink accepts
/// the mixed PCM block. The source must already be at the music sample rate.
pub struct Prompt<'a>{pub(crate) pcm:&'a[i16],pub(crate) at:usize,pub(crate) rate:u32,pub(crate) gain:u16}
impl<'a> Prompt<'a>{
    pub fn new(pcm:&'a[i16],rate:u32,gain_q15:u16)->Result<Self,Error>{
        if rate==0||gain_q15>32768{return Err(Error::Invalid)}
        Ok(Self{pcm,at:0,rate,gain:gain_q15})
    }
    pub fn remaining(&self)->usize{self.pcm.len()-self.at}
}
