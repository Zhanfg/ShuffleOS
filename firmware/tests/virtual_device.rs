use shuffle_core::{Error,hal::{BlockDevice,Owner},fat::Sectors,system::System,player::{Sink,Block,Status},library::Repeat,kernel::{Queue,Event,Timer},mix,update::{self,Manifest,Backend,Phase}};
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
struct Capture{samples:Vec<i16>,wait:bool}
impl Sink for Capture{
    fn submit(&mut self,p:&[i16],b:Block)->Result<bool,Error>{
        assert_eq!(b.channels,2);assert_eq!(b.rate,44100);assert_eq!(p.len(),b.frames*2);
        if self.wait{self.wait=false;return Ok(false)}
        self.samples.extend_from_slice(p);Ok(true)
    }
}
fn cbw(op:u8,len:u32,read:bool,lba:u32,count:u16)->[u8;31]{
    let mut b=[0;31];b[..4].copy_from_slice(b"USBC");b[4..8].copy_from_slice(&7u32.to_le_bytes());
    b[8..12].copy_from_slice(&len.to_le_bytes());b[12]=if read{128}else{0};b[14]=10;
    b[15]=op;b[17..21].copy_from_slice(&lba.to_be_bytes());b[22..24].copy_from_slice(&count.to_be_bytes());b
}
#[test]
fn disk_to_pcm_and_usb_roundtrip(){
    let Ok(path)=std::env::var("SHUFFLE_VIRTUAL_DISK")else{eprintln!("real image fixture is supplied by dedicated CI");return};
    // Only an ordinary scratch image, never a device node.
    assert!(std::fs::metadata(&path).unwrap().is_file());
    let f=OpenOptions::new().read(true).write(true).open(&path).unwrap();let count=(f.metadata().unwrap().len()/512) as u32;
    let mut s=System::<_,32>::boot(Disk(f,count)).unwrap();
    assert_eq!(s.tracks().len(),2);assert_eq!(s.owner(),Owner::Firmware);
    s.mode(Repeat::All);assert_eq!(s.next(false),Some(1));assert_eq!(s.previous(),Some(0));
    let mut cap=Capture{samples:vec![],wait:true};
    {
        let mut session=s.open(0).unwrap();session.pause(true);
        assert_eq!(session.step(&mut cap),Status::Wait);
        session.pause(false);assert_eq!(session.step(&mut cap),Status::Wait);
        for _ in 0..2000{match session.step(&mut cap){Status::Progress=>{},Status::Eof=>break,x=>panic!("{x:?}")}}
        assert_eq!(session.frames(),44100);
    }
    let expected=std::fs::read(std::env::var("SHUFFLE_VIRTUAL_PCM").unwrap()).unwrap();
    let actual:Vec<u8>=cap.samples.iter().flat_map(|p|p.to_le_bytes()).collect();assert_eq!(actual,expected);
    // Resume at a real frame, change PEQ, and mix a decoded mono prompt.
    use shuffle_core::{journal::{Slots,RECORD_BYTES},tuning::{Band,Eq},mix::Prompt};
    struct ResumeSlots([[u8;RECORD_BYTES];2]);
    impl Slots for ResumeSlots{
        fn read(&mut self,n:usize,b:&mut[u8;RECORD_BYTES])->Result<(),Error>{*b=self.0[n];Ok(())}
        fn write(&mut self,n:usize,b:&[u8;RECORD_BYTES])->Result<(),Error>{self.0[n]=*b;Ok(())}
        fn flush(&mut self)->Result<(),Error>{Ok(())}
    }
    let mut slots=ResumeSlots([[0;RECORD_BYTES];2]);
    let bookmark={let mut session=s.open(0).unwrap();session.seek(100).unwrap();
        assert!(session.seek(999999).is_err());assert_eq!(session.frames(),100);
        session.save_resume(&mut slots).unwrap()};
    let mut mixed=Capture{samples:vec![],wait:true};
    {
        let mut session=s.open_resume(bookmark,0).unwrap();
        session.set_eq(Some(Eq::new(&[Band::BYPASS],44100,16384,32767).unwrap())).unwrap();
        let mut prompt=Prompt::new(&[1000,-1000],44100,16384).unwrap();
        assert_eq!(session.step_with_voice(&mut mixed,&mut prompt),Status::Wait);
        assert_eq!(prompt.remaining(),2);assert_eq!(session.frames(),100);
        assert!(session.set_eq(None).is_err());
        assert_eq!(session.step(&mut mixed),Status::Error);
        assert_eq!(session.step_with_voice(&mut mixed,&mut prompt),Status::Progress);
        assert_eq!(prompt.remaining(),0);assert_eq!(session.frames(),164);
    }
    let mut expected_mix:Vec<i16>=cap.samples[200..328].iter().map(|&x|x/2).collect();
    mix::voice(&mut expected_mix[..4],&[1000,-1000],2,16384).unwrap();
    assert_eq!(mixed.samples,expected_mix);
    let mut sector=[0;512];let mut result=[0;512];
    assert!(s.usb(&cbw(0x28,512,true,0,1),&[],&mut sector).is_err());
    s.export().unwrap();assert!(s.open(0).is_err());assert!(s.tracks().is_empty());
    assert_eq!(s.usb(&cbw(0x28,512,true,0,1),&[],&mut sector).unwrap().csw(),[85,83,66,83,7,0,0,0,0,0,0,0,0]);
    // Rewrite the unchanged boot sector on the scratch image only.
    assert_eq!(s.usb(&cbw(0x2a,512,false,0,1),&sector,&mut []).unwrap().status,0);
    assert_eq!(s.usb(&cbw(0x28,512,true,0,1),&[],&mut result).unwrap().status,0);assert_eq!(sector,result);
    assert_eq!(s.usb(&cbw(0x28,512,true,count,1),&[],&mut result).unwrap().status,1);
    assert_eq!(s.usb(&cbw(0x35,0,false,0,0),&[],&mut []).unwrap().status,0);
    // Host prepares a second FAT image using a real filesystem implementation;
    // submit its changed sectors through the virtual USB command path.
    let mut before=File::open(&path).unwrap();let mut after=File::open(std::env::var("SHUFFLE_VIRTUAL_AFTER").unwrap()).unwrap();
    let mut old=[0u8;512];let mut new=[0u8;512];let mut changed=0;
    for lba in 0..count{
        before.read_exact(&mut old).unwrap();after.read_exact(&mut new).unwrap();
        if old!=new{assert_eq!(s.usb(&cbw(0x2a,512,false,lba,1),&new,&mut []).unwrap().status,0);changed+=1;}
    }
    assert!(changed>0);
    s.reclaim().unwrap();assert_eq!(s.tracks().len(),3);assert_eq!(s.owner(),Owner::Firmware);
    assert!(s.open_resume(bookmark,0).is_err());
    let idx=s.tracks().iter().position(|t|t.path().ends_with(b"Added.aiff")).unwrap();s.select(idx).unwrap();
    let mut second=Capture{samples:vec![],wait:false};
    {let mut session=s.open(0).unwrap();loop{match session.step(&mut second){Status::Progress=>{},Status::Eof=>break,x=>panic!("{x:?}")}}assert_eq!(session.frames(),44100);}
    assert_eq!(second.samples,cap.samples);
    println!("Resume, exact seek, custom EQ and transactional voice overlay PASS");
    println!("USB imported AIFF and rescanned: {changed} changed sectors, 44100 stereo frames exact");
    println!("Virtual device FAT32 -> stereo PCM exact, USB exclusivity/read/write/flush/rescan PASS (44100 frames)");
}
struct Staging{data:Vec<u8>,trial:bool,minimum:u64,rolled:bool}
impl Backend for Staging{
    // Explicit test double, not a cryptographic implementation.
    fn authenticate(&mut self,_:&Manifest,s:&[u8;64])->Result<(),Error>{if s[0]==1{Ok(())}else{Err(Error::Invalid)}}
    fn begin(&mut self,_:&Manifest)->Result<(),Error>{self.data.clear();Ok(())}
    fn append(&mut self,o:u32,p:&[u8])->Result<(),Error>{assert_eq!(o as usize,self.data.len());self.data.extend_from_slice(p);Ok(())}
    fn verify_staged(&mut self,m:&Manifest)->Result<(),Error>{if self.data==b"test"&&m.digest==[9;32]{Ok(())}else{Err(Error::Invalid)}}
    fn activate_trial(&mut self,_:&Manifest)->Result<(),Error>{self.trial=true;Ok(())}
    fn commit(&mut self,s:u64)->Result<(),Error>{assert!(self.trial);self.minimum=s;Ok(())}
    fn rollback(&mut self)->Result<(),Error>{self.rolled=true;self.trial=false;Ok(())}
}
#[test]
fn kernel_voice_update(){
    let mut q=Queue::<2>::new();q.push(Event::Toggle).unwrap();q.push(Event::Tick).unwrap();assert!(q.push(Event::Stop).is_err());assert_eq!(q.pop(),Some(Event::Toggle));
    q.push(Event::Stop).unwrap();assert_eq!(q.pop(),Some(Event::Tick));assert_eq!(q.pop(),Some(Event::Stop));
    let mut t=Timer::new(u32::MAX-2,4).unwrap();assert!(!t.poll(0));assert!(t.poll(1));
    let mut pcm=[1000,-1000,32767,32767];mix::voice(&mut pcm,&[1000,32767],2,16384).unwrap();assert_eq!(pcm,[1500,500,32767,32767]);
    let mut b=Staging{data:vec![],trial:false,minimum:1,rolled:false};
    let mut u=update::Update::new(4,1);let m=Manifest{target:4,sequence:2,bytes:4,digest:[9;32]};
    assert!(u.start(&mut b,m,&[0;64]).is_err());u.start(&mut b,m,&[1;64]).unwrap();
    assert!(u.trial(&mut b).is_err());assert!(u.feed(&mut b,1,b"test").is_err());u.feed(&mut b,0,b"te").unwrap();
    assert!(u.finish(&mut b).is_err());u.feed(&mut b,2,b"st").unwrap();u.finish(&mut b).unwrap();u.trial(&mut b).unwrap();
    u.abort(&mut b).unwrap();assert_eq!(u.phase(),Phase::Rollback);assert!(b.rolled);
    let mut u=update::Update::new(4,1);u.start(&mut b,m,&[1;64]).unwrap();u.feed(&mut b,0,b"test").unwrap();u.finish(&mut b).unwrap();u.trial(&mut b).unwrap();u.confirm(&mut b).unwrap();
    assert_eq!(u.phase(),Phase::Committed);assert_eq!(b.minimum,2);
}
