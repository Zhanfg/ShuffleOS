#include <jni.h>
#include <string>
#include "importer.h"
#include "preview.h"
#include <vector>
/* JNI modified UTF-8 is not filesystem UTF-8 for supplementary characters. */
static std::string utf8(JNIEnv *env,jstring s){
    if(!s)return {};
    const jchar *p=env->GetStringChars(s,nullptr);if(!p)return {};
    jsize n=env->GetStringLength(s);std::string r;
    for(jsize i=0;i<n;++i){unsigned c=p[i];if(c>=0xd800&&c<=0xdbff&&i+1<n&&p[i+1]>=0xdc00&&p[i+1]<=0xdfff)c=0x10000+((c-0xd800)<<10)+(p[++i]-0xdc00);
        if(c<128)r+=(char)c;else if(c<2048){r+=(char)(0xc0|(c>>6));r+=(char)(0x80|(c&63));}
        else if(c<65536){r+=(char)(0xe0|(c>>12));r+=(char)(0x80|((c>>6)&63));r+=(char)(0x80|(c&63));}
        else{r+=(char)(0xf0|(c>>18));r+=(char)(0x80|((c>>12)&63));r+=(char)(0x80|((c>>6)&63));r+=(char)(0x80|(c&63));}}
    env->ReleaseStringChars(s,p);return r;
}
extern "C" JNIEXPORT jstring JNICALL Java_org_shuffleos_importer_MainActivity_importNative(JNIEnv *env,jclass,jstring source,jstring root,jint rate,jboolean allow){
    auto a=utf8(env,source),b=utf8(env,root);char name[4096],error[4096];
    int rc=shuffle_import(a.c_str(),b.c_str(),rate,allow,name,sizeof name,error,sizeof error);
    // Android stages under an ASCII basename; return only ASCII extension or error status.
    if(rc)return env->NewStringUTF("ERROR: native import failed (unsupported file, collision or I/O)");
    return env->NewStringUTF(name);
}

extern "C" JNIEXPORT jshortArray JNICALL Java_org_shuffleos_importer_MainActivity_previewNative(JNIEnv *env,jclass,jstring path,jint preset){
    try{
        auto p=utf8(env,path);
        std::vector<int16_t> pcm(48000*2*15);
        size_t count=0;
        if(shuffle_preview(p.c_str(),preset,pcm.data(),pcm.size(),&count))return nullptr;
        jshortArray result=env->NewShortArray(static_cast<jsize>(count));
        if(result)env->SetShortArrayRegion(result,0,static_cast<jsize>(count),pcm.data());
        return result;
    }catch(...){return nullptr;}
}
