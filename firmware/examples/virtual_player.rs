//! Read-only user-facing virtual player over a regular FAT32 image.
//! PCM output is a new file; never accesses a block device.
use shuffle_core::{Error,hal::BlockDevice,fat::Sectors,system::System,player::{Sink,Block,Status}};
use std::{fs::{File,OpenOptions},io::{Read,Seek,SeekFrom,Write},path::Path};
struct Disk(File,u32);
impl Sectors for Disk{
    fn read(&mut self,lba:u32,b:&mut[u8;512])->Result<(),Error>{
        if lba>=self.1{return Err(Error::Bounds)}
        self.0.seek(SeekFrom::Start(u64::from(lba)*512)).and_then(|_|self.0.read_exact(b)).map_err(|_|Error::Io)
    }
}
impl BlockDevice for Disk{
    fn sector_count(&self)->u32{self.1}
    fn write(&mut self,_:u32,_:&[u8;512])->Result<(),Error>{Err(Error::Unsupported)}
    fn flush(&mut self)->Result<(),Error>{Ok(())}
}
struct Output(File,Option<(u32,u16)>);
impl Sink for Output{
    fn submit(&mut self,p:&[i16],b:Block)->Result<bool,Error>{
        let fmt=(b.rate,b.channels);
        if self.1.is_some_and(|x|x!=fmt){return Err(Error::Invalid)}
        self.1=Some(fmt);
        for &sample in p{self.0.write_all(&sample.to_le_bytes()).map_err(|_|Error::Io)?;}
        Ok(true)
    }
}
fn run()->Result<(),String>{
    let a:Vec<String>=std::env::args().collect();
    if a.len()!=2&&a.len()!=5{return Err("usage: virtual_player <FAT32 image> [track-index output.pcm preset(0..4)]".into())}
    let meta=std::fs::metadata(&a[1]).map_err(|e|e.to_string())?;
    if !meta.is_file()||meta.len()%512!=0||meta.len()/512>u64::from(u32::MAX){return Err("only regular sector-aligned images accepted".into())}
    let disk=Disk(File::open(&a[1]).map_err(|e|e.to_string())?,(meta.len()/512) as u32);
    let mut sys=System::<_,1024>::boot(disk).map_err(|e|format!("{e:?}"))?;
    for (i,t) in sys.tracks().iter().enumerate(){println!("{i}\t{:?}\t{}\t{}",t.format,t.file.size,String::from_utf8_lossy(t.path()));}
    if a.len()==2{return Ok(())}
    let index=a[2].parse::<usize>().map_err(|e|e.to_string())?;let preset=a[4].parse::<u32>().map_err(|e|e.to_string())?;
    sys.select(index).map_err(|e|format!("{e:?}"))?;
    let mut s=sys.open(preset).map_err(|e|format!("{e:?}"))?;
    let path=Path::new(&a[3]);let file=OpenOptions::new().write(true).create_new(true).open(path).map_err(|e|e.to_string())?;
    let result=(||{
        let mut out=Output(file,None);
        loop{match s.step(&mut out){Status::Progress=>{},Status::Eof=>break,x=>return Err(format!("playback: {x:?}"))}}
        out.0.sync_all().map_err(|e|e.to_string())?;
        println!("PCM16 little-endian, {:?}, {} frames",out.1,s.frames());Ok(())
    })();
    if result.is_err(){let _=std::fs::remove_file(path);}result
}
fn main(){if let Err(e)=run(){eprintln!("{e}");std::process::exit(1)}}
