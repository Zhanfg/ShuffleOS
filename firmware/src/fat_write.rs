//! Restricted FAT32 root SFN creation. No deletion, overwrite, directory growth,
 //! LFN writing or full crash recovery. Only use with exclusive firmware ownership.
use crate::{Error,fat::Volume,hal::BlockDevice};
fn le16(p:&[u8])->u16{u16::from_le_bytes([p[0],p[1]])}
fn le32(p:&[u8])->u32{u32::from_le_bytes([p[0],p[1],p[2],p[3]])}
fn read(v:&Volume,d:&mut impl BlockDevice,sector:u32,b:&mut[u8;512])->Result<(),Error>{
    if sector>=v.total{return Err(Error::Bounds)}d.read(v.base.checked_add(sector).ok_or(Error::Bounds)?,b)
}
fn write(v:&Volume,d:&mut impl BlockDevice,sector:u32,b:&[u8;512])->Result<(),Error>{
    if sector>=v.total{return Err(Error::Bounds)}d.write(v.base.checked_add(sector).ok_or(Error::Bounds)?,b)
}
fn fat_entry(v:&Volume,d:&mut impl BlockDevice,fat:u32,c:u32)->Result<u32,Error>{
    let mut b=[0;512];read(v,d,fat.checked_add(c/128).ok_or(Error::Bounds)?,&mut b)?;
    Ok(le32(&b[(c%128) as usize*4..])&0x0fffffff)
}
fn set_fat(v:&Volume,d:&mut impl BlockDevice,fat:u32,c:u32,value:u32)->Result<(),Error>{
    let sector=fat.checked_add(c/128).ok_or(Error::Bounds)?;let mut b=[0;512];read(v,d,sector,&mut b)?;
    let at=(c%128) as usize*4;let old=le32(&b[at..]);if old&0x0fffffff!=0{return Err(Error::Invalid)}
    b[at..at+4].copy_from_slice(&((old&0xf0000000)|value).to_le_bytes());write(v,d,sector,&b)
}
fn valid_name(name:&[u8;11])->bool{
    for p in [&name[..8],&name[8..]]{
        let mut padding=false;
        for &b in p{if b==b' '{padding=true;}else if padding||!(b.is_ascii_uppercase()||b.is_ascii_digit()||b==b'_'){return false}}
    }
    name[0]!=b' '
}
fn find_slot(v:&Volume,d:&mut impl BlockDevice,name:&[u8;11])->Result<(u32,usize,bool),Error>{
    let mut root=v.root;let mut free=None;
    for _ in 0..v.clusters.min(4096){
        if root<2||root-2>=v.clusters||root>=0x0ffffff0{return Err(Error::Invalid)}
        let start=v.data+(root-2)*u32::from(v.spc);
        for i in 0..u32::from(v.spc){
            let sector=start+i;let mut b=[0;512];read(v,d,sector,&mut b)?;
            for (j,e) in b.chunks_exact(32).enumerate(){
                if e[0]==0{
                    // Never remove the final directory terminator without
                    // preserving a successor. Directory growth is unsupported.
                    if j<15&&free.is_none(){free=Some((sector,j*32,true))}
                    return free.ok_or(Error::Capacity)
                }
                if e[0]==0xe5{if free.is_none(){free=Some((sector,j*32,false));}continue}
                if e[11]!=0x0f&&e[..11].eq_ignore_ascii_case(name){return Err(Error::Invalid)}
            }
        }
        let next=fat_entry(v,d,v.fat,root)?;
        if next>=0x0ffffff8{return free.ok_or(Error::Capacity)}
        root=next;
    }Err(Error::Cycle)
}
/// Create a root 8.3 file using caller scratch for the allocation list.
/// Failure after a write may orphan clusters; caller must stop writes and run
/// an independent filesystem check. Never call on a host-owned volume.
pub fn create(v:&Volume,d:&mut impl BlockDevice,name:&[u8;11],payload:&[u8],scratch:&mut[u32])->Result<(),Error>{
    if v.kind()!=crate::fat::Kind::Fat32||v.sector_size()!=512||d.sector_size()!=512{return Err(Error::Unsupported)}
    if !valid_name(name)||payload.len()>u32::MAX as usize{return Err(Error::Invalid)}
    let (slot,offset,terminator)=find_slot(v,d,name)?;
    let cluster_bytes=usize::from(v.spc)*512;
    let required=payload.len().div_ceil(cluster_bytes);
    if required>scratch.len()||required>v.clusters as usize{return Err(Error::Capacity)}
    let mut boot=[0;512];read(v,d,0,&mut boot)?;
    let reserved=u32::from(le16(&boot[14..]));let fats=u32::from(boot[16]);let fat_size=le32(&boot[36..]);let flags=le16(&boot[40..]);
    if !(1..=2).contains(&fats)||reserved==0||reserved.checked_add(fats.checked_mul(fat_size).ok_or(Error::Bounds)?).ok_or(Error::Bounds)?!=v.data{return Err(Error::Invalid)}
    let (first,number)=if flags&128!=0{(v.fat,1)}else{(reserved,fats)};
    let mut found=0;
    for c in 2..v.clusters+2{
        if found==required{break}
        if c>=0x0ffffff0{break}
        if fat_entry(v,d,v.fat,c)?==0{
            for i in 0..number{if fat_entry(v,d,first+i*fat_size,c)?!=0{return Err(Error::Invalid)}}
            scratch[found]=c;found+=1;
        }
    }
    if found!=required{return Err(Error::Capacity)}
    // 1. Write contents into currently free clusters, with zeroed slack.
    let mut at=0;
    for &c in &scratch[..required]{
        let start=v.data+(c-2)*u32::from(v.spc);
        for i in 0..u32::from(v.spc){
            let mut b=[0;512];let n=(payload.len()-at).min(512);b[..n].copy_from_slice(&payload[at..at+n]);at+=n;write(v,d,start+i,&b)?;
        }
    }
    d.flush()?;
    // Mark free-count hints unknown before modifying allocation metadata.
    let fsinfo=u32::from(le16(&boot[48..]));let backup=u32::from(le16(&boot[50..]));
    let infos=[fsinfo,backup.checked_add(fsinfo).unwrap_or(u32::MAX)];
    let mut hints=[None;2];
    for (i,&info) in infos.iter().enumerate(){
        if info==0||info>=reserved{continue}
        let mut b=[0;512];read(v,d,info,&mut b)?;
        if le32(&b)==0x41615252&&le32(&b[484..])==0x61417272&&le32(&b[508..])==0xaa550000{
            let previous=le32(&b[488..]);
            if previous<=v.clusters&&previous>=required as u32{hints[i]=Some(previous-required as u32);}
            b[488..496].fill(0xff);write(v,d,info,&b)?;
        }
    }
    d.flush()?;
    // 2. Commit FAT chain to active/mirrored copies, then flush.
    for (i,&c) in scratch[..required].iter().enumerate(){
        let next=scratch[..required].get(i+1).copied().unwrap_or(0x0fffffff);
        for f in 0..number{set_fat(v,d,first+f*fat_size,c,next)?;}
    }
    d.flush()?;
    // 3. Publish a directory entry only after data and allocation are durable.
    let mut b=[0;512];read(v,d,slot,&mut b)?;
    if (terminator&&b[offset]!=0)||(!terminator&&b[offset]!=0xe5){return Err(Error::Invalid)}
    let c=scratch[..required].first().copied().unwrap_or(0);
    b[offset..offset+32].fill(0);b[offset..offset+11].copy_from_slice(name);b[offset+11]=0x20;
    // FAT date 1980-01-01 (no trusted RTC).
    b[offset+16..offset+18].copy_from_slice(&33u16.to_le_bytes());
    b[offset+18..offset+20].copy_from_slice(&33u16.to_le_bytes());
    b[offset+20..offset+22].copy_from_slice(&((c>>16) as u16).to_le_bytes());
    b[offset+24..offset+26].copy_from_slice(&33u16.to_le_bytes());
    b[offset+26..offset+28].copy_from_slice(&(c as u16).to_le_bytes());
    b[offset+28..offset+32].copy_from_slice(&(payload.len() as u32).to_le_bytes());
    if terminator{b[offset+32]=0;}
    write(v,d,slot,&b)?;d.flush()?;
    // Restore only previously valid free-count hints, after directory commit.
    for (i,&info) in infos.iter().enumerate(){
        if let Some(free)=hints[i]{
            let mut b=[0;512];read(v,d,info,&mut b)?;
            b[488..492].copy_from_slice(&free.to_le_bytes());write(v,d,info,&b)?;
        }
    }
    d.flush()?;
    let file=v.find(d,name)?.ok_or(Error::Io)?;
    let mut at=0;let mut chunk=[0;512];
    while at<payload.len(){let n=(payload.len()-at).min(512);v.read(d,file,at as u32,&mut chunk[..n])?;
        if chunk[..n]!=payload[at..at+n]{return Err(Error::Io)}at+=n;}
    Ok(())
}
