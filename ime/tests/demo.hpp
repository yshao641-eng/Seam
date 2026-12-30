#pragma once
// Optional, test-only display of the private text store from service.cpp.
// The document here is the result returned by the DLL. The key strip only
// displays the fixed demonstration strings below. No system input is read.
#include "ui.hpp"
namespace demo {
constexpr int Width=1280,Height=720;
constexpr auto ClassName=L"Duet.Private.Typing.Test";
struct View {
    Store& doc;
    wstring sample,last;
    bool enter=false;
    HICON icon=nullptr;
    HFONT title=nullptr,label=nullptr,body=nullptr,code=nullptr;
    static HFONT font(int size,int weight,const wchar_t* face){
        return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
    }
    View(Store& d,HMODULE dll):doc(d){
        icon=(HICON)LoadImageW(dll,MAKEINTRESOURCEW(101),IMAGE_ICON,52,52,LR_SHARED);
        title=font(34,FW_BOLD,L"Segoe UI");
        label=font(21,FW_NORMAL,L"Segoe UI");
        body=font(35,FW_NORMAL,L"Microsoft YaHei UI");
        code=font(25,FW_NORMAL,L"Consolas");
    }
    ~View(){for(auto f:{title,label,body,code})DeleteObject(f);}
    void draw(HDC dc){
        using namespace duet::win::ui;
        auto box=[&](int l,int t,int r,int b,COLORREF fill,COLORREF border,int round=0){
            auto brush=CreateSolidBrush(fill);auto pen=CreatePen(PS_SOLID,1,border);
            auto oldB=SelectObject(dc,brush),oldP=SelectObject(dc,pen);
            RoundRect(dc,l,t,r,b,round,round);
            SelectObject(dc,oldB);SelectObject(dc,oldP);
            DeleteObject(brush);DeleteObject(pen);
        };
        auto text=[&](HFONT font,COLORREF color,int x,int y,const wstring& s){
            auto old=SelectObject(dc,font);
            SetTextColor(dc,color);TextOutW(dc,x,y,s.data(),(int)s.size());
            SIZE size{};GetTextExtentPoint32W(dc,s.data(),(int)s.size(),&size);
            SelectObject(dc,old);return size.cx;
        };
        SetBkMode(dc,TRANSPARENT);
        const COLORREF ink=RGB(26,49,41),gray=RGB(74,96,89),white=RGB(255,255,255);
        const COLORREF edge=RGB(201,218,206),green=RGB(25,100,66);
        box(-1,-1,Width+1,Height+1,RGB(243,247,242),light.paper);
        DrawIconEx(dc,55,31,icon,52,52,0,nullptr,DI_NORMAL);
        int w=text(title,ink,123,37,L"Duet");
        box(149+w,41,150+w,74,edge,edge);
        text(label,gray,173+w,45,L"Windows keyboard demo");
        box(1041,36,1221,80,light.chip,edge,42);
        box(1060,53,1071,64,light.primary,light.primary,11);
        text(label,green,1085,46,L"On device");
        box(54,113,1226,556,white,edge,28);
        text(label,gray,94,140,L"Test document");
        box(94,182,1186,183,edge,edge);
        int y=204;
        size_t start=0;
        for(;;){
            auto stop=doc.text.find(L'\n',start);
            auto line=doc.text.substr(start,stop-start);
            if(!line.empty()&&line.back()==L'\r')line.pop_back();
            int width=text(body,ink,94,y,line);
            if(stop==wstring::npos){
                box(96+width,y+3,99+width,y+44,green,green);break;
            }
            start=stop+1;y+=55;
        }
        text(label,gray,62,604,L"Typed keys");
        box(211,578,1226,664,RGB(226,237,229),edge,17);
        text(code,ink,240,606,sample);
        if(enter){
            box(1095,597,1199,645,white,edge,12);
            text(label,green,1119,607,L"Enter");
        }
    }
};
LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_NCCREATE){
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
    }
    auto *v=reinterpret_cast<View*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(v&&msg==WM_TIMER&&v->last!=v->doc.text){
        v->last=v->doc.text;InvalidateRect(h,nullptr,FALSE);return 0;
    }
    if(v&&msg==WM_PAINT){
        PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);
        auto buf=CreateCompatibleDC(dc);auto image=CreateCompatibleBitmap(dc,Width,Height);
        auto old=SelectObject(buf,image);
        v->draw(buf);
        BitBlt(dc,0,0,Width,Height,buf,0,0,SRCCOPY);
        SelectObject(buf,old);DeleteObject(image);DeleteDC(buf);
        EndPaint(h,&ps);return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
