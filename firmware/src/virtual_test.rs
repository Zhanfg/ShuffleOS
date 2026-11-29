//! Synthetic storage for the ARM virt simulator. Not a physical backend.
use crate::{Error,fat::Sectors,hal::{BlockDevice,Owner},system::System,player::{Block,Sink,Status},kernel::{Queue,Event},mix,tuning::{Eq,Band},journal::crc32};
struct Disk{data:[u8;512]}
impl Disk{
    fn new()->Self{
        let mut data=[0u8;512];
        data[..4].copy_from_slice(b"RIFF");data[4..8].copy_from_slice(&44u32.to_le_bytes());
        data[8..16].copy_from_slice(b"WAVEfmt ");data[16..20].copy_from_slice(&16u32.to_le_bytes());
        data[20..22].copy_from_slice(&1u16.to_le_bytes());data[22..24].copy_from_slice(&2u16.to_le_bytes());
        data[24..28].copy_from_slice(&44100u32.to_le_bytes());data[28..32].copy_from_slice(&176400u32.to_le_bytes());
        data[32..34].copy_from_slice(&4u16.to_le_bytes());data[34..36].copy_from_slice(&16u16.to_le_bytes());
        data[36..40].copy_from_slice(b"data");data[40..44].copy_from_slice(&8u32.to_le_bytes());
        for (i,v) in [100i16,-100,200,-200].into_iter().enumerate(){data[44+i*2..46+i*2].copy_from_slice(&v.to_le_bytes());}
        Self{data}
    }
}
impl Sectors for Disk{
    fn read(&mut self,lba:u32,b:&mut[u8;512])->Result<(),Error>{
        b.fill(0);
        match lba{
            0=>{b[11..13].copy_from_slice(&512u16.to_le_bytes());b[13]=1;b[14]=1;b[16]=1;
                b[32..36].copy_from_slice(&70000u32.to_le_bytes());b[36..40].copy_from_slice(&600u32.to_le_bytes());b[44]=2;b[510]=0x55;b[511]=0xaa;}
            1=>{b[8..12].copy_from_slice(&0x0fffffffu32.to_le_bytes());b[12..16].copy_from_slice(&0x0fffffffu32.to_le_bytes());}
            601=>{b[..11].copy_from_slice(b"TRACK   WAV");b[26]=3;b[28..32].copy_from_slice(&52u32.to_le_bytes());}
            602=>b.copy_from_slice(&self.data),
            _=>return Err(Error::Io)
        }Ok(())
    }
}
impl BlockDevice for Disk{
    fn sector_count(&self)->u32{70000}
    fn write(&mut self,lba:u32,b:&[u8;512])->Result<(),Error>{if lba!=602{return Err(Error::Bounds)}self.data=*b;Ok(())}
    fn flush(&mut self)->Result<(),Error>{Ok(())}
}
struct Check{first:i16,frames:usize}
impl Sink for Check{
    fn submit(&mut self,p:&[i16],b:Block)->Result<bool,Error>{
        if p!=[self.first,-100,200,-200]||b.frames!=2||b.channels!=2||b.rate!=44100{return Err(Error::Invalid)}
        self.frames+=b.frames;Ok(true)
    }
}
fn command(op:u8,read:bool)->[u8;31]{
    let mut b=[0;31];b[..4].copy_from_slice(b"USBC");b[8..12].copy_from_slice(&512u32.to_le_bytes());
    b[12]=if read{128}else{0};b[14]=10;b[15]=op;b[17..21].copy_from_slice(&602u32.to_be_bytes());b[23]=1;b
}
pub fn run()->Result<(),Error>{
    let mut queue=Queue::<2>::new();queue.push(Event::Toggle)?;queue.push(Event::Tick)?;
    if queue.pop()!=Some(Event::Toggle){return Err(Error::Invalid)}
    let mut system=System::<_,2>::boot(Disk::new())?;
    if system.tracks().len()!=1{return Err(Error::Invalid)}
    let mut sink=Check{first:100,frames:0};
    {let mut s=system.open(0)?;if s.step(&mut sink)!=Status::Progress||s.step(&mut sink)!=Status::Eof||sink.frames!=2{return Err(Error::Invalid)}}
    system.export()?;
    if system.owner()!=Owner::Usb||system.open(0).is_ok(){return Err(Error::Invalid)}
    let mut data=[0;512];
    if system.usb(&command(0x28,true),&[],&mut data)?.status!=0{return Err(Error::Io)}
    data[44..46].copy_from_slice(&123i16.to_le_bytes());
    if system.usb(&command(0x2a,false),&data,&mut [])?.status!=0{return Err(Error::Io)}
    system.reclaim()?;
    sink.first=123;sink.frames=0;
    {let mut s=system.open(0)?;if s.step(&mut sink)!=Status::Progress||s.step(&mut sink)!=Status::Eof||sink.frames!=2{return Err(Error::Invalid)}}
    let mut p=[1000,-1000];mix::voice(&mut p,&[100],2,16384)?;
    if p!=[600,-400]{return Err(Error::Invalid)}
    let mut eq=Eq::new(&[Band::BYPASS],48000,16384,32767)?;eq.process(&mut p,2,48000)?;
    if p!=[300,-200]||crc32(b"123456789")!=0xcbf43926{return Err(Error::Invalid)}
    Ok(())
}
