//! Read-only FAT16/FAT32, native 512/4096-byte logical sectors, bounded VFAT walks.
use crate::Error;
pub const MAX_SECTOR:usize=4096;
pub trait Sectors {
    fn sector_size(&self)->usize{512}
    // Legacy 512-byte interface. Native 4K backends override read_sector.
    fn read(&mut self,_lba:u32,_out:&mut[u8;512])->Result<(),Error>{Err(Error::Unsupported)}
    fn read_sector(&mut self,lba:u32,out:&mut[u8])->Result<(),Error>{
        if self.sector_size()!=512{return Err(Error::Unsupported)}
        self.read(lba,out.try_into().map_err(|_|Error::Bounds)?)
    }
}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub enum Kind{Fat16,Fat32}
#[derive(Clone,Copy,Debug)]
pub struct Volume{pub(crate) base:u32,pub(crate) total:u32,pub(crate) fat:u32,pub(crate) data:u32,pub(crate) clusters:u32,pub(crate) root:u32,pub(crate) spc:u8,pub(crate) bps:u16,pub(crate) kind:Kind,pub(crate) root_sectors:u32}
#[derive(Clone,Copy,Debug,PartialEq,Eq)]
pub struct File{pub first:u32,pub size:u32}
fn u16le(b:&[u8],i:usize)->u16{u16::from_le_bytes([b[i],b[i+1]])}
fn u32le(b:&[u8],i:usize)->u32{u32::from_le_bytes([b[i],b[i+1],b[i+2],b[i+3]])}
impl Volume{
    pub fn kind(&self)->Kind{self.kind}
    pub fn sector_size(&self)->usize{usize::from(self.bps)}
    pub fn mount(dev:&mut impl Sectors,base:u32,count:u32)->Result<Self,Error>{
        if count==0||base.checked_add(count-1).is_none(){return Err(Error::Bounds)}
        let bps=dev.sector_size();if !matches!(bps,512|4096){return Err(Error::Unsupported)}
        let mut buf=[0;MAX_SECTOR];let b=&mut buf[..bps];dev.read_sector(base,b)?;
        let short_total=u32::from(u16le(b,19));let long_total=u32le(b,32);
        let total=if short_total!=0{short_total}else{long_total};
        let reserved=u32::from(u16le(b,14));let fats=u32::from(b[16]);let spc=b[13];
        let sz16=u32::from(u16le(b,22));let root_entries=u32::from(u16le(b,17));
        let sz=if sz16!=0{sz16}else{u32le(b,36)};
        if b[510..512]!=[0x55,0xaa]||usize::from(u16le(b,11))!=bps||!spc.is_power_of_two()||spc>128||
          reserved==0||!(1..=2).contains(&fats)||sz==0||total==0||total>count{return Err(Error::Invalid)}
        let root_sectors=(root_entries*32).div_ceil(bps as u32);
        let root_start=reserved.checked_add(fats.checked_mul(sz).ok_or(Error::Bounds)?).ok_or(Error::Bounds)?;
        let data=root_start.checked_add(root_sectors).ok_or(Error::Bounds)?;
        if data>=total{return Err(Error::Invalid)}
        let clusters=(total-data)/u32::from(spc);
        let (kind,root,active,width)=if (4085..65525).contains(&clusters){
            if sz16==0||root_entries==0||root_entries*32%bps as u32!=0{return Err(Error::Invalid)}
            (Kind::Fat16,root_start,0,2)
        }else if (65525..=0x0ffffff5).contains(&clusters){
            if sz16!=0||root_entries!=0||short_total!=0||u16le(b,42)!=0{return Err(Error::Invalid)}
            let flags=u16le(b,40);let active=if flags&128!=0{u32::from(flags&15)}else{0};
            (Kind::Fat32,u32le(b,44),active,4)
        }else{return Err(Error::Unsupported)};
        if active>=fats||u64::from(sz)*((bps/width) as u64)<u64::from(clusters)+2{return Err(Error::Invalid)}
        let v=Self{base,total,fat:reserved+active*sz,data,clusters,root,spc,bps:bps as u16,kind,root_sectors};
        if kind==Kind::Fat32&&!v.valid(root){return Err(Error::Invalid)}Ok(v)
    }
    fn valid(&self,c:u32)->bool{c>=2&&c-2<self.clusters&&c<if self.kind==Kind::Fat16{0xfff0}else{0x0ffffff0}}
    fn sector(&self,dev:&mut impl Sectors,off:u32,b:&mut [u8])->Result<(),Error>{
        if off>=self.total||b.len()!=self.sector_size()||dev.sector_size()!=b.len(){return Err(Error::Bounds)}
        dev.read_sector(self.base.checked_add(off).ok_or(Error::Bounds)?,b)
    }
    fn start(&self,c:u32)->Result<u32,Error>{
        if !self.valid(c){return Err(Error::Invalid)}
        self.data.checked_add((c-2).checked_mul(u32::from(self.spc)).ok_or(Error::Bounds)?).ok_or(Error::Bounds)
    }
    fn next(&self,dev:&mut impl Sectors,c:u32)->Result<Option<u32>,Error>{
        if !self.valid(c){return Err(Error::Invalid)}
        let width=if self.kind==Kind::Fat16{2}else{4};
        let entries=(self.sector_size()/width) as u32;
        let mut buf=[0;MAX_SECTOR];let b=&mut buf[..self.sector_size()];
        self.sector(dev,self.fat.checked_add(c/entries).ok_or(Error::Bounds)?,b)?;
        let at=(c%entries) as usize*width;
        let (v,eoc)=if width==2{(u32::from(u16le(b,at)),0xfff8)}else{(u32le(b,at)&0x0fffffff,0x0ffffff8)};
        if v>=eoc{Ok(None)}else if self.valid(v){Ok(Some(v))}else{Err(Error::Invalid)}
    }

