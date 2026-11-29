#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <thread>
#include <filesystem>
#include "importer.h"
#include "i18n.h"
static HWND window,mode,lossy,button,status;
static std::string utf8(const std::wstring &s){int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);if(n<=0)return {};std::string r(n,'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,r.data(),n,nullptr,nullptr);r.pop_back();return r;}
static std::wstring wide(const std::string &s){int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);if(n<=0)return L"Error";std::wstring r(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,r.data(),n);r.pop_back();return r;}
static std::wstring tr(const char *en,const char *zh){return wide(i18n::tr(en,zh));}
static void start(){
    std::vector<wchar_t> buf(65536);
    OPENFILENAMEW dlg{};dlg.lStructSize=sizeof dlg;dlg.hwndOwner=window;dlg.lpstrFile=buf.data();dlg.nMaxFile=(DWORD)buf.size();
    dlg.lpstrFilter=i18n::chinese?L"音频文件\0*.wav;*.aiff;*.aif;*.mp3;*.flac;*.opus;*.ogg;*.aac;*.m4a;*.wma;*.ape\0所有文件\0*.*\0":L"Audio files\0*.wav;*.aiff;*.aif;*.mp3;*.flac;*.opus;*.ogg;*.aac;*.m4a;*.wma;*.ape\0All files\0*.*\0";
    dlg.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg))return;
    std::vector<std::wstring> paths;std::wstring first=buf.data();const wchar_t *p=buf.data()+first.size()+1;
    if(!*p)paths.push_back(first);else for(;*p;p+=wcslen(p)+1)paths.push_back(first+L"\\"+p);
    BROWSEINFOW bi{};bi.hwndOwner=window;bi.lpszTitle=i18n::chinese?L"选择 iPod 存储卷或测试文件夹":L"Select the iPod volume (or a test folder)";bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    auto item=SHBrowseForFolderW(&bi);if(!item)return;wchar_t dest[MAX_PATH];BOOL ok=SHGetPathFromIDListW(item,dest);CoTaskMemFree(item);if(!ok)return;
    int rates[]={0,192,160,128,96,64};int sel=(int)SendMessageW(mode,CB_GETCURSEL,0,0);
    if(sel<0||sel>5)return;int rate=rates[sel],allow=SendMessageW(lossy,BM_GETCHECK,0,0)==BST_CHECKED;
    EnableWindow(button,FALSE);SetWindowTextW(status,tr("Importing... Please keep the volume connected.","正在导入，请保持存储设备连接。").c_str());
    std::thread([paths,root=utf8(dest),rate,allow](){
        unsigned success=0;std::string errors;
        for(auto &file:paths){char name[4096],err[4096];if(!shuffle_import(utf8(file).c_str(),root.c_str(),rate,allow,name,sizeof name,err,sizeof err))++success;else{errors+=utf8(std::filesystem::path(file).filename().wstring())+": "+i18n::error(err);errors+="\n";}}
        auto msg=new std::wstring(wide(i18n::summary(success,paths.size())+"\n"+errors));
        if(!PostMessageW(window,WM_APP+1,0,(LPARAM)msg))delete msg;
    }).detach();
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_COMMAND&&LOWORD(w)==1){start();return 0;}
    if(msg==WM_APP+1){auto p=(std::wstring*)l;SetWindowTextW(status,p->c_str());delete p;EnableWindow(button,TRUE);return 0;}
    if(msg==WM_CLOSE&&!IsWindowEnabled(button)){MessageBoxW(h,tr("Import in progress.","正在导入，请稍候。").c_str(),L"ShuffleImport",MB_OK);return 0;}
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,msg,w,l);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    i18n::init(PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_CHINESE);
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=proc;c.lpszClassName=L"ShuffleImport";c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&c);
    window=CreateWindowW(c.lpszClassName,tr("ShuffleImport - Music importer","ShuffleImport - 音乐导入").c_str(),WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,100,100,620,340,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    CreateWindowW(L"STATIC",tr("Import music to the selected volume /Music folder.","音乐将导入选定存储卷的 Music 文件夹。").c_str(),WS_CHILD|WS_VISIBLE,20,20,570,28,window,nullptr,instance,nullptr);
    mode=CreateWindowW(L"COMBOBOX",nullptr,WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,20,58,350,220,window,nullptr,instance,nullptr);
    for(auto label:{tr("Preserve original","保留原始文件"),tr("Hi-Fi+ · 192 kbps","Hi-Fi+ · 192 kbps"),tr("Hi-Fi · 160 kbps","高音质 · 160 kbps"),tr("Balanced · 128 kbps","均衡 · 128 kbps"),tr("Compact · 96 kbps","紧凑 · 96 kbps"),tr("Ultra · 64 kbps","极限容量 · 64 kbps")})SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)label.c_str());
    SendMessageW(mode,CB_SETCURSEL,2,0);
    lossy=CreateWindowW(L"BUTTON",tr("Allow re-encoding lossy sources (quality loss)","允许有损音频再次编码（音质可能下降）").c_str(),WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,20,104,560,24,window,nullptr,instance,nullptr);
    button=CreateWindowW(L"BUTTON",tr("Select music and destination","选择音乐和目标存储").c_str(),WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,20,142,350,40,window,(HMENU)1,instance,nullptr);
    status=CreateWindowW(L"STATIC",tr("Ready. Source files are not modified.","等待导入，原始文件不会被修改。").c_str(),WS_CHILD|WS_VISIBLE,20,198,570,98,window,nullptr,instance,nullptr);
    HFONT font=(HFONT)GetStockObject(DEFAULT_GUI_FONT);
    for(HWND child=GetWindow(window,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))SendMessageW(child,WM_SETFONT,(WPARAM)font,TRUE);
    ShowWindow(window,show);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}CoUninitialize();return 0;
}
