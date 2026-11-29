#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>
#include <shlobj.h>
#include <string>
#include <vector>
#include <thread>
#include "importer.h"
static HWND window,mode,lossy,button,status;
static std::string utf8(const std::wstring &s){int n=WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,nullptr,0,nullptr,nullptr);if(n<=0)return {};std::string r(n,'\0');WideCharToMultiByte(CP_UTF8,0,s.c_str(),-1,r.data(),n,nullptr,nullptr);r.pop_back();return r;}
static std::wstring wide(const std::string &s){int n=MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,nullptr,0);if(n<=0)return L"Error";std::wstring r(n,L'\0');MultiByteToWideChar(CP_UTF8,0,s.c_str(),-1,r.data(),n);r.pop_back();return r;}
static void start(){
    std::vector<wchar_t> buf(65536);
    OPENFILENAMEW dlg{};dlg.lStructSize=sizeof dlg;dlg.hwndOwner=window;dlg.lpstrFile=buf.data();dlg.nMaxFile=(DWORD)buf.size();
    dlg.lpstrFilter=L"Audio files\0*.wav;*.aiff;*.aif;*.mp3;*.flac;*.opus;*.ogg;*.aac;*.m4a;*.wma;*.ape\0All files\0*.*\0";
    dlg.Flags=OFN_EXPLORER|OFN_ALLOWMULTISELECT|OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetOpenFileNameW(&dlg))return;
    std::vector<std::wstring> paths;std::wstring first=buf.data();const wchar_t *p=buf.data()+first.size()+1;
    if(!*p)paths.push_back(first);else for(;*p;p+=wcslen(p)+1)paths.push_back(first+L"\\"+p);
    BROWSEINFOW bi{};bi.hwndOwner=window;bi.lpszTitle=L"Select the iPod volume (or a test folder)";bi.ulFlags=BIF_RETURNONLYFSDIRS|BIF_NEWDIALOGSTYLE;
    auto item=SHBrowseForFolderW(&bi);if(!item)return;wchar_t dest[MAX_PATH];BOOL ok=SHGetPathFromIDListW(item,dest);CoTaskMemFree(item);if(!ok)return;
    int rates[]={0,192,160,128,96,64};int sel=(int)SendMessageW(mode,CB_GETCURSEL,0,0);
    if(sel<0||sel>5)return;int rate=rates[sel],allow=SendMessageW(lossy,BM_GETCHECK,0,0)==BST_CHECKED;
    EnableWindow(button,FALSE);SetWindowTextW(status,L"Importing... Please keep the volume connected.");
    std::thread([paths,root=utf8(dest),rate,allow](){
        unsigned success=0;std::string errors;
        for(auto &file:paths){char name[4096],err[4096];if(!shuffle_import(utf8(file).c_str(),root.c_str(),rate,allow,name,sizeof name,err,sizeof err))++success;else{errors+=err;errors+="\n";}}
        auto msg=new std::wstring(wide(std::to_string(success)+"/"+std::to_string(paths.size())+" imported.\n"+errors));
        if(!PostMessageW(window,WM_APP+1,0,(LPARAM)msg))delete msg;
    }).detach();
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(msg==WM_COMMAND&&LOWORD(w)==1){start();return 0;}
    if(msg==WM_APP+1){auto p=(std::wstring*)l;SetWindowTextW(status,p->c_str());delete p;EnableWindow(button,TRUE);return 0;}
    if(msg==WM_CLOSE&&!IsWindowEnabled(button)){MessageBoxW(h,L"Import in progress.",L"ShuffleImport",MB_OK);return 0;}
    if(msg==WM_DESTROY){PostQuitMessage(0);return 0;}
    return DefWindowProcW(h,msg,w,l);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);WNDCLASSW c{};c.hInstance=instance;c.lpfnWndProc=proc;c.lpszClassName=L"ShuffleImport";c.hCursor=LoadCursor(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);RegisterClassW(&c);
    window=CreateWindowW(c.lpszClassName,L"ShuffleImport - Native test",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,100,100,620,340,nullptr,nullptr,instance,nullptr);
    if(!window)return 1;
    CreateWindowW(L"STATIC",L"Import music to the selected volume /Music folder.",WS_CHILD|WS_VISIBLE,20,20,570,28,window,nullptr,instance,nullptr);
    mode=CreateWindowW(L"COMBOBOX",nullptr,WS_CHILD|WS_VISIBLE|CBS_DROPDOWNLIST,20,58,350,220,window,nullptr,instance,nullptr);
    for(auto s:{L"Preserve original",L"Opus 192 kbps",L"Opus 160 kbps",L"Opus 128 kbps",L"Opus 96 kbps",L"Opus 64 kbps"})SendMessageW(mode,CB_ADDSTRING,0,(LPARAM)s);
    SendMessageW(mode,CB_SETCURSEL,2,0);
    lossy=CreateWindowW(L"BUTTON",L"Allow re-encoding lossy sources (quality loss)",WS_CHILD|WS_VISIBLE|BS_AUTOCHECKBOX,20,104,560,24,window,nullptr,instance,nullptr);
    button=CreateWindowW(L"BUTTON",L"Select music and destination",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,20,142,350,40,window,(HMENU)1,instance,nullptr);
    status=CreateWindowW(L"STATIC",L"Ready. Source files are not modified.",WS_CHILD|WS_VISIBLE,20,198,570,98,window,nullptr,instance,nullptr);
    ShowWindow(window,show);MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}CoUninitialize();return 0;
}
