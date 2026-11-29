//! Only this module crosses the C boundary. C callers must provide valid
//! pointers, initialized structs, and callbacks which never unwind/re-enter.
use core::ffi::c_void;
use core::slice;
use crate::{audio,lyrics,player,fx,Error};
type Pull=unsafe extern "C" fn(*mut c_void,*mut i16,usize,*mut usize,*mut u16,*mut u32)->i32;
type Sink=unsafe extern "C" fn(*mut c_void,*const i16,usize,u16,u32)->i32;
type Visit=unsafe extern "C" fn(*mut c_void,u32,*const u8,usize)->i32;
struct D(Pull,*mut c_void);
impl player::Decoder for D{
    fn pull(&mut self,pcm:&mut [i16])->Result<player::Block,Error>{
        let mut b=player::Block{frames:0,channels:0,rate:0};
        let r=unsafe{(self.0)(self.1,pcm.as_mut_ptr(),pcm.len(),&mut b.frames,&mut b.channels,&mut b.rate)};
        if r==0{Ok(b)}else{Err(Error::Io)}
    }
}
struct S(Sink,*mut c_void);
impl player::Sink for S{
    fn submit(&mut self,pcm:&[i16],b:player::Block)->Result<bool,Error>{
        match unsafe{(self.0)(self.1,pcm.as_ptr(),b.frames,b.channels,b.rate)}{0=>Ok(true),1=>Ok(false),_=>Err(Error::Io)}
    }
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_step(state:*mut player::State,pull:Option<Pull>,dc:*mut c_void,sink:Option<Sink>,sc:*mut c_void)->u32{
    let (Some(p),Some(s))=(pull,sink)else{return 3};
    if state.is_null(){return 3}
    // State contains only the PCM region and counters; decoder context may
    // refer to the separate C WAV struct, never to State itself.
    unsafe{&mut *state}.step(&mut D(p,dc),&mut S(s,sc)) as u32
}
#[no_mangle]
pub extern "C" fn shuffle_rs_state_size()->usize{core::mem::size_of::<player::State>()}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_probe(p:*const u8,n:usize)->u32{
    if p.is_null()||n>isize::MAX as usize{return 0}
    audio::probe(unsafe{slice::from_raw_parts(p,n)}) as u32
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_lyrics(p:*const u8,n:usize,visit:Option<Visit>,ctx:*mut c_void)->i32{
    let Some(visit)=visit else{return -1};
    if p.is_null()||n>4096{return -1}
    lyrics::line(unsafe{slice::from_raw_parts(p,n)},|ms,text|unsafe{visit(ctx,ms,text.as_ptr(),text.len())}).unwrap_or(-1)
}
#[no_mangle]
pub extern "C" fn shuffle_rs_fx_size()->usize{core::mem::size_of::<fx::Fx>()}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fx_init(s:*mut fx::Fx,preset:u32)->i32{
    if s.is_null(){return -1}
    match fx::Fx::new(preset){Ok(v)=>{unsafe{s.write(v)};0},Err(_)=>-1}
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fx_process(s:*mut fx::Fx,p:*mut i16,n:usize,ch:u16,rate:u32)->i32{
    if s.is_null()||p.is_null()||n>128{return -1}
    unsafe{&mut *s}.process(unsafe{slice::from_raw_parts_mut(p,n)},ch,rate).map_or(-1,|_|0)
}

use crate::fat::{Volume,Sectors,File};
type Sector=unsafe extern "C" fn(*mut c_void,u32,*mut u8)->i32;
type NativeSector=unsafe extern "C" fn(*mut c_void,u32,*mut u8,usize)->i32;
#[repr(C)]
pub struct CFat{read:Option<Sector>,ctx:*mut c_void,base:u32,total:u32,fat:u32,data:u32,clusters:u32,root:u32,spc:u8,native_read:Option<NativeSector>,bps:u16,kind:u8,root_sectors:u32}
#[repr(C)]
pub struct CFile{fs:*mut CFat,first:u32,size:u32}
struct Dev{legacy:Option<Sector>,native:Option<NativeSector>,ctx:*mut c_void,bps:u16}
impl Sectors for Dev{
    fn sector_size(&self)->usize{usize::from(self.bps)}
    fn read_sector(&mut self,lba:u32,out:&mut[u8])->Result<(),Error>{
        if out.len()!=self.sector_size(){return Err(Error::Bounds)}
        let rc=if let Some(f)=self.native{unsafe{f(self.ctx,lba,out.as_mut_ptr(),out.len())}}
        else if self.bps==512{let f=self.legacy.ok_or(Error::Invalid)?;unsafe{f(self.ctx,lba,out.as_mut_ptr())}}
        else{return Err(Error::Unsupported)};
        if rc==0{Ok(())}else{Err(Error::Io)}
    }
}
impl CFat{
    fn parts(&self)->Option<(Volume,Dev)>{
        let kind=match self.kind{16=>crate::fat::Kind::Fat16,32=>crate::fat::Kind::Fat32,_=>return None};
        if !matches!(self.bps,512|4096)||self.native_read.is_none()&&(self.bps!=512||self.read.is_none()){return None}
        Some((Volume{base:self.base,total:self.total,fat:self.fat,data:self.data,clusters:self.clusters,root:self.root,spc:self.spc,bps:self.bps,kind,root_sectors:self.root_sectors},Dev{legacy:self.read,native:self.native_read,ctx:self.ctx,bps:self.bps}))
    }
    fn new(v:Volume,d:Dev)->Self{
        Self{read:d.legacy,ctx:d.ctx,base:v.base,total:v.total,fat:v.fat,data:v.data,clusters:v.clusters,root:v.root,spc:v.spc,native_read:d.native,bps:v.bps,kind:match v.kind{crate::fat::Kind::Fat16=>16,crate::fat::Kind::Fat32=>32},root_sectors:v.root_sectors}
    }
}
#[no_mangle]
pub extern "C" fn shuffle_rs_fat_size()->usize{core::mem::size_of::<CFat>()}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fat_mount(out:*mut CFat,read:Option<Sector>,ctx:*mut c_void,base:u32,count:u32)->i32{
    if read.is_none()||out.is_null(){return -1}
    let mut d=Dev{legacy:read,native:None,ctx,bps:512};
    match Volume::mount(&mut d,base,count){
        Ok(v) if v.kind()==crate::fat::Kind::Fat32=>{unsafe{out.write(CFat::new(v,d))};0},_=>-1
    }
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fat_mount_native(out:*mut CFat,read:Option<NativeSector>,ctx:*mut c_void,base:u32,count:u32,bps:u16)->i32{
    if read.is_none()||out.is_null()||!matches!(bps,512|4096){return -1}
    let mut d=Dev{legacy:None,native:read,ctx,bps};
    match Volume::mount(&mut d,base,count){
        Ok(v)=>{unsafe{out.write(CFat::new(v,d))};0},Err(_)=>-1
    }
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fat_find(fs:*mut CFat,name:*const u8,out:*mut CFile)->i32{
    if fs.is_null()||name.is_null()||out.is_null(){return -1}
    let Some((v,mut d))=(unsafe{&*fs}).parts()else{return -1};
    match v.find(&mut d,unsafe{&*(name as *const [u8;11])}){
        Ok(Some(f))=>{unsafe{out.write(CFile{fs,first:f.first,size:f.size})};0},Ok(None)=>1,Err(_)=>-1
    }
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fat_read(file:*mut CFile,offset:u32,out:*mut u8,n:usize)->i32{
    if file.is_null()||n>isize::MAX as usize{return -1}
    let f=unsafe{&*file};if f.fs.is_null()||offset>f.size||n>(f.size-offset) as usize{return -1}
    if n==0{return 0}if out.is_null(){return -1}
    let Some((v,mut d))=(unsafe{&*f.fs}).parts()else{return -1};
    v.read(&mut d,File{first:f.first,size:f.size},offset,unsafe{slice::from_raw_parts_mut(out,n)}).map_or(-1,|_|0)
}
type FatVisit=unsafe extern "C" fn(*mut c_void,*const u8,*const CFile)->i32;
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_fat_walk(fs:*mut CFat,visit:Option<FatVisit>,ctx:*mut c_void)->i32{
    let Some(visit)=visit else{return -1};if fs.is_null(){return -1}
    let Some((v,mut d))=(unsafe{&*fs}).parts()else{return -1};
    v.walk(&mut d,|path,f|{
        let mut name=[0u8;2048];name[..path.len()].copy_from_slice(path);
        let c=CFile{fs,first:f.first,size:f.size};
        unsafe{visit(ctx,name.as_ptr(),&c)}
    }).unwrap_or(-1)
}
#[no_mangle]
pub unsafe extern "C" fn shuffle_rs_classify(path:*const u8,p:*const u8,n:usize)->u32{
    if path.is_null()||p.is_null()||n>isize::MAX as usize{return 0}
    // Paths supplied by C are NUL-terminated; cap scan at walker path size.
    let mut len=0;while len<2048&&unsafe{*path.add(len)}!=0{len+=1;}
    if len==2048{return 0}
    audio::classify(unsafe{slice::from_raw_parts(path,len)},unsafe{slice::from_raw_parts(p,n)}) as u32
}


#[no_mangle]
pub extern "C" fn shuffle_rs_virtual_selftest()->i32{
    crate::virtual_test::run().map_or(-1,|_|0)
}
