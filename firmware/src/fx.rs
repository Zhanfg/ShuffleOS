use crate::Error;
include!("fx_coeff.rs");
#[repr(C)]
#[derive(Clone,Copy,Default)]
struct History{x1:i32,x2:i32,y1:i32,y2:i32}
#[repr(C)]
#[derive(Clone,Copy)]
pub struct Fx {preset:u32,rate:u32,channels:u16,eq:[[History;10];2],cross:[i32;2]}
impl Fx{
    pub fn new(preset:u32)->Result<Self,Error>{
        if preset>4{return Err(Error::Invalid)}
        Ok(Self{preset,rate:0,channels:0,eq:[[History::default();10];2],cross:[0;2]})
    }
    pub fn reset(&mut self){self.rate=0;self.channels=0;self.eq=[[History::default();10];2];self.cross=[0;2];}
    pub fn process(&mut self,pcm:&mut [i16],channels:u16,rate:u32)->Result<(),Error>{
        let c=usize::from(channels);
        if !matches!(c,1|2)||pcm.len()>128||pcm.len()%c!=0||rate==0||self.preset>4{return Err(Error::Invalid)}
        if self.preset==0{return Ok(())}
        if !matches!(rate,44100|48000){return Err(Error::Unsupported)}
        if self.rate!=rate||self.channels!=channels{self.reset();self.rate=rate;self.channels=channels;}
        for frame in pcm.chunks_exact_mut(c){
            let mut v=[0i32;2];
            for ch in 0..c{
                v[ch]=i32::from(frame[ch])*3/5;
                if self.preset!=4{
                    let bank=&COEFF[usize::from(rate==48000)][self.preset as usize-1];
                    for (h,k) in self.eq[ch].iter_mut().zip(bank){v[ch]=biquad(h,k,v[ch]);}
                }
            }
            if self.preset==4&&c==2{
                let mid=(v[0]+v[1])/2;let side=(v[0]-v[1])/2;
                let l=mid+side*5/4;let r=mid-side*5/4;let alpha=if rate==44100{2600}else{2400};
                self.cross[0]+=(l-self.cross[0])*alpha/32768;
                self.cross[1]+=(r-self.cross[1])*alpha/32768;
                v[0]=l+self.cross[1]/8;v[1]=r+self.cross[0]/8;
            }
            for ch in 0..c{frame[ch]=v[ch].clamp(-32768,32767) as i16;}
        }
        Ok(())
    }
}
fn biquad(h:&mut History,c:&[i32;5],x:i32)->i32{
    let sum=i64::from(c[0])*i64::from(x)+i64::from(c[1])*i64::from(h.x1)+i64::from(c[2])*i64::from(h.x2)
        -i64::from(c[3])*i64::from(h.y1)-i64::from(c[4])*i64::from(h.y2);
    let y=(sum/268435456).clamp(-262144,262144) as i32;
    h.x2=h.x1;h.x1=x;h.y2=h.y1;h.y1=y;y
}
