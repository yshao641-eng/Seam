#include "settings.hpp"
namespace seam::win {
bool preference(const wchar_t* key,bool fallback){
    DWORD value=1,length=sizeof(value);
    const auto status=RegGetValueW(HKEY_CURRENT_USER,Preferences,key,RRF_RT_REG_DWORD,nullptr,&value,&length);
    if(status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND)return fallback;
    return status==ERROR_SUCCESS&&value!=0;
}
bool storePreference(const wchar_t* key,bool on){
    const DWORD value=on?1:0;
    return RegSetKeyValueW(HKEY_CURRENT_USER,Preferences,key,REG_DWORD,&value,sizeof(value))==ERROR_SUCCESS;
}
Names loadNames(const Dictionary& d){
    Names names;
    HKEY key=nullptr;
    if(RegOpenKeyExW(HKEY_CURRENT_USER,NamePath,0,KEY_QUERY_VALUE,&key)!=ERROR_SUCCESS)return {};
    // Only explicit user choices live in this per-user key. Never assume
    // externally supplied registry data is valid or null terminated.
    for(DWORD i=0;i<MaxSaved;i++){
        wchar_t spelling[40]{},word[8]{};
        DWORD n=40,bytes=sizeof(word),type=0;
        auto status=RegEnumValueW(key,i,spelling,&n,nullptr,&type,(BYTE*)word,&bytes);
        if(status==ERROR_NO_MORE_ITEMS)break;
        if(status!=ERROR_SUCCESS||type!=REG_SZ||bytes<sizeof(wchar_t)*3||bytes>sizeof(word)||
           bytes%sizeof(wchar_t)||n>36||word[bytes/sizeof(wchar_t)-1])continue;
        SavedName value{narrow(wstring_view(spelling,n)),wstring(word,bytes/sizeof(wchar_t)-1)};
        if(validName(d,value))names.push_back(std::move(value));
    }
    RegCloseKey(key);
    return names;
}
bool storeName(const Dictionary& d,const SavedName& name,bool remember){
    if(!validName(d,name))return false;
    auto field=widen(name.spelling);
    if(!remember){
        auto status=RegDeleteKeyValueW(HKEY_CURRENT_USER,NamePath,field.c_str());
        return status==ERROR_SUCCESS||status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND;
    }
    HKEY key=nullptr;
    if(RegCreateKeyExW(HKEY_CURRENT_USER,NamePath,0,nullptr,0,KEY_QUERY_VALUE|KEY_SET_VALUE,
                        nullptr,&key,nullptr)!=ERROR_SUCCESS)return false;
    DWORD count=0;
    bool room=RegQueryInfoKeyW(key,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,&count,
                              nullptr,nullptr,nullptr,nullptr)==ERROR_SUCCESS&&
              (count<MaxSaved||RegQueryValueExW(key,field.c_str(),nullptr,nullptr,nullptr,nullptr)==ERROR_SUCCESS);
    bool saved=room&&RegSetValueExW(key,field.c_str(),0,REG_SZ,(const BYTE*)name.text.c_str(),
                                    DWORD((name.text.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
    RegCloseKey(key);return saved;
}
}
