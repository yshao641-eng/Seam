#include "runner.hpp"
#include <bcrypt.h>
namespace duet::win {
namespace {
bool verify(Bytes p){
    if(!p||std::memcmp(p,"Duet TSF\x04\0",10))return false;
    BCRYPT_ALG_HANDLE algorithm=nullptr;
    BCRYPT_HASH_HANDLE hash=nullptr;
    BYTE digest[32]={};
    bool ok=BCryptOpenAlgorithmProvider(&algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0&&
            BCryptCreateHash(algorithm,&hash,nullptr,0,nullptr,0,0)>=0&&
            BCryptHashData(hash,const_cast<BYTE*>(p),pack::size,0)>=0&&
            BCryptFinishHash(hash,digest,sizeof(digest),0)>=0&&
            !std::memcmp(digest,pack::digest,sizeof(digest));
    if(hash)BCryptDestroyHash(hash);
    if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);
    return ok;
}
}
bool ModelFile::open(const wstring& dir){
    if(dictionary)return true;
    if(dir.empty())return false;
    const auto path=dir+L"Duet.dat";
    HANDLE f=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
        nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    LARGE_INTEGER length{};
    HANDLE mapping=nullptr;
    if(GetFileSizeEx(f,&length)&&length.QuadPart==pack::size)
        mapping=CreateFileMappingW(f,nullptr,PAGE_READONLY,0,0,nullptr);
    CloseHandle(f);
    if(!mapping)return false;
    data=(Bytes)MapViewOfFile(mapping,FILE_MAP_READ,0,0,pack::size);
    CloseHandle(mapping);
    if(!verify(data)){if(data)UnmapViewOfFile(data);data=nullptr;return false;}
    dictionary.reset(new(std::nothrow) Dictionary(data));
    return dictionary!=nullptr;
}
ModelFile::~ModelFile(){dictionary.reset();if(data)UnmapViewOfFile(data);}
bool Runner::start(HWND w,const wstring& dir){
    if(thread)return true;
    if(!file.open(dir))return false;
    destination=w;stopping=false;
    wake=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(wake&&ready)thread=CreateThread(nullptr,0,run,this,0,nullptr);
    if(!thread){stop();return false;}
    return true;
}
void Runner::stop(){
    if(thread){
        AcquireSRWLockExclusive(&lock);stopping=true;++revision;
        ReleaseSRWLockExclusive(&lock);
        SetEvent(wake);
        WaitForSingleObject(thread,INFINITE);
        CloseHandle(thread);thread=nullptr;
    }
    if(wake)CloseHandle(wake);
    if(ready)CloseHandle(ready);
    wake=ready=nullptr;destination=nullptr;
    raw.clear();context=History{};answer=Choice{};completed=0;
}
DWORD Runner::suggest(const Writer &keys){
    AcquireSRWLockExclusive(&lock);
    raw=keys.input();context=keys.left();urgent=false;
    const auto n=++revision;
    ResetEvent(ready);
    ReleaseSRWLockExclusive(&lock);
    SetEvent(wake);
    return n;
}
void Runner::reset(bool forget){
    if(!thread)return;
    AcquireSRWLockExclusive(&lock);
    revision++;raw.clear();context=History{};answer=Choice{};completed=0;urgent=false;
    purge=purge||forget;
    ResetEvent(ready);
    ReleaseSRWLockExclusive(&lock);
    SetEvent(wake);
}
bool Runner::get(DWORD expected,Choice &out,DWORD waitMs){
    if(!thread||!expected)return false;
    AcquireSRWLockExclusive(&lock);
    if(expected!=revision){ReleaseSRWLockExclusive(&lock);return false;}
    const bool done=completed==expected;
    if(done)out=answer;
    else if(waitMs)urgent=true;
    ReleaseSRWLockExclusive(&lock);
    if(done||!waitMs)return done;
    SetEvent(wake);
    // The worker never waits for the UI thread. The caller may defer
    // acceptance to the normal completion message after this short wait.
    if(WaitForSingleObject(ready,waitMs)!=WAIT_OBJECT_0)return false;
    return get(expected,out);
}
DWORD WINAPI Runner::run(void *arg) {static_cast<Runner*>(arg)->loop();return 0;}
void Runner::loop(){
    auto model=std::make_unique<Engine>(*file.get());
    for(;;){
        if(WaitForSingleObject(wake,30000)==WAIT_TIMEOUT){
            model->clear();continue;
        }
        AcquireSRWLockExclusive(&lock);
        if(stopping){ReleaseSRWLockExclusive(&lock);break;}
        bool reset=std::exchange(purge,false),quick=urgent;
        DWORD seq=revision;
        string keys=raw;
        auto contextCopy=context;
        bool done=completed==seq;
        ReleaseSRWLockExclusive(&lock);
        if(reset)model->clear();
        if(done||keys.empty())continue;
        // Show the inline reading after a brief pause. A boundary key
        // promotes its outstanding request immediately.
        if(!quick&&WaitForSingleObject(wake,135)==WAIT_OBJECT_0){
            SetEvent(wake);continue;
        }
        model->watch(revision,seq);
        Choice result=model->suggest(keys,contextCopy);
        if(seq==revision)correctSpelling(*file.get(),contextCopy,keys,result);
        AcquireSRWLockExclusive(&lock);
        if(!stopping&&seq==revision){
            completed=seq;answer=std::move(result);
            SetEvent(ready);
            if(destination)PostMessageW(destination,predictionReady,seq,0);
        }
        ReleaseSRWLockExclusive(&lock);
    }
}
}
