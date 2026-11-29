//! Voice prompt mixing at a common sample rate, no resampling or allocation.
use crate::Error;
pub fn voice(music:&mut[i16],prompt:&[i16],channels:u16,gain_q15:u16)->Result<(),Error>{
    let c=usize::from(channels);
    if !matches!(c,1|2)||music.len()%c!=0||prompt.len()!=music.len()/c||gain_q15>32768{return Err(Error::Invalid)}
    for (frame,&v) in music.chunks_exact_mut(c).zip(prompt){
        for s in frame{*s=((i32::from(*s)*i32::from(gain_q15))/32768+i32::from(v)).clamp(-32768,32767) as i16;}
    }Ok(())
}
