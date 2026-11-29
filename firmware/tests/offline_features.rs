use shuffle_core::{Error,journal::{self,Slots,RECORD_BYTES},boot::Image,tuning::{Band,Eq},metadata};
struct Mem([[u8;RECORD_BYTES];2]);
impl Slots for Mem{
    fn read(&mut self,s:usize,b:&mut[u8;RECORD_BYTES])->Result<(),Error>{*b=self.0[s];Ok(())}
    fn write(&mut self,s:usize,b:&[u8;RECORD_BYTES])->Result<(),Error>{self.0[s]=*b;Ok(())}
    fn flush(&mut self)->Result<(),Error>{Ok(())}
}
#[test]
fn resume_torn_write(){
    let mut m=Mem([[0;RECORD_BYTES];2]);assert!(journal::load(&mut m).unwrap().is_none());
    let old=journal::save(&mut m,1,2,100).unwrap();let latest=journal::save(&mut m,1,2,200).unwrap();
    assert_eq!(journal::load(&mut m).unwrap().unwrap().1,latest);
    m.0[1][17]^=1;assert_eq!(journal::load(&mut m).unwrap().unwrap().1,old);
}
#[test]
fn image_bounds(){
    let mut b=vec![0;36];b[..8].copy_from_slice(b"SHUFVRT1");b[8..12].copy_from_slice(&4u32.to_le_bytes());
    b[12..20].copy_from_slice(&1u64.to_le_bytes());b[32..].copy_from_slice(b"test");
    b[20..24].copy_from_slice(&journal::crc32(b"test").to_le_bytes());
    assert_eq!(Image::parse(&b).unwrap().payload,b"test");b[35]^=1;assert!(Image::parse(&b).is_err());
}
#[test]
fn tuning_and_lyrics(){
    let mut e=Eq::new(&[Band::BYPASS],48000,16384,30000).unwrap();
    let mut b=[1000,-1000,32767,-32768];e.process(&mut b,2,48000).unwrap();assert_eq!(b,[500,-500,16383,-16384]);
    assert!(Eq::new(&[Band([1<<28,0,0,0,1<<28])],48000,32768,32767).is_err());
    let mut v=vec![0;4];v.extend_from_slice(&1u32.to_le_bytes());let text=b"LYRICS=hello";
    v.extend_from_slice(&(text.len() as u32).to_le_bytes());v.extend_from_slice(text);
    assert_eq!(metadata::vorbis_lyrics(&v,|x|{assert_eq!(x,b"hello");1}),Ok(1));
    v.pop();assert!(metadata::vorbis_lyrics(&v,|_|0).is_err());
    let mut tag=b"ID3\x03\0\0\0\0\0\x12USLT\0\0\0\x08\0\0\x03eng\0abc".to_vec();
    assert_eq!(metadata::id3_lyrics(&tag,|sync,p|{assert!(!sync);assert_eq!(&p[5..],b"abc");1}),Ok(1));
    tag.pop();assert!(metadata::id3_lyrics(&tag,|_,_|0).is_err());
}
