use shuffle_core::{Error,fat::{Sectors,Volume,Kind},hal::{BlockDevice,Owner},system::System,player::{Sink,Block,Status}};
use std::{fs::{File,OpenOptions},io::{Read,Write,Seek,SeekFrom}};
struct Disk{file:File,blocks:u32,bps:usize}
impl Sectors for Disk{
    fn sector_size(&self)->usize{self.bps}
    fn read_sector(&mut self,lba:u32,out:&mut[u8])->Result<(),Error>{
        if lba>=self.blocks||out.len()!=self.bps{return Err(Error::Bounds)}
        self.file.seek(SeekFrom::Start(u64::from(lba)*self.bps as u64)).and_then(|_|self.file.read_exact(out)).map_err(|_|Error::Io)
    }
}
impl BlockDevice for Disk{
    fn sector_count(&self)->u32{self.blocks}
    fn write_sector(&mut self,lba:u32,p:&[u8])->Result<(),Error>{
        if lba>=self.blocks||p.len()!=self.bps{return Err(Error::Bounds)}
        self.file.seek(SeekFrom::Start(u64::from(lba)*self.bps as u64)).and_then(|_|self.file.write_all(p)).map_err(|_|Error::Io)
    }
    fn flush(&mut self)->Result<(),Error>{self.file.sync_all().map_err(|_|Error::Io)}
}
struct Capture(Vec<u8>);
impl Sink for Capture{
    fn submit(&mut self,p:&[i16],b:Block)->Result<bool,Error>{
        assert_eq!((b.rate,b.channels),(44100,2));
        self.0.extend(p.iter().flat_map(|x|x.to_le_bytes()));Ok(true)
    }
}
fn cbw(op:u8,bytes:u32,read:bool,lba:u32,count:u16)->[u8;31]{
    let mut b=[0;31];b[..4].copy_from_slice(b"USBC");b[8..12].copy_from_slice(&bytes.to_le_bytes());
    b[12]=if read{128}else{0};b[14]=10;b[15]=op;b[17..21].copy_from_slice(&lba.to_be_bytes());b[22..24].copy_from_slice(&count.to_be_bytes());b
}
#[test]
fn physical_sector_geometry(){
    let Ok(root)=std::env::var("SHUFFLE_MEDIA_FIXTURES")else{return};
    let oracle=std::fs::read(format!("{root}/oracle.pcm")).unwrap();
    for (filename,bps,kind) in [("fat16-512.img",512,Kind::Fat16),("fat16-4096.img",4096,Kind::Fat16),("fat32-4096.img",4096,Kind::Fat32)]{
        let path=format!("{root}/{filename}");assert!(std::fs::metadata(&path).unwrap().is_file());
        let file=OpenOptions::new().read(true).write(true).open(path).unwrap();
        let blocks=(file.metadata().unwrap().len()/bps as u64) as u32;
        let mut disk=Disk{file,blocks,bps};let v=Volume::mount(&mut disk,0,blocks).unwrap();
        assert_eq!(v.kind(),kind);assert_eq!(v.sector_size(),bps);
        if filename=="fat16-4096.img"{assert_eq!(blocks,492797);}
        let mut system=System::<_,8>::boot(disk).unwrap();
        assert_eq!(system.tracks().len(),1);
        assert_eq!(system.tracks()[0].path(),"/Music/音乐.wav".as_bytes());
        let mut cap=Capture(vec![]);
        {let mut s=system.open(0).unwrap();loop{match s.step(&mut cap){Status::Progress=>{},Status::Eof=>break,e=>panic!("{e:?}")}}}
        assert_eq!(cap.0,oracle);
        assert_eq!(system.create_root_file(b"TEST    DAT",b"no",&mut[0;1]),Err(Error::Unsupported));
        assert_eq!(system.owner(),Owner::Firmware);
        system.export().unwrap();let mut capacity=[0;8];
        assert_eq!(system.usb(&cbw(0x25,8,true,0,0),&[],&mut capacity).unwrap().status,0);
        assert_eq!(u32::from_be_bytes(capacity[..4].try_into().unwrap()),blocks-1);
        assert_eq!(u32::from_be_bytes(capacity[4..].try_into().unwrap()),bps as u32);
        let mut data=vec![0;bps];let mut readback=vec![0;bps];
        assert_eq!(system.usb(&cbw(0x28,bps as u32,true,0,1),&[],&mut data).unwrap().bytes,bps);
        assert_eq!(system.usb(&cbw(0x2a,bps as u32,false,0,1),&data,&mut []).unwrap().status,0);
        assert_eq!(system.usb(&cbw(0x28,bps as u32,true,0,1),&[],&mut readback).unwrap().status,0);
        assert_eq!(data,readback);
        assert_eq!(system.usb(&cbw(0x28,bps as u32,true,blocks,1),&[],&mut readback).unwrap().status,1);
        if bps==4096{assert!(system.usb(&cbw(0x28,512,true,0,1),&[],&mut readback).is_err());}
        system.reclaim().unwrap();assert_eq!(system.tracks().len(),1);
        println!("{filename}: {blocks} x {bps}, {kind:?}, UTF-8 directory, exact PCM and native MSC PASS");
    }
}