    pub fn read(&self,dev:&mut impl Sectors,file:File,mut off:u32,mut out:&mut [u8])->Result<(),Error>{
        if off>file.size||out.len()> (file.size-off) as usize{return Err(Error::Bounds)}
        if out.is_empty(){return Ok(())}
        let bps=u32::from(self.bps);let bytes=u32::from(self.spc)*bps;if bytes==0{return Err(Error::Invalid)}
        let mut skip=off/bytes;let mut chain=Chain::new(file.first);
        if skip>=self.clusters{return Err(Error::Bounds)}
        for _ in 0..self.clusters{
            let start=self.start(chain.current)?;
            if skip==0{
                let mut at=off%bytes;
                while !out.is_empty()&&at<bytes{
                    let mut buf=[0;MAX_SECTOR];let b=&mut buf[..bps as usize];self.sector(dev,start+at/bps,b)?;
                    let pos=(at%bps) as usize;let n=out.len().min(bps as usize-pos);
                    out[..n].copy_from_slice(&b[pos..pos+n]);out=&mut out[n..];at+=n as u32;
                }
                if out.is_empty(){return Ok(())}off=0;
            }else{skip-=1;}
            if !chain.advance(self,dev)?{return Err(Error::Bounds)}
        }Err(Error::Cycle)
    }
    pub fn walk(&self,dev:&mut impl Sectors,mut visit:impl FnMut(&[u8],File)->i32)->Result<i32,Error>{
        let mut w=Walker{path:[0;2048],ancestors:[0;8],seen:0};
        w.dir(self,dev,self.root,0,0,&mut visit)
    }
    pub fn find(&self,dev:&mut impl Sectors,name:&[u8;11])->Result<Option<File>,Error>{
        let fixed=self.kind==Kind::Fat16;
        let mut c=Chain::new(self.root);
        for _ in 0..if fixed{1}else{self.clusters.min(4096)}{
            let start=if fixed{self.root}else{self.start(c.current)?};
            let count=if fixed{self.root_sectors}else{u32::from(self.spc)};
            for i in 0..count{
                let mut buf=[0;MAX_SECTOR];let b=&mut buf[..self.sector_size()];self.sector(dev,start+i,b)?;
                for e in b.chunks_exact(32){
                    if e[0]==0{return Ok(None)}
                    if e[0]==0xe5||e[11]==15||e[11]&0x18!=0||&e[..11]!=name{continue}
                    let f=entry(self.kind,e);if f.size!=0&&!self.valid(f.first){return Err(Error::Invalid)}return Ok(Some(f))
                }
            }
            if fixed||!c.advance(self,dev)?{return Ok(None)}
        }Err(Error::Cycle)
    }

}
struct Chain{current:u32,slow:Option<u32>,fast:Option<u32>}
impl Chain{
    fn new(c:u32)->Self{Self{current:c,slow:Some(c),fast:Some(c)}}
    fn advance(&mut self,v:&Volume,d:&mut impl Sectors)->Result<bool,Error>{
        self.current=match v.next(d,self.current)?{Some(c)=>c,None=>return Ok(false)};
        if let Some(f)=self.fast{
            self.slow=match self.slow{Some(c)=>v.next(d,c)?,None=>None};
            self.fast=match v.next(d,f)?{Some(c)=>v.next(d,c)?,None=>None};
            if self.fast.is_some()&&self.fast==self.slow{return Err(Error::Cycle)}
        }Ok(true)
    }
}
fn entry(kind:Kind,e:&[u8])->File{let hi=if kind==Kind::Fat32{u32::from(u16le(e,20))<<16}else{0};File{first:(hi|u32::from(u16le(e,26)))&0x0fffffff,size:u32le(e,28)}}
struct Lfn{units:[u16;260],expect:usize,total:usize,sum:u8,active:bool}
impl Lfn{
    fn new()->Self{Self{units:[0;260],expect:0,total:0,sum:0,active:false}}
    fn part(&mut self,e:&[u8]){
        let n=usize::from(e[0]&31);
        if e[0]&64!=0{self.active=(1..=20).contains(&n);self.total=n;self.expect=n;self.sum=e[13];}
        if !self.active||n==0||n!=self.expect||e[0]&160!=0||e[12]!=0||u16le(e,26)!=0||e[13]!=self.sum{self.active=false;return}
        for (i,off) in [1,3,5,7,9,14,16,18,20,22,24,28,30].into_iter().enumerate(){self.units[(n-1)*13+i]=u16le(e,off);}
        self.expect-=1;
    }
    fn name(&self,e:&[u8],out:&mut [u8])->Result<usize,Error>{
        let sum=e[..11].iter().fold(0u8,|a,&b|a.rotate_right(1).wrapping_add(b));
        if !self.active||self.expect!=0||self.sum!=sum{return Err(Error::Invalid)}
        let units=&self.units[..self.total*13];let end=units.iter().position(|&u|u==0).unwrap_or(units.len());
        if end==0||end>255||units[..end].contains(&0xffff)||units.get(end+1..).is_some_and(|x|x.iter().any(|&u|u!=0xffff)){return Err(Error::Invalid)}
        let mut n=0;for c in core::char::decode_utf16(units[..end].iter().copied()){push(out,&mut n,c.map_err(|_|Error::Invalid)?)?;}Ok(n)
    }
}
fn push(out:&mut [u8],n:&mut usize,c:char)->Result<(),Error>{
    if c.is_control()||c=='/'||c=='\\'{return Err(Error::Invalid)}
    let mut b=[0;4];let s=c.encode_utf8(&mut b).as_bytes();
    let end=n.checked_add(s.len()).ok_or(Error::Bounds)?;
    out.get_mut(*n..end).ok_or(Error::Capacity)?.copy_from_slice(s);*n=end;Ok(())
}
fn short(e:&[u8],out:&mut [u8])->Result<usize,Error>{
    let mut n=0;
    for (start,end,flag) in [(0,8,8),(8,11,16)]{
        let part=&e[start..end];let len=part.iter().rposition(|&b|b!=b' ').map_or(0,|i|i+1);
        if start==0&&len==0{return Err(Error::Invalid)}
        if start==8&&len!=0{push(out,&mut n,'.')?;}
        for &b in &part[..len]{
            let c=if b>=128||b==5{'\u{fffd}'}else if e[12]&flag!=0{b.to_ascii_lowercase() as char}else{b as char};
            push(out,&mut n,c)?;
        }
    }Ok(n)
}
struct Walker{path:[u8;2048],ancestors:[u32;8],seen:u32}
impl Walker{
    fn dir(&mut self,v:&Volume,d:&mut impl Sectors,root:u32,depth:usize,plen:usize,visit:&mut impl FnMut(&[u8],File)->i32)->Result<i32,Error>{
        let fixed=depth==0&&v.kind==Kind::Fat16;
        if depth>=8||(!fixed&&!v.valid(root))||self.ancestors[..depth].contains(&root){return Err(Error::Cycle)}
        self.ancestors[depth]=if fixed{0}else{root};let mut chain=Chain::new(root);let mut lfn=Lfn::new();
        for _ in 0..if fixed{1}else{v.clusters.min(4096)}{
            let start=if fixed{root}else{v.start(chain.current)?};
            let count=if fixed{v.root_sectors}else{u32::from(v.spc)};
            for i in 0..count{
                let mut buf=[0;MAX_SECTOR];let b=&mut buf[..v.sector_size()];v.sector(d,start+i,b)?;
                for e in b.chunks_exact(32){
                    if e[0]==0{return Ok(0)}
                    if e[0]==0xe5{lfn.active=false;continue}
                    if e[11]==15{lfn.part(e);continue}
                    self.seen+=1;if self.seen>100000{return Err(Error::Capacity)}
                    if e[11]&8!=0||e[0]==b'.'{lfn.active=false;continue}
                    if plen+2>=self.path.len(){return Err(Error::Capacity)}
                    self.path[plen]=b'/';
                    let rest=&mut self.path[plen+1..2047];
                    let len=lfn.name(e,rest).or_else(|_|short(e,rest))?;
                    lfn.active=false;let end=plen+1+len;self.path[end]=0;
                    let f=entry(v.kind,e);
                    let r=if e[11]&16!=0{self.dir(v,d,f.first,depth+1,end,visit)?}
                    else{if f.size!=0&&!v.valid(f.first){return Err(Error::Invalid)}visit(&self.path[..end],f)};
                    if r!=0{return Ok(r)}
                }
            }
            if fixed||!chain.advance(v,d)?{return Ok(0)}
        }Err(Error::Cycle)
    }
}
