#include "importer.h"
#include "transfer.h"
#include <chrono>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/audio_fifo.h>
#include <libavutil/channel_layout.h>
#include <libavutil/error.h>
#include <libavutil/opt.h>
#include <libswresample/swresample.h>
}
namespace fs=std::filesystem;
static void check(int code,const char *where){
    if(code<0){char b[AV_ERROR_MAX_STRING_SIZE];av_strerror(code,b,sizeof b);throw std::runtime_error(std::string(where)+": "+b);}
}
static void require(bool ok,const char *msg){if(!ok)throw std::runtime_error(msg);}
static std::string pathstr(const fs::path &p){return p.u8string();}
struct Audio {
    AVFormatContext *in=nullptr,*out=nullptr;
    AVCodecContext *dec=nullptr,*enc=nullptr;
    AVFrame *frame=nullptr,*converted=nullptr,*encode_frame=nullptr;
    AVPacket *packet=nullptr,*encoded=nullptr;
    SwrContext *swr=nullptr;
    AVAudioFifo *fifo=nullptr;
    int index=-1;
    int64_t pts=0;
    ~Audio(){
        if(out&&out->pb)avio_closep(&out->pb);
        avformat_free_context(out);avformat_close_input(&in);
        avcodec_free_context(&dec);avcodec_free_context(&enc);
        av_frame_free(&frame);av_frame_free(&converted);av_frame_free(&encode_frame);
        av_packet_free(&packet);av_packet_free(&encoded);swr_free(&swr);
        if(fifo)av_audio_fifo_free(fifo);
    }
    void open(const std::string &path){
        in=avformat_alloc_context();require(in,"input allocation failed");
        in->probesize=1048576;in->max_analyze_duration=3000000;
        in->protocol_whitelist=av_strdup("file");
        in->format_whitelist=av_strdup("wav,aiff,flac,mp3,mov,mp4,m4a,3gp,3g2,mj2,aac,ogg,asf,ape");
        require(in->protocol_whitelist&&in->format_whitelist,"input allocation failed");
        check(avformat_open_input(&in,path.c_str(),nullptr,nullptr),"open input");
        check(avformat_find_stream_info(in,nullptr),"read streams");
        const AVCodec *codec=nullptr;
        index=av_find_best_stream(in,AVMEDIA_TYPE_AUDIO,-1,-1,&codec,0);
        check(index,"select audio");require(codec,"unsupported decoder");
        dec=avcodec_alloc_context3(codec);require(dec,"decoder allocation failed");
        check(avcodec_parameters_to_context(dec,in->streams[index]->codecpar),"decoder parameters");
        require(dec->ch_layout.nb_channels==1||dec->ch_layout.nb_channels==2,"Only mono/stereo supported; no automatic downmix");
        dec->thread_count=1;check(avcodec_open2(dec,codec,nullptr),"open decoder");
    }
    bool lossless() const {
        auto id=dec->codec_id;
        const AVCodecDescriptor *d=avcodec_descriptor_get(id);
        return d&&(d->props&AV_CODEC_PROP_LOSSLESS)&&!(d->props&AV_CODEC_PROP_LOSSY);
    }
    void encode_packets(AVFrame *f){
        check(avcodec_send_frame(enc,f),"send encoder frame");
        for(;;){
            int r=avcodec_receive_packet(enc,encoded);
            if(r==AVERROR(EAGAIN)||r==AVERROR_EOF)break;
            check(r,"encode packet");
            av_packet_rescale_ts(encoded,enc->time_base,out->streams[0]->time_base);
            encoded->stream_index=0;check(av_interleaved_write_frame(out,encoded),"write Opus packet");
            av_packet_unref(encoded);
        }
    }
    void drain(bool final){
        int chunk=enc->frame_size;require(chunk>0,"invalid encoder frame size");
        while(av_audio_fifo_size(fifo)>=chunk||(final&&av_audio_fifo_size(fifo)>0)){
            int n=std::min(chunk,av_audio_fifo_size(fifo));
            av_frame_unref(encode_frame);
            encode_frame->format=enc->sample_fmt;encode_frame->sample_rate=48000;encode_frame->nb_samples=n;
            check(av_channel_layout_copy(&encode_frame->ch_layout,&enc->ch_layout),"copy channels");
            check(av_frame_get_buffer(encode_frame,0),"allocate encoder frame");
            require(av_audio_fifo_read(fifo,reinterpret_cast<void**>(encode_frame->extended_data),n)==n,"FIFO read");
            encode_frame->pts=pts;pts+=n;encode_packets(encode_frame);
        }
    }
    void convert(AVFrame *f){
        int n=f?f->nb_samples:0;
        if(f){
            require(f->ch_layout.nb_channels==enc->ch_layout.nb_channels&&f->sample_rate==dec->sample_rate&&f->format==dec->sample_fmt,"audio format changed");
        }
        int cap=swr_get_out_samples(swr,n);check(cap,"resampler size");
        if(cap==0)return;
        require(cap<=1048576,"oversized audio frame");
        av_frame_unref(converted);converted->format=enc->sample_fmt;converted->sample_rate=48000;converted->nb_samples=cap;
        check(av_channel_layout_copy(&converted->ch_layout,&enc->ch_layout),"copy channels");
        check(av_frame_get_buffer(converted,0),"allocate PCM");
        int made=swr_convert(swr,converted->extended_data,cap,f?(const uint8_t**)f->extended_data:nullptr,n);
        check(made,"resample");
        if(made){check(av_audio_fifo_realloc(fifo,av_audio_fifo_size(fifo)+made),"FIFO size");
            require(av_audio_fifo_write(fifo,reinterpret_cast<void**>(converted->extended_data),made)==made,"FIFO write");drain(false);}
    }
    void decode(AVPacket *p){
        check(avcodec_send_packet(dec,p),"send decoder packet");
        for(;;){int r=avcodec_receive_frame(dec,frame);if(r==AVERROR(EAGAIN)||r==AVERROR_EOF)break;
            check(r,"decode frame");convert(frame);av_frame_unref(frame);}
    }
    void transcode(const std::string &path,int rate){
        const AVCodec *codec=avcodec_find_encoder_by_name("libopus");require(codec,"embedded libopus missing");
        enc=avcodec_alloc_context3(codec);require(enc,"encoder allocation failed");
        enc->sample_rate=48000;enc->sample_fmt=AV_SAMPLE_FMT_S16;enc->bit_rate=rate*1000;enc->time_base={1,48000};
        av_channel_layout_default(&enc->ch_layout,dec->ch_layout.nb_channels);
        check(av_opt_set(enc->priv_data,"vbr","on",0),"set VBR");
        check(av_opt_set(enc->priv_data,"application","audio",0),"set audio application");
        enc->flags|=AV_CODEC_FLAG_GLOBAL_HEADER;
        check(avcodec_open2(enc,codec,nullptr),"open Opus encoder");
        check(avformat_alloc_output_context2(&out,nullptr,"opus",path.c_str()),"allocate Ogg output");
        require(out,"output allocation failed");
        AVStream *stream=avformat_new_stream(out,nullptr);require(stream,"stream allocation failed");
        stream->time_base=enc->time_base;
        check(avcodec_parameters_from_context(stream->codecpar,enc),"output parameters");
        /* A small, explicit metadata budget fits the firmware OpusTags reader. */
        const char *keys[]={"title","artist","album","album_artist","track","disc","date","genre","lyrics","unsyncedlyrics","replaygain_track_gain","replaygain_album_gain"};
        size_t budget=6000;
        for(auto key:keys){
            const AVDictionaryEntry *v=av_dict_get(in->streams[index]->metadata,key,nullptr,0);
            if(!v)v=av_dict_get(in->metadata,key,nullptr,0);
            if(!v)continue;
            size_t n=strlen(key)+strlen(v->value)+12;
            if(n<=budget){check(av_dict_set(&stream->metadata,key,v->value,0),"copy metadata");budget-=n;}
        }
        check(avio_open(&out->pb,path.c_str(),AVIO_FLAG_WRITE),"open output");
        check(avformat_write_header(out,nullptr),"write header");
        check(swr_alloc_set_opts2(&swr,&enc->ch_layout,enc->sample_fmt,48000,&dec->ch_layout,dec->sample_fmt,dec->sample_rate,0,nullptr),"resampler");
        check(swr_init(swr),"initialize resampler");
        fifo=av_audio_fifo_alloc(enc->sample_fmt,enc->ch_layout.nb_channels,enc->frame_size);
        frame=av_frame_alloc();converted=av_frame_alloc();encode_frame=av_frame_alloc();packet=av_packet_alloc();encoded=av_packet_alloc();
        require(fifo&&frame&&converted&&encode_frame&&packet&&encoded,"audio buffers");
        int r;
        while((r=av_read_frame(in,packet))>=0){if(packet->stream_index==index)decode(packet);av_packet_unref(packet);}
        require(r==AVERROR_EOF,"input packet read failed");decode(nullptr);
        for(unsigned i=0;i<16&&swr_get_delay(swr,48000)>0;++i){int64_t before=swr_get_delay(swr,48000);convert(nullptr);if(swr_get_delay(swr,48000)>=before)break;}
        drain(true);require(pts>0,"empty audio");encode_packets(nullptr);
        check(av_write_trailer(out),"finish Ogg");check(avio_closep(&out->pb),"close Ogg");
    }
};
struct TempDir{
    fs::path p;
    explicit TempDir(const fs::path &root){
        std::random_device rd;
        for(int i=0;i<20;++i){p=root/(".shuffle-import-"+std::to_string(rd()));if(fs::create_directory(p))return;}
        throw std::runtime_error("Cannot create staging directory");
    }
    ~TempDir(){std::error_code e;fs::remove_all(p,e);}
};
static void put(char *out,size_t cap,const std::string &s){if(out&&cap){size_t n=std::min(cap-1,s.size());memcpy(out,s.data(),n);out[n]=0;}}
extern "C" int shuffle_import(const char *source,const char *root,int rate,int allow_lossy,char *result,size_t cap,char *error,size_t errcap){
    try{
        require(source&&root&&result&&cap,"invalid parameters");
        require(rate==0||rate==64||rate==96||rate==128||rate==160||rate==192,"invalid bitrate");
        fs::path src=fs::u8path(source),base=fs::u8path(root);
        require(fs::is_regular_file(src)&&fs::is_directory(base),"select existing source and destination directory");
        auto music=base/"Music";fs::create_directories(music);
        #ifdef __ANDROID__
        // The JNI caller supplies an app-private staging root, never the USB volume.
        TempDir temp(base);
#else
        TempDir temp(fs::temp_directory_path());
#endiffs::path selected=src;std::string decision="preserved";
        auto encoding_start=std::chrono::steady_clock::now();
        Audio audio;audio.open(pathstr(src));
        auto id=audio.dec->codec_id;
        if(rate&&id!=AV_CODEC_ID_OPUS&&(audio.lossless()||allow_lossy)){
            auto encoded=temp.p/"track.opus";audio.transcode(pathstr(encoded),rate);
            if(fs::file_size(encoded)<fs::file_size(src)){selected=encoded;decision="Opus VBR";}
        }
        fs::path dest=music/src.filename();
        if(selected!=src)dest.replace_extension(".opus");
        require(!fs::exists(dest),"destination already exists; not overwritten");
        fs::path lrc=src;lrc.replace_extension(".lrc");fs::path dst_lrc=dest;dst_lrc.replace_extension(".lrc");
        bool copy_lrc=fs::is_regular_file(lrc);
        if(copy_lrc)require(!fs::exists(dst_lrc),"destination LRC already exists");
        std::string name=pathstr(dest.filename());
        require(name.size()<cap,"result path too long");
        // Copy into a staging file, then rename on the target volume. Do not overwrite.
        double encode_seconds=std::chrono::duration<double>(std::chrono::steady_clock::now()-encoding_start).count();
        auto staged=selected;
        TransferStats stats{};
        bool created=false;
        try {
            // copy_file without overwrite is portable to FAT and prevents existing-file replacement.
            stats=verified_copy(staged,dest);created=true;
            if(copy_lrc)(void)verified_copy(lrc,dst_lrc);
        }catch(...){if(created){std::error_code ec;fs::remove(dest,ec);}throw;}
        put(result,cap,name);put(error,errcap,decision+"; source="+std::to_string(fs::file_size(src))+" B; output="+std::to_string(stats.bytes)+" B; prepare="+std::to_string(encode_seconds)+" s; write="+std::to_string(stats.seconds)+" s; SHA-256 verified");return 0;
    }catch(const std::exception &e){put(error,errcap,e.what());return -1;}catch(...){put(error,errcap,"unknown import failure");return -1;}
}
