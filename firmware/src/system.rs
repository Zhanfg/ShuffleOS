//! An integrated portable system: indexed storage, selected track, PCM session,
 //! and exclusive USB export/reclaim. Actual device drivers remain separate.
use crate::{audio::Format,fat::{File,Volume},hal::{BlockDevice,Ownership,Owner},
library::{Library,Order,Repeat,Track},msc::{Msc,Reply},wave::{Source,Wave},aiff::Aiff,player::{Block,Decoder,Sink,State,Status},fx::Fx,tuning::Eq,mix::{self,Prompt},journal::{self,Resume,Slots},Error};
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
        if v.kind()!=crate::fat::Kind::Fat32||v.sector_size()!=512{return Err(Error::Unsupported)}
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
        let library_id=self.index.identity();let track_id=track.identity();
        let source=FatSource{disk:&mut self.disk,volume:self.volume.ok_or(Error::Invalid)?,file:track.file};
        let decoder=match track.format{Format::Wav=>PcmDecoder::Wave(Wave::open(source)?),Format::Aiff=>PcmDecoder::Aiff(Aiff::open(source)?),_=>return Err(Error::Unsupported)};
        Ok(Session{decoder,state:State::new(),fx:Fx::new(preset)?,paused:false,frames:0,custom:None,library_id,track_id,pending_voice:None})
    }
    pub fn open_resume(&mut self,r:Resume,preset:u32)->Result<Session<'_,D>,Error>{
        if self.owner()!=Owner::Firmware||r.library_id!=self.index.identity(){return Err(Error::Invalid)}
        let mut matches=self.index.tracks().iter().enumerate().filter(|(_,t)|t.identity()==r.track_id);
        let (i,_)=matches.next().ok_or(Error::Invalid)?;
        if matches.next().is_some(){return Err(Error::Invalid)}
        self.select(i)?;
        let mut s=self.open(preset)?;s.seek(r.frame)?;Ok(s)
    }
}
struct FatSource<'a,D>{disk:&'a mut D,volume:Volume,file:File}
impl<D:BlockDevice> Source for FatSource<'_,D>{
    fn size(&self)->u32{self.file.size}
    fn read(&mut self,offset:u32,out:&mut[u8])->Result<(),Error>{self.volume.read(self.disk,self.file,offset,out)}
}
enum PcmDecoder<S>{Wave(Wave<S>),Aiff(Aiff<S>)}
impl<S:Source> PcmDecoder<S>{
    fn rate(&self)->u32{match self{Self::Wave(v)=>v.rate(),Self::Aiff(v)=>v.rate()}}
    fn seek(&mut self,frame:u64)->Result<(),Error>{match self{Self::Wave(v)=>v.seek(frame),Self::Aiff(v)=>v.seek(frame)}}
}
impl<S:Source> Decoder for PcmDecoder<S>{
    fn pull(&mut self,pcm:&mut[i16])->Result<Block,Error>{match self{Self::Wave(v)=>v.pull(pcm),Self::Aiff(v)=>v.pull(pcm)}}
}
pub struct Session<'a,D>{decoder:PcmDecoder<FatSource<'a,D>>,state:State,fx:Fx,paused:bool,frames:u64,custom:Option<Eq>,library_id:u64,track_id:u64,pending_voice:Option<(usize,usize,usize,u32,u16)>}
struct Processed<'a,'p,S>{sink:&'a mut S,fx:&'a mut Fx,custom:&'a mut Option<Eq>,frames:&'a mut u64,prompt:Option<&'a mut Prompt<'p>>}
impl<S:Sink> Sink for Processed<'_,'_,S>{
    fn submit(&mut self,pcm:&[i16],block:Block)->Result<bool,Error>{
        let mut buf=[0i16;128];let pcm2=&mut buf[..pcm.len()];pcm2.copy_from_slice(pcm);
        let mut trial=*self.fx;let mut custom=*self.custom;
        if let Some(eq)=custom.as_mut(){eq.process(pcm2,block.channels,block.rate)?;}
        else{match trial.process(pcm2,block.channels,block.rate){Ok(())|Err(Error::Unsupported)=>{},Err(e)=>return Err(e)}}
        let mut consumed=0;
        if let Some(p)=self.prompt.as_deref_mut(){
            consumed=block.frames.min(p.remaining());
            mix::voice(&mut pcm2[..consumed*usize::from(block.channels)],&p.pcm[p.at..p.at+consumed],block.channels,p.gain)?;
        }
        if self.sink.submit(pcm2,block)?{
            *self.fx=trial;*self.custom=custom;*self.frames+=block.frames as u64;
            if let Some(p)=self.prompt.as_deref_mut(){p.at+=consumed;}
            Ok(true)
        }else{Ok(false)}
    }
}
impl<D:BlockDevice> Session<'_,D>{
    pub fn pause(&mut self,value:bool){self.paused=value}
    pub fn frames(&self)->u64{self.frames}
    pub fn seek(&mut self,frame:u64)->Result<(),Error>{
        self.decoder.seek(frame)?;self.state=State::new();self.pending_voice=None;self.fx.reset();
        if let Some(eq)=self.custom.as_mut(){eq.reset();}
        self.frames=frame;Ok(())
    }
    pub fn set_eq(&mut self,mut eq:Option<Eq>)->Result<(),Error>{
        if self.state.pending!=0||eq.as_ref().is_some_and(|e|e.rate()!=self.decoder.rate()){return Err(Error::Invalid)}
        if let Some(e)=eq.as_mut(){e.reset();}self.custom=eq;self.fx.reset();Ok(())
    }
    pub fn save_resume(&self,slots:&mut impl Slots)->Result<Resume,Error>{
        journal::save(slots,self.library_id,self.track_id,self.frames)
    }
    pub fn step(&mut self,sink:&mut impl Sink)->Status{self.step_inner(sink,None)}
    pub fn step_with_voice(&mut self,sink:&mut impl Sink,prompt:&mut Prompt<'_>)->Status{
        if prompt.rate!=self.decoder.rate(){return Status::Error}
        self.step_inner(sink,Some(prompt))
    }
    fn step_inner(&mut self,sink:&mut impl Sink,prompt:Option<&mut Prompt<'_>>)->Status{
        if self.paused{return Status::Wait}
        let key=prompt.as_ref().map(|p|(p.pcm.as_ptr() as usize,p.pcm.len(),p.at,p.rate,p.gain));
        // A pending block must be retried with the same prompt and cursor.
        // Reject a changed source without consuming PCM or poisoning the session.
        if self.state.pending!=0&&key!=self.pending_voice{return Status::Error}
        let status=self.state.step(&mut self.decoder,&mut Processed{sink,fx:&mut self.fx,custom:&mut self.custom,frames:&mut self.frames,prompt});
        self.pending_voice=if status==Status::Wait&&self.state.pending!=0{key}else{None};
        status
    }
}
