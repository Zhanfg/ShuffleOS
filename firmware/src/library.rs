//! Bounded index of FAT32 files. Classification is based on file bytes.
use crate::{audio::{self,Format},fat::{File,Sectors,Volume},Error};
#[derive(Clone,Copy,Debug)]
pub struct Track{pub file:File,pub format:Format,path:[u8;256],len:u16}
impl Track{
    const EMPTY:Self=Self{file:File{first:0,size:0},format:Format::Unknown,path:[0;256],len:0};
    pub fn path(&self)->&[u8]{&self.path[..usize::from(self.len)]}
    /// Resume identity is a non-cryptographic path/geometry fingerprint.
    pub fn identity(&self)->u64{
        let mut h=hash(0xcbf29ce484222325,self.path());
        h=hash(h,&self.file.first.to_le_bytes());
        h=hash(h,&self.file.size.to_le_bytes());hash(h,&(self.format as u32).to_le_bytes())
    }
}
fn hash(mut h:u64,bytes:&[u8])->u64{for &b in bytes{h^=u64::from(b);h=h.wrapping_mul(0x100000001b3);}h}
pub struct Library<const N:usize>{tracks:[Track;N],len:usize}
impl<const N:usize> Default for Library<N>{fn default()->Self{Self::new()}}
impl<const N:usize> Library<N>{
    pub const fn new()->Self{Self{tracks:[Track::EMPTY;N],len:0}}
    pub fn tracks(&self)->&[Track]{&self.tracks[..self.len]}
    pub fn clear(&mut self){self.len=0;}
    pub fn identity(&self)->u64{
        let mut h=0xcbf29ce484222325;
        for t in self.tracks(){h=hash(h,&t.identity().to_le_bytes());}
        h
    }
    pub fn scan(&mut self,volume:&Volume,dev:&mut impl Sectors)->Result<(),Error>{
        self.clear();
        // Limit index candidates by known extensions. Do not index voice prompts.
        let result=volume.walk(dev,|path,file|{
            if path.get(..7).is_some_and(|p|p.eq_ignore_ascii_case(b"/voice/")){return 0}
            let ext=path.iter().rposition(|&x|x==b'.').map(|i|&path[i+1..]).unwrap_or(b"");
            if ![b"wav".as_slice(),b"aiff",b"aif",b"mp3",b"flac",b"opus",b"ogg",b"m4a",b"aac",b"wma",b"ape"].iter().any(|e|ext.eq_ignore_ascii_case(e)){return 0}
            if self.len==N||path.len()>256{return -1}
            let t=&mut self.tracks[self.len];*t=Track::EMPTY;t.file=file;t.path[..path.len()].copy_from_slice(path);t.len=path.len() as u16;self.len+=1;0
        });
        if result!=Ok(0){self.clear();return Err(result.err().unwrap_or(Error::Capacity))}
        let result=(||{
            let mut out=0;
            for i in 0..self.len{
                let mut t=self.tracks[i];let mut buf=[0;512];let n=(t.file.size as usize).min(buf.len());
                volume.read(dev,t.file,0,&mut buf[..n])?;
                t.format=audio::classify(t.path(),&buf[..n]);
                if t.format!=Format::Unknown{self.tracks[out]=t;out+=1;}
            }
            self.len=out;Ok(())
        })();
        if result.is_err(){self.clear();}result
    }
}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Repeat{Off,All,One,Shuffle}
pub struct Order{count:usize,current:usize,mode:Repeat,rng:u32}
impl Order{
    pub fn new(count:usize,seed:u32)->Self{Self{count,current:0,mode:Repeat::Off,rng:seed.max(1)}}
    pub fn set_mode(&mut self,mode:Repeat){self.mode=mode;}
    pub fn current(&self)->Option<usize>{(self.count>0).then_some(self.current)}
    pub fn select(&mut self,i:usize)->Result<(),Error>{if i>=self.count{return Err(Error::Bounds)}self.current=i;Ok(())}
    pub fn next(&mut self,automatic:bool)->Option<usize>{
        if self.count==0{return None}
        if automatic&&self.mode==Repeat::One{return self.current()}
        if self.mode==Repeat::Shuffle&&self.count>1{
            self.rng^=self.rng<<13;self.rng^=self.rng>>17;self.rng^=self.rng<<5;
            let offset=1+self.rng as usize%(self.count-1);
            self.current=(self.current+offset)%self.count;
        }else if self.current+1<self.count{self.current+=1}
        else if !automatic||self.mode==Repeat::All{self.current=0}
        else{return None}
        self.current()
    }
    pub fn previous(&mut self)->Option<usize>{if self.count==0{return None}self.current=if self.current==0{self.count-1}else{self.current-1};self.current()}
}
