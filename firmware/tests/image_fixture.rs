#[test]
fn verify_generated_image(){
    let Ok(path)=std::env::var("SHUFFLE_VIRTUAL_IMAGE")else{return};
    let image=std::fs::read(path).unwrap();
    let v=shuffle_core::boot::Image::parse(&image).unwrap();
    assert_eq!(v.sequence,1);
    assert!(!v.payload.is_empty());
    println!("virtual envelope verified: {} payload bytes; NOT FLASHABLE",v.payload.len());
}
