#include "main.cpp"
int main(){
    wstring test=L"Software\\TempClipTest-"+std::to_wstring(GetCurrentProcessId());
    HKEY h;
    DWORD d;
    LONG err=RegCreateKeyExW(HKEY_CURRENT_USER,test.c_str(),0,nullptr,REG_OPTION_VOLATILE,
                             KEY_READ|KEY_WRITE,nullptr,&h,&d);
    if(err) return err;
    RegCloseKey(h);
    if(d!=REG_CREATED_NEW_KEY) return 30;
    startupCommand=L"\"C:\\Test Folder\\TempClip.exe\" --startup";
    auto key=test.c_str();
    bool ok=!startupEnabled(key) && setStartup(true,key)==0 && startupEnabled(key)
          && setStartup(false,key)==0 && !startupEnabled(key);
    if(RegDeleteKeyW(HKEY_CURRENT_USER,key)) return 31;
    return ok?0:32;
}
