use shuffle_core::{audio,lyrics,player::{self,Block,Decoder,Sink,State,Status},fat::{Volume,Sectors,File},Error};
#[test]
fn classification_and_timestamps(){
    assert_eq!(audio::probe(b"RIFFxxxxWAVE"),audio::Hint::Wave);
    assert_eq!(audio::classify(b"/a.MP3",b"ID3"),audio::Format::Mp3);
    for n in 0..12{let p=&b"RIFFxxxxWAVE"[..n];let _=audio::probe(p);}
    let mut times=Vec::new();
    assert_eq!(lyrics::line(b"[00:01.23][02:03.456]hello\r\n",|ms,s|{assert_eq!(s,b"hello");times.push(ms);0}),Ok(0));
    assert_eq!(times,[1230,123456]);
    assert!(lyrics::line(b"[00:01][00:60]hello",|_,_|panic!("partial callback")).is_err());
}
struct D{calls:u32,invalid:bool}
impl Decoder for D{
    fn pull(&mut self,p:&mut[i16])->Result<Block,Error>{
        self.calls+=1;p[..2].copy_from_slice(&[100,-100]);
        Ok(Block{frames:if self.invalid{65}else if self.calls==1{1}else{0},channels:2,rate:48000})
    }
}
struct S{calls:u32}
impl Sink for S{
    fn submit(&mut self,p:&[i16],b:Block)->Result<bool,Error>{
        assert_eq!(p,[100,-100]);assert_eq!(b.channels,2);self.calls+=1;Ok(self.calls>1)
    }
}
#[test]
fn playback_backpressure_and_error(){
    let mut p=State::new();let mut d=D{calls:0,invalid:false};let mut s=S{calls:0};
    assert_eq!(p.step(&mut d,&mut s),Status::Wait);
    assert_eq!(p.step(&mut d,&mut s),Status::Progress);assert_eq!(d.calls,1);
    assert_eq!(p.step(&mut d,&mut s),Status::Eof);assert_eq!(p.step(&mut d,&mut s),Status::Eof);assert_eq!(d.calls,2);
    let mut p=State::new();d.invalid=true;
    assert_eq!(p.step(&mut d,&mut s),Status::Error);
}
struct Disk{cycle:bool}
impl Sectors for Disk{
    fn read(&mut self,lba:u32,b:&mut[u8;512])->Result<(),Error>{
        b.fill(0);
        match lba {
            0=>{b[11..13].copy_from_slice(&512u16.to_le_bytes());b[13]=1;b[14]=1;b[16]=1;
                b[32..36].copy_from_slice(&70000u32.to_le_bytes());b[36..40].copy_from_slice(&600u32.to_le_bytes());b[44]=2;b[510]=0x55;b[511]=0xaa;}
            1=>{b[8..12].copy_from_slice(&0x0fffffffu32.to_le_bytes());b[12..16].copy_from_slice(&(if self.cycle{3u32}else{4}).to_le_bytes());b[16..20].copy_from_slice(&0x0fffffffu32.to_le_bytes());}
            601=>{b[..11].copy_from_slice(b"TRACK   WAV");b[26]=3;b[28..32].copy_from_slice(&1024u32.to_le_bytes());}
            602=>b.fill(42),603=>b.fill(43),_=>return Err(Error::Io)
        }Ok(())
    }
}
#[test]
fn fat_read_and_cycle(){
    let mut d=Disk{cycle:false};let v=Volume::mount(&mut d,0,70000).unwrap();
    let f=v.find(&mut d,b"TRACK   WAV").unwrap().unwrap();assert_eq!(f,File{first:3,size:1024});
    let mut buf=[0;4];v.read(&mut d,f,510,&mut buf).unwrap();assert_eq!(buf,[42,42,43,43]);
    assert!(v.read(&mut d,f,1023,&mut buf).is_err());
    d.cycle=true;assert_eq!(v.read(&mut d,f,510,&mut buf),Err(Error::Cycle));
    assert!(Volume::mount(&mut d,0,1).is_err());
}
