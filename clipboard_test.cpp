#include "main.cpp"
int main(){
    HWINSTA station=CreateWindowStationW(nullptr,0,WINSTA_ALL_ACCESS,nullptr);
    if(!station || !SetProcessWindowStation(station)) return 10;
    HDESK desk=CreateDesktopW(L"ClipTest",nullptr,nullptr,0,GENERIC_ALL,nullptr);
    if(!desk || !SetThreadDesktop(desk)) return 11;
    dpi=96;
    WNDCLASSW wc{};
    wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"ClipTestWindow";
    if(!RegisterClassW(&wc)) return 12;
    HWND owner=CreateWindowW(wc.lpszClassName,L"",WS_OVERLAPPEDWINDOW,0,0,480,640,nullptr,nullptr,wc.hInstance,nullptr);
    if(!owner || !recording) return 13;
    auto externalCopy=[&](const wchar_t* s){
        DWORD old=seen;
        mainWin=editor;
        bool ok=putText(s);
        mainWin=owner;
        seen=old;
        MSG msg;
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) DispatchMessageW(&msg);
        return ok;
    };
    wchar_t dir[MAX_PATH],file[MAX_PATH];
    if(!GetTempPathW(MAX_PATH,dir) || !GetTempFileNameW(dir,L"tcl",0,file)) return 19;
    storage::path=file;
    if(!externalCopy(L"中文\r\n第二行") || history.size()!=1 || history.front().text!=L"中文\r\n第二行") return 14;
    action(Toggle);
    if(!externalCopy(L"skip") || history.size()!=1) return 15;
    action(Toggle);
    if(!externalCopy(L"resume") || history.size()!=2) return 16;
    SendMessageW(listBox,LB_SETCURSEL,1,0);
    action(Copy);
    if(!OpenClipboard(owner)) return 17;
    HANDLE h=GetClipboardData(CF_UNICODETEXT);
    auto p=(const wchar_t*)GlobalLock(h);
    bool ok=p && history[1].text==p;
    GlobalUnlock(h); CloseClipboard();
    wstring sample=L"📋\r\n--- END ---\r\n===== TempClip v1 END =====\r\n";
    if(!externalCopy(sample.c_str())) return 20;
    auto before=history;
    history.clear();
    storage::load();
    if(storage::damaged || history.size()!=3 || history[0].text!=sample) return 21;
    for(size_t i=0;i<before.size();++i)
        if(history[i].text!=before[i].text || history[i].time!=before[i].time) return 22;
    if(storage::parse(storage::head) || history.size()!=3) return 23;
    history.clear(); changed();
    addText(L"discard"); storage::load();
    if(storage::damaged || !history.empty()) return 24;
    DeleteFileW(file);
    DestroyWindow(owner);
    return ok?0:18;
}
