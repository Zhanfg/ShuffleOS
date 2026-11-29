//! Runtime-configurable fixed point PEQ coefficients and peak limiter.
 //! Host computes RBJ coefficients; firmware validates stability before use.
use crate::Error;
const ONE:i64=1<<28;
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct Band(pub [i32;5]);
impl Band{
    pub const BYPASS:Self=Self([ONE as i32,0,0,0,0]);
    pub fn validate(self)->Result<(),Error>{
        let [b0,b1,b2,a1,a2]=self.0.map(i64::from);
        // Strict Jury stability with small margin after coefficient quantization.
        let margin=16;
        if a2.abs()>=ONE-margin||ONE+a1+a2<=margin||ONE-a1+a2<=margin||
            [b0,b1,b2].iter().any(|v|v.abs()>ONE*4){return Err(Error::Invalid)}
        Ok(())
    }
}
#[derive(Clone,Copy,Default)]
struct History{x1:i32,x2:i32,y1:i32,y2:i32}
#[derive(Clone,Copy)]
pub struct Eq{bands:[Band;10],count:usize,h:[[History;10];2],rate:u32,channels:u16,preamp:u16,ceiling:i32}
impl Eq{
    pub fn new(bands:&[Band],rate:u32,preamp:u16,ceiling:i16)->Result<Self,Error>{
        if bands.len()>10||!matches!(rate,44100|48000)||preamp>32768||ceiling<1{return Err(Error::Invalid)}
        let mut bank=[Band::BYPASS;10];for (i,&b) in bands.iter().enumerate(){b.validate()?;bank[i]=b;}
        Ok(Self{bands:bank,count:bands.len(),h:[[History::default();10];2],rate,channels:0,preamp,ceiling:i32::from(ceiling)})
    }
    pub fn rate(&self)->u32{self.rate}
    pub fn reset(&mut self){self.h=[[History::default();10];2];self.channels=0;}
    pub fn process(&mut self,pcm:&mut[i16],channels:u16,rate:u32)->Result<(),Error>{
        let n=usize::from(channels);
        if !matches!(n,1|2)||pcm.len()%n!=0||rate!=self.rate{return Err(Error::Invalid)}
        if channels!=self.channels{self.channels=channels;self.h=[[History::default();10];2];}
        for frame in pcm.chunks_exact_mut(n){
            for (ch,s) in frame.iter_mut().enumerate(){
                let mut x=i32::from(*s)*i32::from(self.preamp)/32768;
                for k in 0..self.count{
                    let h=&mut self.h[ch][k];let c=self.bands[k].0.map(i64::from);
                    let y=((c[0]*i64::from(x)+c[1]*i64::from(h.x1)+c[2]*i64::from(h.x2)-c[3]*i64::from(h.y1)-c[4]*i64::from(h.y2))/ONE).clamp(-262144,262144) as i32;
                    h.x2=h.x1;h.x1=x;h.y2=h.y1;h.y1=y;x=y;
                }
                *s=x.clamp(-self.ceiling,self.ceiling) as i16;
            }
        }Ok(())
    }
}
