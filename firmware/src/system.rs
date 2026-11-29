//! An integrated portable system: indexed storage, selected track, PCM session,
 //! and exclusive USB export/reclaim. Actual device drivers remain separate.
use crate::{audio::Format,fat::{File,Volume},hal::{BlockDevice,Ownership,Owner},
library::{Library,Order,Repeat,Track},msc::{Msc,Reply},wave::{Source,Wave},aiff::Aiff,player::{Block,Decoder,Sink,State,Status},fx::Fx,Error};
pub struct System<D:BlockDevice,const N:usize>{
    disk:D,ownership:Ownership,volume:Option<Volume>,index:Library<N>,order:Order,msc:Msc
}
impl<D:BlockDevice,const N:usize> System<D,N>{
    pub fn boot(disk:D)->Result<Self,Error>{
        let mut s=Self{disk,ownership:Ownership::new(),volume:None,index:Library::new(),order:Order::new(0,1),msc:Msc::new()};
        s.rescan()?;Ok(s)
    }
    fn rescan(&mut self)->Result<(),Error>{
        self.volume=None;self.index.clear();self.order=Order::new(0,1);
        let count=self.disk.sector_count();
        let volume=Volume::mount(&mut self.disk,0,count)?;
        self.index.scan(&volume,&mut self.disk)?;
        self.order=Order::new(self.index.tracks().len(),self.ownership.generation().wrapping_add(1));
        self.volume=Some(volume);Ok(())
    }
    pub fn owner(&self)->Owner{self.ownership.owner()}
    pub fn tracks(&self)->&[Track]{self.index.tracks()}
    pub fn select(&mut self,i:usize)->Result<(),Error>{self.order.select(i)}
    pub fn mode(&mut self,mode:Repeat){self.order.set_mode(mode)}
    pub fn next(&mut self,automatic:bool)->Option<usize>{self.order.next(automatic)}
    pub fn previous(&mut self)->Option<usize>{self.order.previous()}
    pub fn export(&mut self)->Result<(),Error>{
        self.ownership.export(&mut self.disk)?;self.volume=None;self.index.clear();self.order=Order::new(0,1);self.msc.reset();Ok(())
    }
    pub fn reclaim(&mut self)->Result<(),Error>{self.ownership.reclaim(&mut self.disk)?;self.rescan()}
    pub fn usb(&mut self,cbw:&[u8],out:&[u8],input:&mut[u8])->Result<Reply,Error>{
        if self.owner()!=Owner::Usb{return Err(Error::Invalid)}
        self.msc.execute(&mut self.disk,cbw,out,input)
    }
    /// Fail closed on any write error, since allocation metadata may have been
    /// partially committed. A fresh independent filesystem check is required.
    pub fn create_root_file(&mut self,name:&[u8;11],data:&[u8],scratch:&mut[u32])->Result<(),Error>{
        if self.owner()!=Owner::Firmware{return Err(Error::Invalid)}
        let v=self.volume.ok_or(Error::Invalid)?;
        self.volume=None;self.index.clear();
        if let Err(e)=crate::fat_write::create(&v,&mut self.disk,name,data,scratch){
            self.ownership.fault();return Err(e)
        }
        if let Err(e)=self.rescan(){self.ownership.fault();return Err(e)}
        Ok(())
    }
    pub fn open(&mut self,preset:u32)->Result<Session<'_,D>,Error>{
        if self.owner()!=Owner::Firmware{return Err(Error::Invalid)}
        let track=*self.index.tracks().get(self.order.current().ok_or(Error::Invalid)?).ok_or(Error::Bounds)?;
        let source=FatSource{disk:&mut self.disk,volume:self.volume.ok_or(Error::Invalid)?,file:track.file};
        let decoder=match track.format{Format::Wav=>PcmDecoder::Wave(Wave::open(source)?),Format::Aiff=>PcmDecoder::Aiff(Aiff::open(source)?),_=>return Err(Error::Unsupported)};
        Ok(Session{decoder,state:State::new(),fx:Fx::new(preset)?,paused:false,frames:0})
    }
}
struct FatSource<'a,D>{disk:&'a mut D,volume:Volume,file:File}
impl<D:BlockDevice> Source for FatSource<'_,D>{
    fn size(&self)->u32{self.file.size}
    fn read(&mut self,offset:u32,out:&mut[u8])->Result<(),Error>{self.volume.read(self.disk,self.file,offset,out)}
}
enum PcmDecoder<S>{Wave(Wave<S>),Aiff(Aiff<S>)}
impl<S:Source> Decoder for PcmDecoder<S>{
    fn pull(&mut self,pcm:&mut[i16])->Result<Block,Error>{match self{Self::Wave(v)=>v.pull(pcm),Self::Aiff(v)=>v.pull(pcm)}}
}
pub struct Session<'a,D>{decoder:PcmDecoder<FatSource<'a,D>>,state:State,fx:Fx,paused:bool,frames:u64}
struct Processed<'a,S>{sink:&'a mut S,fx:&'a mut Fx,frames:&'a mut u64}
impl<S:Sink> Sink for Processed<'_,S>{
    fn submit(&mut self,pcm:&[i16],block:Block)->Result<bool,Error>{
        let mut buf=[0i16;128];let pcm2=&mut buf[..pcm.len()];pcm2.copy_from_slice(pcm);
        let mut trial=*self.fx;
        match trial.process(pcm2,block.channels,block.rate){Ok(())|Err(Error::Unsupported)=>{},Err(e)=>return Err(e)}
        if self.sink.submit(pcm2,block)?{*self.fx=trial;*self.frames+=block.frames as u64;Ok(true)}else{Ok(false)}
    }
}
impl<D:BlockDevice> Session<'_,D>{
    pub fn pause(&mut self,value:bool){self.paused=value}
    pub fn frames(&self)->u64{self.frames}
    pub fn step(&mut self,sink:&mut impl Sink)->Status{
        if self.paused{return Status::Wait}
        self.state.step(&mut self.decoder,&mut Processed{sink,fx:&mut self.fx,frames:&mut self.frames})
    }
}
