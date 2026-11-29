#include "i18n.h"
#include <cassert>
int main(){
    i18n::init(true);
    // CI invokes with explicit language override, independent of runner locale.
    const char* env=std::getenv("SHUFFLE_LANG");
    if(env&&std::strcmp(env,"en")==0){
        assert(!i18n::chinese);assert(i18n::summary(1,2)=="1 / 2 imported successfully");
    }else{
        assert(i18n::chinese);assert(i18n::summary(1,2)=="成功导入 1 / 2 个文件");
        assert(i18n::error("destination already exists; not overwritten")=="目标文件已存在，未覆盖");
    }
}
