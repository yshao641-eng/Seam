#pragma once
#include "runner.hpp"
namespace duet::win {
constexpr UINT layoutChanged=WM_APP+0x363;
struct CandidateHost {
    virtual void prediction(DWORD revision)=0;
    virtual void choose(int index)=0;
    virtual void idle()=0;
    virtual void reposition()=0;
    virtual void toggleContext()=0;
    virtual void page(int index)=0;
};
class Candidates {
    struct Cell {RECT box{};int index;wstring text;};
    CandidateHost *host=nullptr;
    HWND hwnd=nullptr;
    HFONT regular=nullptr,small=nullptr;
    HICON icon=nullptr;
    UINT dpi=0;
    int hover=-1,selected=0,nextPage=0;
    bool tracking=false,useNearby=true,dark=false,chinese=false;
    RECT contextBox{},pageBox{};
    wstring reading,contextLabel;
    vector<Cell> items;
    void fonts(UINT value);
    int px(int value)const{return MulDiv(value,dpi?dpi:96,96);}
    void paint(HDC dc,const RECT& area);
    int hit(POINT pt)const;
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM);
public:
    Candidates()=default;
    Candidates(const Candidates&)=delete;
    ~Candidates(){destroy();}
    bool create(CandidateHost *owner,bool messagesOnly);
    void destroy();
    HWND handle()const{return hwnd;}
    void show(const RECT& caret,UINT scale,const string& raw,const Choice& answer,int index,bool context);
    void hide();
    bool visible()const{return hwnd&&IsWindowVisible(hwnd);}
    void resetTimer(bool enabled);
};
}
