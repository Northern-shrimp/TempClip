#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <commctrl.h>
#include <algorithm>
#include <string>
#include <vector>
#include <cstring>

using std::wstring;
constexpr size_t limit = 256 * 1024;
constexpr int capacity = 30;
struct Entry { wstring text, time; };
std::vector<Entry> history;
#include "storage.h"
HWND mainWin, editor, listBox, toggle, saveBtn, copyBtn, deleteBtn, clearBtn, statusBar;
HWND emptyHint;
HFONT normal, titleFont, smallFont;
int dpi;
bool recording=true, hotkey=false;
DWORD seen;
int retries;
constexpr COLORREF ink=RGB(28,40,59), muted=RGB(86,103,125), accent=RGB(0,112,104),
 bg=RGB(245,247,250), white=RGB(255,255,255), line=RGB(214,222,230), mint=RGB(223,244,239);
HBRUSH canvas;
enum { Toggle=101, Save, Copy, DeleteItemId, Clear, List, EditId };
int px(int x){ return MulDiv(x,dpi,96); }
HFONT font(int size,int weight){
    return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
}
void fill(HDC dc,RECT r,COLORREF color){
    SetDCBrushColor(dc,color);
    FillRect(dc,&r,(HBRUSH)GetStockObject(DC_BRUSH));
}
void label(HDC dc,RECT r,const wstring& s,HFONT f,COLORREF color,UINT align=DT_LEFT){
    auto prev=SelectObject(dc,f);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,color);
    DrawTextW(dc,s.c_str(),int(s.size()),&r,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    SelectObject(dc,prev);
}
void message(const wchar_t* s){
    SetWindowTextW(statusBar,s);
    SetTimer(mainWin,2,2600,nullptr);
}
void resetStatus(){
    SetWindowTextW(statusBar,storage::damaged ? L"无法读取历史，已保留原文件，本次仅在内存记录" :
        storage::failed ? L"保存失败，请检查 TempClip.txt 写入权限" :
        hotkey ? L"明文保存到 TempClip.txt    ·    Ctrl + Alt + V 唤出" : L"明文保存到 TempClip.txt    ·    快捷键被占用");
}
bool addText(const wstring& s){
    if(s.empty() || s.size()>limit) return false;
    SYSTEMTIME t; GetLocalTime(&t);
    wchar_t stamp[12];
    swprintf(stamp,12,L"%02d:%02d",t.wHour,t.wMinute);
    auto it=std::find_if(history.begin(),history.end(),[&](const Entry& e){return e.text==s;});
    if(it!=history.end()) history.erase(it);
    history.insert(history.begin(),Entry{s,stamp});
    if(history.size()>capacity) history.pop_back();
    return true;
}
int selected(){return int(SendMessageW(listBox,LB_GETCURSEL,0,0));}
void refresh(int index=0){
    SendMessageW(listBox,WM_SETREDRAW,FALSE,0);
    SendMessageW(listBox,LB_RESETCONTENT,0,0);
    for(size_t i=0;i<history.size();++i) SendMessageW(listBox,LB_ADDSTRING,0,i);
    bool any=!history.empty();
    if(any) SendMessageW(listBox,LB_SETCURSEL,std::min(index,int(history.size())-1),0);
    SendMessageW(listBox,WM_SETREDRAW,TRUE,0);
    ShowWindow(listBox,any?SW_SHOWNA:SW_HIDE);
    ShowWindow(emptyHint,any?SW_HIDE:SW_SHOWNA);
    EnableWindow(copyBtn,any);
    EnableWindow(deleteBtn,any);
    EnableWindow(clearBtn,any);
    InvalidateRect(listBox,nullptr,TRUE);
    InvalidateRect(mainWin,nullptr,FALSE);
}
void changed(int index=0){
    refresh(index);
    if(storage::path.empty() || storage::damaged) return;
    storage::failed=!storage::save();
    resetStatus();
}
void capture(){
    KillTimer(mainWin,1);
    DWORD seq=GetClipboardSequenceNumber();
    if(!recording || seq==seen || GetClipboardOwner()==mainWin) return;
    if(!IsClipboardFormatAvailable(CF_UNICODETEXT)) return;
    if(!OpenClipboard(mainWin)){
        if(++retries<=6) SetTimer(mainWin,1,60,nullptr);
        return;
    }
    seen=seq;
    wstring value;
    bool huge=false;
    if(!IsClipboardFormatAvailable(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"))){
        HANDLE pref=GetClipboardData(RegisterClipboardFormatW(L"CanIncludeInClipboardHistory"));
        bool allowed=!pref;
        if(pref && GlobalSize(pref)>=sizeof(DWORD)){
            if(auto p=(DWORD*)GlobalLock(pref)){
                allowed=*p!=0;
                GlobalUnlock(pref);
            }
        }
        if(allowed){
            HANDLE h=GetClipboardData(CF_UNICODETEXT);
            if(h){
                size_t count=GlobalSize(h)/sizeof(wchar_t);
                if(auto p=(const wchar_t*)GlobalLock(h)){
                    size_t n=wcsnlen(p,std::min(count,limit+1));
                    huge=n>limit;
                    if(!huge && n<count) value.assign(p,n);
                    GlobalUnlock(h);
                }
            }
        }
    }
    CloseClipboard();
    if(huge) message(L"文本过长，已跳过");
    if(addText(value)) changed();
}
bool putText(const wstring& s){
    size_t bytes=(s.size()+1)*sizeof(wchar_t);
    HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!h) return false;
    void* p=GlobalLock(h);
    if(!p){GlobalFree(h);return false;}
    memcpy(p,s.c_str(),bytes);
    GlobalUnlock(h);
    bool ok=false;
    if(OpenClipboard(mainWin)){
        ok=EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,h);
        CloseClipboard();
        seen=GetClipboardSequenceNumber();
    }
    if(!ok) GlobalFree(h);
    return ok;
}
void action(int id){
    int i=selected();
    if(id==Toggle){
        recording=!recording;
        seen=GetClipboardSequenceNumber();
        SetWindowTextW(toggle,recording?L"暂停记录":L"恢复记录");
        InvalidateRect(toggle,nullptr,TRUE);
        InvalidateRect(mainWin,nullptr,FALSE);
    }else if(id==Save){
        int n=GetWindowTextLengthW(editor);
        wstring s(n+1,0);
        s.resize(GetWindowTextW(editor,s.data(),n+1));
        if(addText(s)){
            changed();
            SetWindowTextW(editor,L"");
            if(!storage::failed && !storage::damaged) message(L"已暂存，系统剪贴板保持不变");
        }else message(L"请输入文本");
        SetFocus(editor);
    }else if(id==Clear && !history.empty()){
        if(MessageBoxW(mainWin,storage::damaged ? L"清空内存中的记录？原文件将保留。" : L"清空所有暂存记录和文件中的历史？系统剪贴板内容会保留。",L"临时剪贴板",
            MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)==IDYES){
            history.clear(); changed();
            if(!storage::failed && !storage::damaged) message(L"已清空暂存记录");
        }
    }else if(i>=0 && i<int(history.size())){
        if(id==Copy) message(putText(history[i].text)?L"已复制，可用 Ctrl + V 粘贴":L"复制失败，请重试");
        if(id==DeleteItemId){ history.erase(history.begin()+i); changed(i); SetFocus(listBox); }
    }
}
HWND control(const wchar_t* cls,const wchar_t* s,int id,DWORD style){
    HWND h=CreateWindowExW(0,cls,s,WS_CHILD|WS_VISIBLE|style,0,0,1,1,mainWin,
        (HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(h,WM_SETFONT,(WPARAM)normal,FALSE);
    return h;
}
void layout(int w,int h){
    int x=px(20),right=w-x;
    MoveWindow(toggle,right-px(100),px(20),px(100),px(34),TRUE);
    MoveWindow(editor,x+px(10),px(88),w-2*x-px(126),px(56),TRUE);
    MoveWindow(saveBtn,right-px(100),px(76),px(100),px(80),TRUE);
    MoveWindow(listBox,x,px(206),w-2*x,h-px(310),TRUE);
    MoveWindow(emptyHint,x,px(206),w-2*x,h-px(310),TRUE);
    MoveWindow(copyBtn,x,h-px(90),w-2*x-px(180),px(40),TRUE);
    MoveWindow(deleteBtn,right-px(170),h-px(90),px(80),px(40),TRUE);
    MoveWindow(clearBtn,right-px(80),h-px(90),px(80),px(40),TRUE);
    MoveWindow(statusBar,x,h-px(43),w-2*x,px(36),TRUE);
}
void paint(HWND hwnd){
    PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps);
    RECT r; GetClientRect(hwnd,&r); fill(dc,r,bg);
    int x=px(20),right=r.right-x;
    label(dc,{x,px(12),right,px(60)},L"临时剪贴板",titleFont,ink);
    label(dc,{px(160),px(16),right-px(100),px(60)},recording?L"●  记录中":L"●  已暂停",smallFont,recording?accent:muted);
    fill(dc,{x,px(76),right-px(110),px(156)},line);
    fill(dc,{x+1,px(76)+1,right-px(110)-1,px(156)-1},white);
    label(dc,{x,px(164),right,px(203)},L"暂存记录   "+std::to_wstring(history.size())+L" / 30",normal,ink);
    label(dc,{x,px(164),right,px(203)},L"双击复制",smallFont,muted,DT_RIGHT);
    EndPaint(hwnd,&ps);
}
void draw(const DRAWITEMSTRUCT& d){
    RECT r=d.rcItem;
    auto dc=d.hDC;
    if(d.CtlID==List){
        if(d.itemID>=history.size()) return;
        auto& e=history[d.itemID];
        bool sel=d.itemState&ODS_SELECTED;
        fill(dc,r,sel?mint:white);
        if(sel) fill(dc,{r.left,r.top,r.left+px(3),r.bottom},accent);
        fill(dc,{r.left,r.bottom-1,r.right,r.bottom},bg);
        wstring s=e.text.substr(0,300);
        for(auto& c:s) if(c<32) c=L' ';
        if(e.text.size()>300) s+=L"…";
        label(dc,{r.left+px(14),r.top,r.right-px(70),r.bottom},s,normal,ink);
        label(dc,{r.right-px(62),r.top,r.right-px(12),r.bottom},e.time,smallFont,muted,DT_RIGHT);
    }else{
        wchar_t s[64]; GetWindowTextW(d.hwndItem,s,64);
        bool primary=d.CtlID==Save || d.CtlID==Copy, disabled=d.itemState&ODS_DISABLED;
        fill(dc,r,line); InflateRect(&r,-1,-1);
        fill(dc,r,disabled?bg:(d.itemState&ODS_SELECTED)?RGB(173,212,206):primary?accent:white);
        label(dc,r,s,normal,disabled?muted:primary?white:d.CtlID==Clear?RGB(171,55,55):ink,DT_CENTER);
        if(d.itemState&ODS_FOCUS){InflateRect(&r,-3,-3);DrawFocusRect(dc,&r);}
    }
}
constexpr UINT TrayEvent=WM_APP+1, OpenWindow=WM_APP+2;
constexpr UINT TrayOpen=501, TrayExit=502, TrayStartup=503;
constexpr auto runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto runName=L"TempClip";
wstring startupCommand;
bool startupEnabled(const wchar_t* key=runKey){
    wchar_t value[32768]{};
    DWORD bytes=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,key,runName,RRF_RT_REG_SZ,nullptr,value,&bytes)==ERROR_SUCCESS
        && !startupCommand.empty() && startupCommand==value;
}
LONG setStartup(bool enabled,const wchar_t* key=runKey){
    if(!enabled) return RegDeleteKeyValueW(HKEY_CURRENT_USER,key,runName);
    if(startupCommand.empty() || startupCommand.size()>=260) return ERROR_FILENAME_EXCED_RANGE;
    return RegSetKeyValueW(HKEY_CURRENT_USER,key,runName,REG_SZ,startupCommand.c_str(),
                           DWORD((startupCommand.size()+1)*sizeof(wchar_t)));
}
constexpr UINT_PTR TrayRetry=3;
int trayAttempts=0;
UINT taskbarCreated;
NOTIFYICONDATAW tray{};
bool inTray=false;

