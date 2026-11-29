#pragma once
#include <cstdlib>
#include <string>
#include <cstring>
namespace i18n {
inline bool chinese=false;
inline void init(bool system_chinese){
    const char *lang=std::getenv("SHUFFLE_LANG");
    chinese=lang&&std::strcmp(lang,"zh-CN")==0?true:
            lang&&std::strcmp(lang,"en")==0?false:system_chinese;
}
inline const char *tr(const char *en,const char *zh){return chinese?zh:en;}
inline std::string summary(unsigned ok,size_t total){
    return chinese?"成功导入 "+std::to_string(ok)+" / "+std::to_string(total)+" 个文件":
        std::to_string(ok)+" / "+std::to_string(total)+" imported successfully";
}
inline std::string error(const char *detail){
    if(!chinese)return detail;
    std::string s(detail);
    struct Pair{const char *en,*zh;};
    static const Pair pairs[]={
        {"destination already exists","目标文件已存在，未覆盖"},
        {"destination LRC already exists","目标歌词文件已存在"},
        {"Only mono/stereo supported","仅支持单声道或双声道，不自动混音"},
        {"select existing source and destination directory","请选择有效的音频文件和目标目录"},
        {"invalid bitrate","无效的压缩档位"},
        {"open input","无法打开音频文件"},
        {"read streams","无法读取音频流"},
        {"select audio","未找到支持的音频流"},
        {"open decoder","无法初始化音频解码器"},
        {"unsupported decoder","不支持的音频解码器"},
        {"audio format changed","音频参数在播放过程中发生变化"},
        {"input packet read failed","读取音频数据失败"},
        {"empty audio","音频内容为空"},
        {"Cannot create staging directory","无法创建临时目录"},
        {"publish failed","写入目标文件失败"},
        {"LRC copy failed","复制歌词失败"},
        {"result path too long","文件名过长"},
        {"decode frame","解码失败"},
        {"encode packet","编码失败"},
        {"open output","无法创建输出文件"}
    };
    for(const auto &p:pairs)if(s.rfind(p.en,0)==0)return p.zh;
    return "导入失败：音频不受支持、文件损坏或存储读写异常";
}
}
