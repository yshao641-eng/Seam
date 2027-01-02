#pragma once
// Optional, test-only display of the private text store from service.cpp.
// The document here is the result returned by the DLL. The key strip only
// displays the fixed demonstration strings below. No system input is read.
#include "ui.hpp"
namespace demo {
constexpr int Width=1280,Height=720;
constexpr auto ClassName=L"Seam.Private.Typing.Test";
struct View {
    Store& doc;
    wstring sample,last,guide;
    wstring keycap;
    HICON icon=nullptr;
    HFONT title=nullptr,label=nullptr,body=nullptr,code=nullptr;
    static HFONT font(int size,int weight,const wchar_t* face){
        return CreateFontW(-size,0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
    }
    View(Store& d,HMODULE dll):doc(d){
        icon=(HICON)LoadImageW(dll,MAKEINTRESOURCEW(101),IMAGE_ICON,52,52,LR_SHARED);
        title=font(34,FW_BOLD,L"Segoe UI");
        label=font(20,FW_NORMAL,L"Microsoft YaHei UI");
        body=font(35,FW_NORMAL,L"Microsoft YaHei UI");
        code=font(25,FW_NORMAL,L"Consolas");
    }
    ~View(){for(auto f:{title,label,body,code})DeleteObject(f);}
    void draw(HDC dc){
        using namespace seam::win::ui;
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
        int w=text(title,ink,123,37,L"Seam");
        box(149+w,41,150+w,74,edge,edge);
        text(label,gray,173+w,45,L"Windows keyboard");
        box(1041,36,1221,80,light.chip,edge,42);
        box(1060,53,1071,64,light.primary,light.primary,11);
        text(label,green,1085,46,L"On device");
        box(54,113,1226,556,white,edge,28);
        const bool address=doc.scope==IS_URL;
        text(label,gray,94,140,address?L"Simulated address bar":L"Test document");
        if(!guide.empty()){
            auto old=SelectObject(dc,label);SIZE size{};
            GetTextExtentPoint32W(dc,guide.data(),(int)guide.size(),&size);
            SelectObject(dc,old);text(label,green,1182-size.cx,140,guide);
        }
        box(94,182,1186,183,edge,edge);
        int x=94,y=204;
        if(address){
            box(92,256,1188,348,RGB(247,250,247),green,44);
            auto pen=CreatePen(PS_SOLID,3,green);
            auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
            Ellipse(dc,130,286,153,309);
            MoveToEx(dc,149,305,nullptr);LineTo(dc,161,317);
            SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
            x=185;y=275;
            text(label,gray,101,445,L"Seam only uses the query you type. It leaves existing addresses private.");
        }
        size_t start=0;
        for(;;){
            auto stop=doc.text.find(L'\n',start);
            auto line=doc.text.substr(start,stop-start);
            if(!line.empty()&&line.back()==L'\r')line.pop_back();
            if(doc.highlight!=wstring::npos&&doc.highlight>=start&&doc.cursor<=start+line.size()){
                auto previous=SelectObject(dc,body);SIZE a{},b{};
                GetTextExtentPoint32W(dc,line.data(),int(doc.highlight-start),&a);
                GetTextExtentPoint32W(dc,line.data(),int(doc.cursor-start),&b);
                SelectObject(dc,previous);
                box(x+a.cx,y,x+b.cx,y+46,light.chip,light.chip);
            }
            int width=text(body,ink,x,y,line);
            if(stop==wstring::npos){
                doc.left=x+2+width;doc.top=y+3;doc.lineHeight=41;
                box(doc.left,doc.top,doc.left+3,doc.top+doc.lineHeight,green,green);break;
            }
            start=stop+1;y+=55;
        }
        text(label,gray,62,604,L"Typed keys");
        box(211,578,1226,664,RGB(226,237,229),edge,17);
        text(code,ink,240,606,sample);
        if(!keycap.empty()){
            box(1095,597,1199,645,white,edge,12);
            auto old=SelectObject(dc,label);SIZE size{};
            GetTextExtentPoint32W(dc,keycap.data(),(int)keycap.size(),&size);
            SelectObject(dc,old);text(label,green,1147-size.cx/2,607,keycap);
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
        auto left=v->doc.left,top=v->doc.top;
        v->draw(buf);
        BitBlt(dc,0,0,Width,Height,buf,0,0,SRCCOPY);
        SelectObject(buf,old);DeleteObject(image);DeleteDC(buf);
        EndPaint(h,&ps);
        if(v->doc.layout&&(left!=v->doc.left||top!=v->doc.top))
            v->doc.layout->OnLayoutChange(&v->doc,1,&v->doc);
        return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
void run(ProcessorEx* processor,HMODULE dll){
    Manager m;Store doc(nullptr);
    View view(doc,dll);
    WNDCLASSW cls{};cls.hInstance=GetModuleHandleW(nullptr);cls.lpfnWndProc=procedure;cls.lpszClassName=ClassName;
    CHECK(RegisterClassW(&cls));
    auto win=CreateWindowExW(WS_EX_TOOLWINDOW,ClassName,L"Seam test document",WS_POPUP,
        0,0,Width,Height,nullptr,nullptr,cls.hInstance,&view);
    CHECK(win);doc.window=win;
    ShowWindow(win,SW_SHOW);SetForegroundWindow(win);SetFocus(win);
    SetTimer(win,1,25,nullptr);
    YES(processor->ActivateEx(&m,21,0));CHECK(m.sink&&m.doc&&m.focus);
    auto redraw=[&](){InvalidateRect(win,nullptr,FALSE);UpdateWindow(win);};
    auto explain=[&](const wchar_t* message,int duration){
        view.guide=message;redraw();pump(duration);
    };
    auto demonstrateKey=[&](DWORD vk,const wchar_t* label){
        view.keycap=label;redraw();
        if(vk==VK_CONTROL){
            pressControl(m,doc);pump(85);CHECK(releaseControl(m,doc));
        }else if(vk==VK_SHIFT){
            pressShift(m,doc);pump(85);CHECK(releaseShift(m,doc));
        }else CHECK(key(m,doc,vk));
        redraw();pump(530);view.keycap.clear();redraw();
    };
    auto click=[&](int x,int y){
        auto h=popup();CHECK(h&&IsWindowVisible(h));
        SendMessageW(h,WM_MOUSEMOVE,0,MAKELPARAM(x,y));pump(180);
        SendMessageW(h,WM_LBUTTONUP,0,MAKELPARAM(x,y));
        CHECK(GetFocus()==win);pump(90);
    };
    auto reset=[&](InputScope scope){
        m.focus->OnKillThreadFocus();CHECK(!doc.composition);
        // Each scene models a new field. Reads of the selected Chinese
        // phrase must not count as reads of the following address bar.
        doc.scope=scope;doc.text.clear();doc.cursor=0;doc.reads=0;doc.longest=0;
        doc.highlight=wstring::npos;view.sample.clear();
        m.focus->OnSetThreadFocus();
    };
    view.guide=L"Type Pinyin  ·  输入拼音";
    redraw();pump(60);
    std::cout<<"READY\n"<<std::flush;
    pump(1050);
    for(char c:string("xi'anshiwodeguxiang")){
        view.sample+=c;type(m,doc,string(1,c));redraw();pump(79);
    }
    for(int i=0;i<300&&doc.text!=L"西安是我的故乡";i++)pump(6);
    CHECK(doc.text==L"西安是我的故乡"&&hintVisible());
    explain(L"Tap Shift to confirm  ·  轻按 Shift 确认",1070);
    demonstrateKey(VK_SHIFT,L"Shift");
    CHECK(!doc.composition&&!IsWindowVisible(popup())&&doc.text==L"西安是我的故乡");
    explain(L"The hint closes, with no extra space  ·  收起提示，不加空格",1150);
    reset(IS_DEFAULT);
    explain(L"One spelling, two languages  ·  同一串字母，两种读法",610);
    for(char c:string("shade")){view.sample+=c;type(m,doc,string(1,c));redraw();pump(140);}
    explain(L"Keep shade in English or tap Ctrl  ·  轻按 Ctrl 查看中文",1150);
    CHECK(doc.text==L"shade");
    demonstrateKey(VK_CONTROL,L"Ctrl");shown();
    explain(L"Highlight 啥的  ·  选中“啥的”",520);
    demonstrateKey(VK_DOWN,L"↓");
    explain(L"Press Space to choose  ·  空格选中",900);
    demonstrateKey(VK_SPACE,L"Space");
    CHECK(doc.text==L"啥的"&&!doc.composition);
    pump(720);reset(IS_DEFAULT);
    doc.text=L"二零零零年龄是零分";doc.select(0,doc.text.size());
    explain(L"Select existing text and tap Ctrl  ·  选中原文，轻按 Ctrl",1150);
    demonstrateKey(VK_CONTROL,L"Ctrl");shown();
    explain(L"Drag across 龄是  ·  拖选中间两个字",910);
    auto window=popup();
    SendMessageW(window,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(215,58));pump(200);
    SendMessageW(window,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(254,58));pump(660);
    SendMessageW(window,WM_LBUTTONUP,0,MAKELPARAM(254,58));shown();
    std::cout<<"DRAG\n"<<std::flush;
    explain(L"Press Space for 零时  ·  空格选“零时”",1300);
    demonstrateKey(VK_SPACE,L"Space");shown();
    explain(L"Tap Shift to apply  ·  轻按 Shift 写回原文",950);
    demonstrateKey(VK_SHIFT,L"Shift");
    CHECK(doc.text==L"二零零零年零时零分"&&!doc.composition&&doc.reads>0);
    explain(L"Only those two characters changed  ·  只改了中间两个字",1350);
    std::cout<<"TAPS_DONE\n"<<std::flush;
    reset(IS_DEFAULT);
    explain(L"Change a word without retyping the sentence",800);
    const string phrase="shuimulaoshifayu";
    for(char c:phrase){view.sample+=c;type(m,doc,string(1,c));redraw();pump(93);}
    for(int i=0;i<300&&doc.text!=L"水母老是发育";i++)pump(6);
    CHECK(doc.text==L"水母老是发育"&&hintVisible());redraw();
    explain(L"Tap Ctrl once to change a word",1050);
    demonstrateKey(VK_CONTROL,L"Ctrl");shown();
    explain(L"Press → to select the first word",770);
    demonstrateKey(VK_RIGHT,L"→");shown();
    auto replaceWord=[&](const wchar_t* label,const wchar_t* expected){
        CHECK(m.list);
        BSTR v=nullptr;YES(m.list->GetString(1,&v));CHECK(wstring(v)==expected);SysFreeString(v);
        explain(label,540);
        demonstrateKey(VK_SPACE,L"Space");shown();
        CHECK(doc.text==L"水母老是发育");
    };
    replaceWord(L"Press Space to choose 水木",L"水木");
    replaceWord(L"Press Space for 老师",L"老师");
    std::cout<<"PARTS\n"<<std::flush;
    replaceWord(L"Press Space for 法语",L"法语");
    explain(L"Check the phrase before applying it",950);
    RECT panel{};CHECK(GetClientRect(popup(),&panel));click(270,panel.bottom-27);
    std::cout<<"REMEMBER\n"<<std::flush;
    explain(L"Optional  ·  Remember 水木老师法语 on this PC",1470);
    explain(L"Tap Ctrl again to apply the draft",950);
    demonstrateKey(VK_CONTROL,L"Ctrl");
    CHECK(doc.text==L"水木老师法语"&&!doc.composition);
    explain(L"The corrected phrase is in your document",980);
    reset(IS_DEFAULT);
    explain(L"Type the same Pinyin again",430);
    for(char c:phrase){view.sample+=c;type(m,doc,string(1,c));redraw();pump(69);}
    for(int i=0;i<300&&doc.text!=L"水木老师法语";i++)pump(6);
    CHECK(doc.text==L"水木老师法语"&&!m.list);
    explain(L"The saved phrase appears automatically",1330);
    std::cout<<"WORDS_DONE\n"<<std::flush;
    reset(IS_URL);
    explain(L"Type a search in Pinyin",650);
    for(auto c:string("nihao")){
        view.sample+=c;type(m,doc,string(1,c));redraw();pump(120);
    }
    for(int i=0;i<300&&doc.text!=L"你好";i++)pump(6);
    CHECK(doc.text==L"你好"&&!doc.reads);
    std::cout<<"QUERY\n"<<std::flush;
    redraw();pump(1000);
    view.guide=L"Keep typing a web address to restore the letters";
    redraw();pump(750);
    for(auto c:string(".com")){
        view.sample+=c;type(m,doc,string(1,c));redraw();pump(160);
    }
    CHECK(doc.text==L"nihao.com"&&!doc.reads&&!m.list);
    std::cout<<"ADDRESS\n"<<std::flush;
    redraw();pump(1220);
    reset(IS_DEFAULT);
    view.guide=L"Type directly in the document";
    redraw();pump(530);
    // Use an invented reference name. The ordinary reading appears first.
    view.sample=L"wodepengyoujiaoqingfeng.";
    auto keys=narrow(view.sample);view.sample.clear();
    for(auto c:keys){
        view.sample+=c;type(m,doc,string(1,c));redraw();pump(view.sample==L"wodepengyou"?300:85);
    }
    CHECK(doc.text==L"我的朋友叫清风。");pump(470);
    auto glyph=[&](wchar_t ch){
        CHECK(m.list);
        UINT n=0;YES(m.list->GetCount(&n));
        for(UINT i=0;i<n;i++){
            BSTR v=nullptr;YES(m.list->GetString(i,&v));bool match=wstring(v)==wstring(1,ch);SysFreeString(v);
            if(!match)continue;
            YES(m.list->SetSelection(i));
            SendMessageW(popup(),WM_MOUSELEAVE,0,0);
            if(ch==L'峰'){std::cout<<"GRID\n"<<std::flush;pump(430);}
            pump(460);CHECK(key(m,doc,VK_RETURN));return;
        }
        CHECK(false);
    };
    explain(L"Tap Ctrl or click Edit to fix a name",1100);
    demonstrateKey(VK_CONTROL,L"Ctrl");shown();pump(540);
    explain(L"Choose By character for finer changes",910);
    RECT words{};CHECK(GetClientRect(popup(),&words));
    click(words.right-65,59);shown();pump(600);
    click(29+35*5,59);shown();explain(L"Choose 青 for qing",760);glyph(L'青');
    explain(L"Choose 峰 for feng",1080);glyph(L'峰');
    explain(L"Remember just the name on this PC",620);
    RECT r{};GetClientRect(popup(),&r);click(272,r.bottom-27);pump(900);
    click(r.right-52,r.bottom-27);redraw();
    CHECK(doc.text==L"我的朋友叫青峰。"&&!doc.composition);
    explain(L"The surrounding text stays in place",1030);
    doc.text+=L"\r\n";doc.cursor=doc.text.size();redraw();
    const std::pair<string,wstring> lines[]={
        {"wojintianyoumeeting",L"我今天有 meeting。"},
        {"nihao woaini",L"你好 我爱你。"},
        {"i dont think she like coffee",L"I don't think she likes coffee."},
        {"wozaixueyingyukouyu",L"我在学英语口语。"},
        {"liyuyaozenmefanyi?",L"俚语要怎么翻译？"}
    };
    const wchar_t* tips[]={
        L"Switch languages without a space",
        L"Use Space when you want a gap",
        L"Correct a contraction and verb agreement",
        L"Start a new topic",
        L"Use the previous line to interpret liyu"
    };
    // Record only the fixed test sequence. The production DLL contains
    // no timing collection or keystroke log. A queued Space includes the
    // time until the mock host dispatches the deferred edit.
    std::vector<double> letters,boundaries;
    double firstKey=-1;
    size_t row=0;
    for(auto& [input,gold]:lines){
        size_t first=doc.text.size();
        view.keycap.clear();view.sample.clear();view.guide=tips[row];
        for(char c:input){
            view.sample+=c;
            auto start=Clock::now();
            type(m,doc,string(1,c));
            double duration=elapsed(start);
            if(firstKey<0)firstKey=duration;
            else (c>='a'&&c<='z'?letters:boundaries).push_back(duration);
            redraw();
            CHECK(!m.list&&(!IsWindowVisible(popup())||hintVisible()));
            auto& s=view.sample;
            bool pause=s==L"wojintian"||s==L"nihao "||s==L"liyu"||s==L"i dont"||s==L"wozai";
            pump(pause?490:(c==' '?100:72));
        }
        pump(620);view.keycap=L"Enter";
        CHECK(!key(m,doc,VK_RETURN));
        redraw();
        std::cout<<bytes(doc.text.substr(first))<<"\n";
        CHECK(doc.text.substr(first)==gold&&!doc.composition&&!m.list);
        pump(620);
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