bool addTray(HWND hwnd){
    tray.cbSize=sizeof(tray);
    tray.hWnd=hwnd;
    tray.uID=1;
    tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=TrayEvent;
    tray.hIcon=(HICON)GetClassLongPtrW(hwnd,GCLP_HICONSM);
    lstrcpynW(tray.szTip,L"临时剪贴板 · 双击打开，右键退出",128);
    inTray=Shell_NotifyIconW(NIM_ADD,&tray)!=FALSE;
    if(inTray) KillTimer(hwnd,TrayRetry);
    return inTray;
}
void showMain(HWND hwnd){
    ShowWindow(hwnd,IsIconic(hwnd)?SW_RESTORE:SW_SHOW);
    SetForegroundWindow(hwnd);
    SetFocus(history.empty()?editor:listBox);
}
void trayMenu(HWND hwnd){
    POINT pos{};
    GetCursorPos(&pos);
    HMENU menu=CreatePopupMenu();
    if(!menu){showMain(hwnd);return;}
    AppendMenuW(menu,MF_STRING,TrayOpen,L"打开临时剪贴板");
    SetMenuDefaultItem(menu,TrayOpen,FALSE);
    AppendMenuW(menu,MF_STRING|(startupEnabled()?MF_CHECKED:MF_UNCHECKED),TrayStartup,L"开机自启动");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_STRING,TrayExit,L"退出");
    SetForegroundWindow(hwnd);
    UINT cmd=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,
                            pos.x,pos.y,0,hwnd,nullptr);
    DestroyMenu(menu);
    PostMessageW(hwnd,WM_NULL,0,0);
    if(cmd) PostMessageW(hwnd,WM_COMMAND,cmd,0);
}
LRESULT CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l){
    if(taskbarCreated && m==taskbarCreated){
        if(!addTray(hwnd) && !IsWindowVisible(hwnd)) showMain(hwnd);
        return 0;
    }
    switch(m){
    case WM_CREATE:{
        mainWin=hwnd;
        normal=font(15,400); titleFont=font(24,700); smallFont=font(13,400);
        canvas=CreateSolidBrush(bg);
        auto button=[](const wchar_t* s,int id){return control(L"BUTTON",s,id,BS_OWNERDRAW|WS_TABSTOP);};
        toggle=button(L"暂停记录",Toggle);
        editor=control(L"EDIT",L"",EditId,WS_TABSTOP|ES_MULTILINE|ES_WANTRETURN|ES_AUTOVSCROLL|WS_VSCROLL);
        SendMessageW(editor,EM_SETLIMITTEXT,limit,0);
        saveBtn=button(L"暂存",Save);
        listBox=control(L"LISTBOX",L"",List,WS_TABSTOP|WS_VSCROLL|LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_NOINTEGRALHEIGHT);
        SendMessageW(listBox,LB_SETITEMHEIGHT,0,px(48));
        emptyHint=control(L"STATIC",L"复制文本，或在上方输入后点击「暂存」",0,SS_CENTER|SS_CENTERIMAGE);
        copyBtn=button(L"复制选中项",Copy); deleteBtn=button(L"删除",DeleteItemId); clearBtn=button(L"清空",Clear);
        statusBar=control(L"STATIC",L"",0,SS_CENTERIMAGE);
        SendMessageW(statusBar,WM_SETFONT,(WPARAM)smallFont,FALSE);
        hotkey=RegisterHotKey(hwnd,1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'V');
        seen=GetClipboardSequenceNumber();
        resetStatus(); refresh();
        if(!AddClipboardFormatListener(hwnd)){
            recording=false; EnableWindow(toggle,FALSE); SetWindowTextW(toggle,L"监听失败");
        }
        return 0;
    }
    case WM_SIZE: if(w!=SIZE_MINIMIZED) layout(LOWORD(l),HIWORD(l)); return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize={px(420),px(450)};return 0;
    case WM_PAINT: paint(hwnd);return 0;
    case WM_CTLCOLORSTATIC: SetBkColor((HDC)w,bg);SetTextColor((HDC)w,muted);return (LRESULT)canvas;
    case WM_DRAWITEM: draw(*(DRAWITEMSTRUCT*)l);return TRUE;
    case WM_MEASUREITEM: ((MEASUREITEMSTRUCT*)l)->itemHeight=px(48);return TRUE;
    case WM_COMMAND:
        if(w==TrayStartup){
            LONG error=setStartup(!startupEnabled());
            if(error!=ERROR_SUCCESS){
                wchar_t reason[512]{};
                FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
                               nullptr,error,0,reason,512,nullptr);
                MessageBoxW(hwnd,(wstring(L"更改开机自启动失败。\n")+reason).c_str(),L"临时剪贴板",MB_ICONWARNING);
            }
            return 0;
        }
        if(w==TrayExit){DestroyWindow(hwnd);return 0;}
        if(w==TrayOpen){showMain(hwnd);return 0;}
        if(LOWORD(w)==List && HIWORD(w)==LBN_DBLCLK) action(Copy);
        else if(LOWORD(w)==EditId && HIWORD(w)==EN_MAXTEXT) message(L"已达到输入上限，部分内容未插入");
        else if(HIWORD(w)==BN_CLICKED) action(LOWORD(w));
        return 0;
    case WM_CLIPBOARDUPDATE: retries=0;capture();return 0;
    case WM_TIMER:
        if(w==TrayRetry){
            if(!inTray && !addTray(hwnd) && ++trayAttempts>=15){
                KillTimer(hwnd,TrayRetry);
                showMain(hwnd);
            }
        }else if(w==1) capture();
        else { KillTimer(hwnd,2); resetStatus(); }
        return 0;
    case WM_CLOSE:
        if(inTray || addTray(hwnd)) ShowWindow(hwnd,SW_HIDE);
        else if(MessageBoxW(hwnd,L"无法添加系统托盘图标，要退出程序吗？",L"临时剪贴板",
                    MB_YESNO|MB_ICONWARNING)==IDYES) DestroyWindow(hwnd);
        return 0;
    case TrayEvent:
        if(w==tray.uID){
            if(l==WM_LBUTTONDBLCLK) showMain(hwnd);
            else if(l==WM_RBUTTONUP) trayMenu(hwnd);
        }
        return 0;
    case OpenWindow:
    case WM_HOTKEY: showMain(hwnd);return 0;
    case WM_DESTROY:
        if(inTray){Shell_NotifyIconW(NIM_DELETE,&tray);inTray=false;}
        RemoveClipboardFormatListener(hwnd);
        if(hotkey) UnregisterHotKey(hwnd,1);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(hwnd,m,w,l);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int show){
    SetProcessDPIAware();
    dpi=GetDpiForSystem();
    WNDCLASSEXW wc{};
    wc.cbSize=sizeof(wc);
    wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"TempClipWindow";
    wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    auto icon=[instance](int metric){
        int size=GetSystemMetrics(metric);
        return (HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,size,size,LR_SHARED);
    };
    wc.hIcon=icon(SM_CXICON);
    wc.hIconSm=icon(SM_CXSMICON);
    wc.style=CS_HREDRAW|CS_VREDRAW;
    if(!RegisterClassExW(&wc)) return 1;
    bool trayTest=wcscmp(args,L"--tray-test")==0;
    bool startup=wcscmp(args,L"--startup")==0;
    if(!trayTest && wcscmp(args,L"--test")!=0){
        if(HWND existing=FindWindowW(wc.lpszClassName,L"临时剪贴板")){
            if(startup) return 0;
            DWORD pid=0;
            GetWindowThreadProcessId(existing,&pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(existing,OpenWindow,0,0);
            return 0;
        }
        wchar_t exe[32768];
        DWORD len=GetModuleFileNameW(nullptr,exe,32768);
        if(!len || len>=32768) return 7;
        wstring dir(exe,len);
        startupCommand=L"\""+dir+L"\" --startup";
        storage::path=dir.substr(0,dir.find_last_of(L'\\')+1)+L"TempClip.txt";
        storage::load();
    }
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"临时剪贴板",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,px(480),px(630),nullptr,nullptr,instance,nullptr);
    if(!hwnd || !listBox || !editor) return 2;
    if(wcscmp(args,L"--test")==0){
        if(!GetClassLongPtrW(hwnd,GCLP_HICON) || !GetClassLongPtrW(hwnd,GCLP_HICONSM)) return 8;
        if(addText(L"") || addText(wstring(limit+1,L'a'))) return 3;
        for(int i=0;i<35;i++) addText(std::to_wstring(i));
        addText(L"10"); refresh();
        if(history.size()!=30 || history.front().text!=L"10" || history.back().text!=L"5" || selected()!=0) return 4;
        SetWindowTextW(editor,L"中文\r\n测试");action(Save);
        if(history.front().text!=L"中文\r\n测试" || GetWindowTextLengthW(editor)) return 5;
        action(DeleteItemId);
        if(history.size()!=29 || history.front().text!=L"10") return 6;
        DestroyWindow(hwnd);
        return 0;
    }
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    addTray(hwnd);
    if(startup || trayTest){
        ShowWindow(hwnd,SW_HIDE);
        if(!inTray && !SetTimer(hwnd,TrayRetry,1000,nullptr)) showMain(hwnd);
    }else{
        ShowWindow(hwnd,show);
        SetFocus(editor);
    }
    if(trayTest){
        if(!inTray || IsWindowVisible(hwnd)) return 9;
        ShowWindow(hwnd,SW_SHOWNOACTIVATE);
        if(!IsWindowVisible(hwnd)) return 14;
        SendMessageW(hwnd,WM_CLOSE,0,0);
        if(!IsWindow(hwnd) || IsWindowVisible(hwnd) || !inTray) return 15;
        SendMessageW(hwnd,TrayEvent,1,WM_LBUTTONDBLCLK);
        if(!IsWindowVisible(hwnd)) return 10;
        SendMessageW(hwnd,WM_CLOSE,0,0);
        if(!IsWindow(hwnd) || IsWindowVisible(hwnd) || !inTray) return 11;
        SendMessageW(hwnd,WM_HOTKEY,1,0);
        if(!IsWindowVisible(hwnd)) return 12;
        SendMessageW(hwnd,WM_CLOSE,0,0);
        SendMessageW(hwnd,WM_COMMAND,TrayExit,0);
        return IsWindow(hwnd) || inTray ? 13 : 0;
    }
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        bool ctrl=GetKeyState(VK_CONTROL)<0;
        if(msg.message==WM_KEYDOWN){
            if(msg.hwnd==editor && ctrl && msg.wParam=='A'){SendMessageW(editor,EM_SETSEL,0,-1);continue;}
            if(msg.hwnd==editor && ctrl && msg.wParam==VK_RETURN){action(Save);continue;}
            if(msg.hwnd==listBox){
                if(msg.wParam==VK_RETURN || (ctrl && msg.wParam=='C')){action(Copy);continue;}
                if(msg.wParam==VK_DELETE){action(DeleteItemId);continue;}
            }
        }
        if(!IsDialogMessageW(hwnd,&msg)){TranslateMessage(&msg); DispatchMessageW(&msg);}
    }
    DeleteObject(normal);DeleteObject(titleFont);DeleteObject(smallFont);DeleteObject(canvas);
    return 0;
}
