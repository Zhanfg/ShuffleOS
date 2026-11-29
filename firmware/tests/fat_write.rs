use shuffle_core::{fat::{Sectors,Volume},fat_write,hal::BlockDevice,Error};
use std::{fs::{File,OpenOptions},io::{Read,Write,Seek,SeekFrom}};
struct Disk(File,u32);
impl Sectors for Disk{
    fn read(&mut self,lba:u32,b:&mut[u8;512])->Result<(),Error>{
        if lba>=self.1{return Err(Error::Bounds)}
        self.0.seek(SeekFrom::Start(u64::from(lba)*512)).and_then(|_|self.0.read_exact(b)).map_err(|_|Error::Io)
    }
}
impl BlockDevice for Disk{
    fn sector_count(&self)->u32{self.1}
    fn write(&mut self,lba:u32,b:&[u8;512])->Result<(),Error>{
        if lba>=self.1{return Err(Error::Bounds)}
        self.0.seek(SeekFrom::Start(u64::from(lba)*512)).and_then(|_|self.0.write_all(b)).map_err(|_|Error::Io)
    }
    fn flush(&mut self)->Result<(),Error>{self.0.sync_all().map_err(|_|Error::Io)}
}
#[test]
fn create_and_readback(){
    let Ok(path)=std::env::var("SHUFFLE_WRITE_DISK")else{return};
    assert!(std::fs::metadata(&path).unwrap().is_file());
    let f=OpenOptions::new().read(true).write(true).open(path).unwrap();
    let count=(f.metadata().unwrap().len()/512) as u32;
    let mut d=Disk(f,count);let v=Volume::mount(&mut d,0,count).unwrap();
    let data:Vec<u8>=(0..7000).map(|i|(i*17) as u8).collect();
    assert!(fat_write::create(&v,&mut d,b"SHUFCONF DAT",&data,&mut [0;1]).is_err());
    fat_write::create(&v,&mut d,b"SHUFCONF DAT",&data,&mut [0;32]).unwrap();
    assert!(fat_write::create(&v,&mut d,b"SHUFCONF DAT",b"overwrite",&mut [0;32]).is_err());
    let mut b=vec![0;data.len()];let file=v.find(&mut d,b"SHUFCONF DAT").unwrap().unwrap();
    v.read(&mut d,file,0,&mut b).unwrap();assert_eq!(b,data);
    fat_write::create(&v,&mut d,b"EMPTY   DAT",b"",&mut []).unwrap();
    assert_eq!(v.find(&mut d,b"EMPTY   DAT").unwrap().unwrap().size,0);
    println!("FAT32 native SFN create, mirror allocation, readback and no-overwrite: PASS");
}