void run(ProcessorEx* processor,HMODULE dll){
    Manager m;Store doc(nullptr);
    View view(doc,dll);
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=procedure;cls.lpszClassName=ClassName;
    CHECK(RegisterClassW(&cls));
    auto win=CreateWindowExW(WS_EX_TOOLWINDOW,ClassName,L"Duet test document",WS_POPUP,
        0,0,Width,Height,nullptr,nullptr,cls.hInstance,&view);
    CHECK(win);doc.window=win;
    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(win);
    SetTimer(win,1,25,nullptr);
    YES(processor->ActivateEx(&m,21,0));CHECK(m.sink&&m.doc&&m.focus);
    auto redraw=[&](){InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);};
    redraw();pump(60);
    std::cout<<"READY\n"<<std::flush;
    pump(1200);
    const std::pair<string,wstring> lines[]={
        {"hello,how are you",L"Hello, how are you?"},
        {"i dont think she like coffee",L"I don't think she likes coffee."},
        {"dahaixianfanxiaochitang",L"大海掀翻小池塘。"},
        {"jinnianwozaofanchideshi egg zhongwuchudeshi rice",L"今年我早饭吃的是 egg 中午吃的是 rice。"},
        {"wozaixueyingyukouyu",L"我在学英语口语。"},
        {"liyuyaozenmefanyi?",L"俚语要怎么翻译？"}
    };
    // Record only the fixed test sequence. The production DLL contains
    // no timing collection or keystroke log. A queued Space includes the
    // time until the mock host dispatches the deferred edit.
    std::vector<double> letters,boundaries;
    double firstKey=-1;
    size_t row=0;
    for(auto& [input,gold]:lines){
        size_t first=doc.text.size();
        view.enter=false;view.sample.clear();
        for(char c:input){
            view.sample+=c;
            auto start=Clock::now();
            type(m,doc,string(1,c));
            double duration=elapsed(start);
            if(firstKey<0)firstKey=duration;
            else (c>='a'&&c<='z'?letters:boundaries).push_back(duration);
            redraw();
            CHECK(!m.list&&!IsWindowVisible(popup()));
            auto& s=view.sample;
            bool pause=s==L"dahai"||s==L"dahaixianfan"||s==L"liyu"||s==L"i dont"||
               s==L"wozai"||s==L"jinnianwo"||s==L"jinnianwozaofanchideshi egg zhongwu";
            pump(pause?370:(c==' '?92:63));
        }
        pump(490);view.enter=true;
        CHECK(!key(m,doc,VK_RETURN));
        redraw();
        std::cout<<bytes(doc.text.substr(first))<<"\n";
        CHECK(doc.text.substr(first)==gold&&!doc.composition&&!m.list);
        pump(450);
        if(++row<sizeof(lines)/sizeof(lines[0])){
            doc.text+=L"\r\n";doc.cursor=doc.text.size();redraw();
        }
    }
    auto report=[](const char *name,std::vector<double>& samples){
        if(samples.empty())return;
        std::sort(samples.begin(),samples.end());
        const auto n=samples.size();
        std::cout<<name<<" ms, n="<<n<<" median="<<samples[n/2]
                 <<" p95="<<samples[(95*n+99)/100-1]<<" max="<<samples.back()<<"\n";
    };
    std::cout<<"First key (ms) "<<firstKey<<"\n";
    report("Letters",letters);report("Spaces and punctuation",boundaries);
    std::cout<<"COMPLETE\n"<<std::flush;
    pump(2300);
    YES(processor->Deactivate());
    KillTimer(win,1);DestroyWindow(win);UnregisterClassW(ClassName,cls.hInstance);
}
}
