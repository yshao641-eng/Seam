#pragma once
#include "runner.hpp"
namespace seam::win {
constexpr UINT layoutChanged=WM_APP+0x363;
// A positive hit is a reading. The small spelling hint is a separate view
// and never consumes navigation, digit, Space or Enter keys.
enum PanelControl:int {
    NoHit=-1,MoreHit=-3,OpenHit=-4,CloseHit=-5,EditHit=-6,
    LiteralHit=-7,ApplyHit=-8,RememberHit=-9,WordsHit=-10,ConvertHit=-11,
    BackHit=-12,NextHit=-13,EarlierHit=-14,PriorGlyph=-15,NextGlyph=-16,
    RetryHit=-17,SpaceHit=-18,PriorPart=-19,NextPart=-20,
    GlyphBase=-100,SingleBase=-350,PartBase=-600,CursorBase=-850
};
struct CandidateHost {
    virtual void prediction(DWORD revision)=0;
    virtual void choose(int index)=0;
    virtual void idle()=0;
    virtual void reposition()=0;
    virtual void selectSpan(size_t first,size_t last)=0;
    virtual void page(int index)=0;
    virtual void control(int id)=0;
};
class Candidates {
    enum Style {Label,Text,Token,Picked,Tag,Focus,Action,Main,Key,Rule,Symbol,Field,Highlight,Muted};
    struct Cell {RECT box{};int index;wstring text;Style style;int start=-1;};
    CandidateHost *host=nullptr;
    HWND hwnd=nullptr;
    HFONT regular=nullptr,small=nullptr;
    HICON icon=nullptr;
    UINT dpi=0;
    int hover=-1,nextPage=0,previousPage=0;
    int dragStart=-1,dragEnd=-1;
    bool tracking=false,dark=false,chinese=false,bubble=false;
    vector<Cell> items;
    vector<std::pair<int,int>> editStops;
    int insertion=-1;
    void fonts(UINT value);
    int px(int value)const{return MulDiv(value,dpi?dpi:96,96);}
    void paint(HDC dc,const RECT& area);
    void place(const RECT& caret,const RECT& work,int width,int height);
    void add(int left,int top,int right,int bottom,wstring label,Style style,int hit=NoHit,int start=-1){
        if(right>left&&bottom>top)items.push_back({{px(left),px(top),px(right),px(bottom)},hit,std::move(label),style,start});
    }
    int hit(POINT pt)const;
    int glyphAt(POINT pt)const;
    void endDrag();
    static LRESULT CALLBACK procedure(HWND,UINT,WPARAM,LPARAM);
public:
    Candidates()=default;
    Candidates(const Candidates&)=delete;
    ~Candidates(){destroy();}
    bool create(CandidateHost *owner,bool messagesOnly);
    void destroy();
    HWND handle()const{return hwnd;}
    void show(const RECT& caret,UINT scale,const Review&,const wstring& name,bool keepSpaces,bool search);
    void saveError(const RECT& caret,UINT scale);
    void hint(const RECT& caret,UINT scale,const string& keys,bool renew=true);
    void hide();
    bool visible()const{return hwnd&&IsWindowVisible(hwnd);}
    bool expanded()const{return visible()&&!bubble;}
    int pageIndex(bool forward)const{return forward?nextPage:previousPage;}
    int pointed()const{return hover;}
    void resetTimer(bool enabled);
};
}
