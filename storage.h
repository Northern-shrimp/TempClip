#pragma once
#include <charconv>
#include <string_view>

namespace storage {
using std::string;
using std::string_view;
constexpr string_view head="\xEF\xBB\xBF===== TempClip v1 BEGIN =====\r\n";
constexpr string_view tail="===== TempClip v1 END =====\r\n";
constexpr string_view start="--- BEGIN ";
constexpr string_view stop="\r\n--- END ---\r\n";
wstring path;
bool damaged=false, failed=false;

bool parse(string_view data){
    std::vector<Entry> entries;
    auto take=[&](string_view part){
        if(data.substr(0,part.size())!=part) return false;
        data.remove_prefix(part.size());
        return true;
    };
    if(!take(head)) return false;
    while(data!=tail){
        if(entries.size()>=capacity || !take(start) || data.size()<6) return false;
        auto t=data.substr(0,5);
        if(t[2]!=':' || t[0]<'0' || t[0]>'2' || t[1]<'0' || t[1]>'9' ||
           t.substr(0,2)>"23" || t[3]<'0' || t[3]>'5' || t[4]<'0' || t[4]>'9') return false;
        data.remove_prefix(5);
        if(!take(" ")) return false;
        size_t n=0;
        auto result=std::from_chars(data.data(),data.data()+data.size(),n);
        if(result.ec!=std::errc{} || !n || n>limit*3) return false;
        data.remove_prefix(result.ptr-data.data());
        if(!take(" bytes ---\r\n") || n>data.size()) return false;
        int len=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(n),nullptr,0);
        if(len<=0 || size_t(len)>limit) return false;
        wstring value(len,0);
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(n),value.data(),len)
           || value.find(L'\0')!=wstring::npos) return false;
        entries.push_back({std::move(value),wstring(t.begin(),t.end())});
        data.remove_prefix(n);
        if(!take(stop)) return false;
    }
    history.swap(entries);
    return true;
}

bool save(){
    string data(head);
    for(auto& e:history){
        if(e.text.empty() || e.text.size()>limit) return false;
        string bytes(e.text.size()*3,0);
        int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,e.text.data(),int(e.text.size()),
                                 bytes.data(),int(bytes.size()),nullptr,nullptr);
        if(!n) return false;
        data+=start;
        data.append(e.time.begin(),e.time.end());
        data+=" "+std::to_string(n)+" bytes ---\r\n";
        data.append(bytes.data(),n);
        data+=stop;
    }
    data+=tail;
    wstring temp=path+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE file=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return false;
    DWORD written=0;
    bool ok=WriteFile(file,data.data(),DWORD(data.size()),&written,nullptr) && written==data.size();
    CloseHandle(file);
    if(ok && MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temp.c_str());
    return false;
}

void load(){
    HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(file==INVALID_HANDLE_VALUE){
        if(GetLastError()==ERROR_FILE_NOT_FOUND) failed=!save();
        else damaged=true;
        return;
    }
    LARGE_INTEGER size{};
    damaged=true;
    if(GetFileSizeEx(file,&size) && size.QuadPart>0 && size_t(size.QuadPart)<=capacity*(3*limit+128)+128){
        string data(size_t(size.QuadPart),0);
        DWORD count=0;
        if(ReadFile(file,data.data(),DWORD(data.size()),&count,nullptr) && count==data.size())
            damaged=!parse(data);
    }
    CloseHandle(file);
}
}

