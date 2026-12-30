#pragma once
#include "tsf.hpp"
#include "writer.hpp"

namespace duet::win {
constexpr UINT predictionReady=WM_APP+0x362;
class ModelFile {
    Bytes data=nullptr;
    std::unique_ptr<Dictionary> dictionary;
public:
    ModelFile()=default;
    ModelFile(const ModelFile&)=delete;
    ~ModelFile();
    bool open(const wstring& dir);
    const Dictionary* get()const{return dictionary.get();}
};
// One worker local to this text service, no server or cross-process channel.
// Only the newest request can publish results. There is never a keystroke log.
class Runner {
    SRWLOCK lock=SRWLOCK_INIT;
    ModelFile file;
    HANDLE wake=nullptr,ready=nullptr,thread=nullptr;
    HWND destination=nullptr;
    string raw;
    History context;
    Choice answer;
    std::atomic<uint32_t> revision{0};
    DWORD completed=0;
    bool stopping=false,urgent=false,purge=false;
    static DWORD WINAPI run(void *arg);
    void loop();
public:
    Runner()=default;
    Runner(const Runner&)=delete;
    ~Runner(){stop();}
    bool start(HWND w,const wstring& dir);
    void stop();
    void reset(bool forget);
    DWORD suggest(const Writer &input);
    bool get(DWORD expected,Choice &out,DWORD waitMs=0);
    const Dictionary& dictionary()const{return *file.get();}
    bool running()const{return thread!=nullptr;}
};
}
