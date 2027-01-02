#include "candidates.hpp"
#include "ui.hpp"
#include <windowsx.h>
namespace seam::win {
namespace {
constexpr wchar_t ClassName[]=L"Seam.Keyboard.Candidates.c42dc7aa";
constexpr int IdleTimer=8;
constexpr int HintTimer=9;
constexpr int LayoutTimer=10;
bool darkTheme(){
    DWORD value=1,size=sizeof(value);
    return RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                        L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&value,&size)==ERROR_SUCCESS&&!value;
}
// Downsample the Phosphor alpha masks to the current monitor's DPI. Blending
// into the known fill color keeps the small glyphs crisp without a webview.
void glyph(HDC dc,int left,int top,int n,const Byte* mask,COLORREF ink,COLORREF paper){
    if(n<1||n>128)return;
    vector<DWORD> pixels(n*n);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++){
        int alpha=0;
        for(int j=0;j<3;j++)for(int i=0;i<3;i++){
            int u=((6*x+2*i+1)*48)/(6*n);
            int v=((6*y+2*j+1)*48)/(6*n);
            alpha+=mask[v*48+u];
        }
        auto blend=[&](unsigned a,unsigned b){return (a*alpha+b*(9*255-alpha))/(9*255);};
        pixels[y*n+x]=(blend(GetRValue(ink),GetRValue(paper))<<16)|
            (blend(GetGValue(ink),GetGValue(paper))<<8)|blend(GetBValue(ink),GetBValue(paper));
    }
    BITMAPINFO image{};
    image.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    image.bmiHeader.biWidth=n;image.bmiHeader.biHeight=-n;
    image.bmiHeader.biPlanes=1;image.bmiHeader.biBitCount=32;
    SetDIBitsToDevice(dc,left,top,n,n,0,0,0,n,pixels.data(),&image,DIB_RGB_COLORS);
}
int textWidth(HDC dc,const wstring& text){
    SIZE size{};GetTextExtentPoint32W(dc,text.data(),(int)text.size(),&size);return size.cx;
}
void text(HDC dc,RECT r,const wstring& value,COLORREF color,UINT align=DT_LEFT){
    SetTextColor(dc,color);
    DrawTextW(dc,value.data(),(int)value.size(),&r,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
}
void roundBox(HDC dc,RECT r,COLORREF fill,COLORREF border,int radius){
    HBRUSH brush=CreateSolidBrush(fill);
    HPEN pen=CreatePen(PS_SOLID,1,border);
    auto b=SelectObject(dc,brush),p=SelectObject(dc,pen);
    RoundRect(dc,r.left,r.top,r.right,r.bottom,radius,radius);
    SelectObject(dc,b);SelectObject(dc,p);
    DeleteObject(brush);DeleteObject(pen);
}
// Draw into a local bitmap so a nested paint from SetWindowPos does
// not invalidate the frame we are about to display.
struct Frame {
    HDC dc=nullptr;
    HBITMAP image=nullptr;
    HGDIOBJ previous=nullptr;
    void* pixels=nullptr;
    Frame(HDC reference,int w,int h){
        if(!reference||w<=0||h<=0)return;
        dc=CreateCompatibleDC(reference);
        BITMAPINFO info{};
        info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
        info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;
        if(dc)image=CreateDIBSection(reference,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(image)previous=SelectObject(dc,image);
    }
    Frame(const Frame&)=delete;
    Frame& operator=(const Frame&)=delete;
    explicit operator bool()const{return previous&&previous!=HGDI_ERROR;}
    ~Frame(){
        if(*this)SelectObject(dc,previous);
        if(image)DeleteObject(image);
        if(dc)DeleteDC(dc);
    }
};
// Publish the pixels and geometry in one operation. Resizing a visible
// window first can briefly expose an unpainted rectangle over the editor.
// Keep a normal GDI path for hosts without layered-window support.
bool upload(HWND window,const Frame& frame,int width,int height,POINT* position){
    const auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    if(!(style&WS_EX_LAYERED))return false;
    if(frame&&frame.pixels){
        // GDI clears the high byte while drawing text and backgrounds.
        // The rounded region clips the corners. Everything inside is opaque.
        GdiFlush();
        auto data=static_cast<DWORD*>(frame.pixels);
        for(size_t i=0;i<size_t(width)*height;++i)data[i]|=0xff000000u;
        POINT source{};
        SIZE size{width,height};
        BLENDFUNCTION blend{AC_SRC_OVER,0,255,AC_SRC_ALPHA};
        if(UpdateLayeredWindow(window,nullptr,position,&size,frame.dc,&source,0,&blend,ULW_ALPHA))
            return true;
    }
    SetWindowLongPtrW(window,GWL_EXSTYLE,style&~LONG_PTR(WS_EX_LAYERED));
    return false;
}
}
bool Candidates::create(CandidateHost *owner,bool messagesOnly){
    if(hwnd)return true;
    host=owner;
    chinese=PRIMARYLANGID(GetUserDefaultUILanguage())==LANG_CHINESE;
    WNDCLASSEXW cls={};
    cls.cbSize=sizeof(cls);cls.style=CS_DROPSHADOW;
    cls.hInstance=module;cls.lpfnWndProc=procedure;cls.lpszClassName=ClassName;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
    if(!RegisterClassExW(&cls)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    constexpr DWORD styles=WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST;
    if(messagesOnly)
        hwnd=CreateWindowExW(0,ClassName,L"",0,0,0,1,1,HWND_MESSAGE,nullptr,module,this);
    else{
        hwnd=CreateWindowExW(styles|WS_EX_LAYERED,ClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,module,this);
        if(!hwnd)hwnd=CreateWindowExW(styles,ClassName,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,module,this);
    }
    return !!hwnd;
}
void Candidates::destroy(){
    if(hwnd){
        DestroyWindow(hwnd);hwnd=nullptr;
        UnregisterClassW(ClassName,module);
    }
    if(regular)DeleteObject(regular);
    if(small)DeleteObject(small);
    regular=small=nullptr;dpi=0;host=nullptr;items.clear();
}
void Candidates::fonts(UINT v){
    if(v==dpi&&regular&&small)return;
    dpi=v?v:96;
    if(regular)DeleteObject(regular);
    if(small)DeleteObject(small);
    auto font=[&](int height,int weight,const wchar_t *face){
        return CreateFontW(-px(height),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,face);
    };
    regular=font(19,FW_MEDIUM,L"Microsoft YaHei UI");
    small=font(14,FW_MEDIUM,L"Microsoft YaHei UI");
    icon=(HICON)LoadImageW(module,MAKEINTRESOURCEW(101),IMAGE_ICON,px(19),px(19),LR_SHARED);
}
void Candidates::resetTimer(bool enable){
    if(!hwnd)return;
    if(enable)SetTimer(hwnd,IdleTimer,30000,nullptr);
    else KillTimer(hwnd,IdleTimer);
}
void Candidates::hide(){
    endDrag();
    if(hwnd){
        if(bubble)KillTimer(hwnd,HintTimer);
        if(IsWindowVisible(hwnd))ShowWindow(hwnd,SW_HIDE);
    }
    items.clear();editStops.clear();insertion=-1;bubble=false;hover=NoHit;
}
void Candidates::place(const RECT& caret,const RECT& work,int width,int height){
    const int w=px(width),h=px(height),gap=px(6);
    if(w+2*gap>work.right-work.left||h+2*gap>work.bottom-work.top){hide();return;}
    const int x=std::clamp(int(caret.left)-px(9),int(work.left)+gap,int(work.right)-w-gap);
    int y=caret.bottom+gap;
    if(y+h+gap>work.bottom)y=caret.top-h-gap;
    y=std::max(y,int(work.top)+gap);
    RECT old{};GetWindowRect(hwnd,&old);
    const bool resize=old.right-old.left!=w||old.bottom-old.top!=h||!visible();
    // Render the hint as well as the review panel before showing it.
    // Hint updates are already coalesced by the layout timer.
    HDC reference=GetDC(hwnd);
    Frame frame(reference,w,h);
    if(reference)ReleaseDC(hwnd,reference);
    if(frame)paint(frame.dc,RECT{0,0,w,h});
    if(resize){
        HRGN border=CreateRoundRectRgn(0,0,w+1,h+1,px(19),px(19));
        if(border&&!SetWindowRgn(hwnd,border,FALSE))DeleteObject(border);
    }
    POINT position{x,y};
    if(upload(hwnd,frame,w,h,&position)){
        if(!visible())ShowWindow(hwnd,SW_SHOWNOACTIVATE);
        ValidateRect(hwnd,nullptr);
        return;
    }
    if(resize||x!=old.left||y!=old.top)
        SetWindowPos(hwnd,HWND_TOPMOST,x,y,w,h,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
    if(frame){
        auto dc=GetDC(hwnd);
        bool copied=dc&&BitBlt(dc,0,0,w,h,frame.dc,0,0,SRCCOPY);
        if(dc)ReleaseDC(hwnd,dc);
        if(copied){ValidateRect(hwnd,nullptr);return;}
    }
    InvalidateRect(hwnd,nullptr,FALSE);
    UpdateWindow(hwnd);
}
void Candidates::hint(const RECT& caret,UINT scale,const string& keys,bool renew){
    if(!hwnd||keys.empty()||(!renew&&(!visible()||!bubble)))return;
    fonts(scale);
    MONITORINFO m{sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromRect(&caret,MONITOR_DEFAULTTONEAREST),&m)){hide();return;}
    // A fixed footprint keeps the hint still as the phrase gets longer.
    // The full spelling stays available in review.
    const int width=std::min(226,MulDiv(m.rcWork.right-m.rcWork.left,96,dpi)-14);
    if(width<130){hide();return;}
    if(!bubble||!visible())dark=darkTheme();
    items.clear();bubble=true;hover=NoHit;
    HDC dc=GetDC(hwnd);
    if(!dc){hide();return;}
    auto font=SelectObject(dc,small);
    auto reading=widen(keys);
    // One measurement gives all prefix widths. Keep the keys nearest the
    // caret without re-measuring every suffix of a long run on each letter.
    SIZE size{};
    vector<int> advances(reading.size());
    int count=0;
    const wchar_t* edit=chinese?L"修改 · Ctrl":L"Edit · Ctrl";
    int button=MulDiv(textWidth(dc,edit),96,dpi)+20;
    if(width<54+button+42){
        edit=chinese?L"修改":L"Edit";
        button=MulDiv(textWidth(dc,edit),96,dpi)+20;
    }
    int chrome=54+button;
    int room=px(std::max(1,width-chrome));
    if(GetTextExtentExPointW(dc,reading.data(),(int)reading.size(),32767,&count,advances.data(),&size)
       &&count==(int)reading.size()&&size.cx>room){
        int trim=size.cx+textWidth(dc,L"…")-room;
        auto stop=std::lower_bound(advances.begin(),advances.end(),trim);
        size_t cut=std::min(reading.size()-1,size_t(stop-advances.begin()+1));
        reading=L"…"+reading.substr(cut);
    }
    SelectObject(dc,font);ReleaseDC(hwnd,dc);
    add(35,2,width-14-button,32,reading,Text,OpenHit);
    add(width-9-button,5,width-9,29,edit,Key,OpenHit);
    if(renew)SetTimer(hwnd,HintTimer,2600,nullptr);
    place(caret,m.rcWork,width,34);
}
void Candidates::saveError(const RECT& caret,UINT scale){
    if(!hwnd)return;
    fonts(scale);
    MONITORINFO m{sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromRect(&caret,MONITOR_DEFAULTTONEAREST),&m))return;
    dark=darkTheme();items.clear();bubble=true;hover=NoHit;
    add(36,2,320,32,chinese?L"已修改文字，未能保存词条":L"Text applied. Couldn’t update saved names.",Text);
    SetTimer(hwnd,HintTimer,4800,nullptr);
    place(caret,m.rcWork,330,34);
}
void Candidates::show(const RECT& caret,UINT scale,const Review& review,const wstring& name,bool keepSpaces,bool search){
    if(!hwnd||!review.active()){hide();return;}
    fonts(scale);
    MONITORINFO m{sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromRect(&caret,MONITOR_DEFAULTTONEAREST),&m)){hide();return;}
    int maximum=MulDiv(m.rcWork.right-m.rcWork.left,96,dpi)-14;
    if(maximum<342){hide();return;}
    const bool edit=review.mode==Review::Mode::Edit;
    const bool chars=review.mode==Review::Mode::Characters;
    const bool range=review.mode==Review::Mode::Range;
    const bool part=review.mode==Review::Mode::Parts;
    const bool pending=review.hasPendingEdit();
    KillTimer(hwnd,HintTimer);
    endDrag();dark=darkTheme();bubble=false;items.clear();editStops.clear();insertion=-1;hover=NoHit;
    int width=std::min(maximum,500);
    HDC dc=GetDC(hwnd);if(!dc){hide();return;}
    auto old=SelectObject(dc,small);
    auto measure=[&](const wstring& s){return MulDiv(textWidth(dc,s),96,dpi);};
    auto local=[&](const wchar_t* en,const wchar_t* zh){return wstring(chinese?zh:en);};
    auto raw=widen(review.span.keys);
    if(review.fromSelection)raw=local(L"Reading   ",L"读音   ")+raw;
    int right=width-42;
    add(right+4,8,width-8,35,L"×",Symbol,CloseHit);
    if(!review.fromSelection&&!search&&review.mode==Review::Mode::Words&&width>=414){
        add(right-117,7,right,36,keepSpaces?local(L"Keep spaces",L"保留空格"):local(L"Join Pinyin",L"拼音连写"),
            Action,SpaceHit);
        right-=126;
    }
    int y=10;
    if(edit){
        auto title=local(L"Edit spelling",L"修改拼写");
        if(review.returnMode!=Review::Mode::Words)
            title+=L"   ·   "+review.draft.substr(review.focus,review.extent);
        add(38,7,right,36,title,Text);
        y=43;
        // The panel never takes focus from the host. Hit-test the same
        // measured glyphs that were drawn, including when scrolled or on
        // a high-DPI monitor. Long spellings follow the insertion point.
        wstring source=widen(review.buffer);
        size_t first=0,last=source.size();
        while(first<last&&measure(source.substr(first,last-first))>width-80){
            if(review.cursor-first>last-review.cursor)++first;
            else --last;
        }
        auto field=(first?L"…":L"")+source.substr(first,last-first);
        for(size_t pos=first;pos<=last;pos++){
            int stop=px(22)+textWidth(dc,field.substr(0,pos-first+(first?1:0)));
            editStops.emplace_back(stop,(int)pos);
            if(pos==review.cursor&&!review.selectAll)insertion=stop;
        }
        if(last<source.size())field+=L"…";
        add(13,y,width-13,y+38,field,review.selectAll?Highlight:Field,CursorBase);
        y+=52;
    }else{
        // Wrap the complete spelling instead of truncating long input.
        while(!raw.empty()){
            auto end=raw.size();
            while(end>1&&measure(raw.substr(0,end))>right-42)--end;
            if(raw.size()>end&&raw.size()-end<6&&end>10)end=raw.size()/2;
            if(end<raw.size()&&end>8){
                auto word=raw.rfind(L' ',end-1);
                if(word!=wstring::npos&&word>=end-7)end=word+1;
            }
            add(38,y-2,right,y+21,raw.substr(0,end),Text,EditHit);
            raw.erase(0,end);y+=20;
            right=width-12;
        }
        y+=12;
        if(review.wordRow()){
            // Show the draft once. Unknown characters stay individually
            // editable and Latin runs keep their positions in the preview.
            struct Tile {wstring text;int hit,width,start;};
            vector<Tile> tiles;
            size_t group=0,active=0;
            int total=0;
            const auto& draft=review.draft;
            for(size_t i=0;i<draft.size();){
                size_t length=1;
                int hit=SingleBase-int(i),w=34;
                if(i==review.focus)active=tiles.size();
                if(group<review.parts.size()&&review.parts[group].start==i){
                    length=review.parts[group].length;
                    hit=PartBase-int(group++);w=28+20*int(length);
                }else if(!han(draft[i])){
                    while(i+length<draft.size()&&!han(draft[i+length]))++length;
                    hit=NoHit;w=std::min(110,6+measure(draft.substr(i,length)));
                }
                tiles.push_back({draft.substr(i,length),hit,w,hit==NoHit?-1:int(i)});
                total+=w+5;i+=length;
            }
            int x=13,edge=width-127;
            bool overflow=total-5>edge-x;
            size_t first=0;
            if(overflow){
                x+=28;edge-=28;
                int occupied=0;
                for(size_t i=0;i<=active;i++){
                    occupied+=tiles[i].width+5;
                    while(occupied-5>edge-x&&first<i)occupied-=tiles[first++].width+5;
                }
                add(12,y+1,38,y+34,L"‹",Symbol,PriorPart);
                add(edge+3,y+1,edge+29,y+34,L"›",Symbol,NextPart);
            }
            for(size_t i=first;i<tiles.size()&&x+tiles[i].width<=edge;i++){
                const auto& tile=tiles[i];
                add(x,y,x+tile.width,y+35,tile.text,(part||chars)&&i==active?Focus:tile.hit==NoHit?Text:Tag,tile.hit,tile.start);
                x+=tile.width+5;
            }
            size_t firstHan=review.focus;
            if(firstHan>=draft.size()||!han(draft[firstHan]))
                firstHan=std::find_if(draft.begin(),draft.end(),han)-draft.begin();
            add(width-117,y+2,width-13,y+33,local(L"By character",L"按单字"),Action,GlyphBase-int(firstHan));
            y+=43;
        }else if(review.hasCharacters()){
            auto& draft=review.draft;
            const bool toggle=review.hasWordRow();
            int size=(int)draft.size(),limit=(width-(toggle?131:26))/35;
            const bool overflow=size>limit;
            if(overflow)limit=std::max(3,limit-2);
            int start=std::clamp(int(review.focus+review.extent/2)-limit/2,0,std::max(0,size-limit));
            int x=13;
            if(overflow){add(x,y+2,x+26,y+34,L"‹",Symbol,PriorGlyph);x+=30;}
            for(int i=start;i<std::min(start+limit,size);i++){
                bool on=(chars||range)&&size_t(i)>=review.focus&&size_t(i)<review.focus+review.extent;
                add(x,y,x+32,y+35,wstring(1,draft[i]),on?Focus:han(draft[i])?Tag:Label,
                    han(draft[i])?GlyphBase-i:NoHit,han(draft[i])?i:-1);x+=35;
            }
            if(overflow){add(x,y+2,x+26,y+34,L"›",Symbol,NextGlyph);x+=29;}
            if(toggle)add(width-117,y+2,width-13,y+33,local(L"By word",L"按词"),Action,NextPart);
            else if(!chars&&!range&&width-x>170)
                add(x+8,y,width-14,y+36,local(L"Click or drag to edit",L"点击或拖选要改的字"),Muted);
            y+=43;
        }
        auto count=review.count();
        int selection=std::clamp(review.selection,0,std::max(0,count-1));
        if(chars||part||range){
            auto what=widen(review.sound);
            if(width>=430)what=review.menu.text+L"   ·   "+what;
            int edge=chars?width-133:width-13;
            add(15,y,edge-111,y+26,what,Text);
            add(edge-106,y,edge,y+26,local(L"Full text",L"整句候选"),Action,WordsHit);
        }
        if(chars){
            bool multi=std::any_of(review.menu.options.begin(),review.menu.options.end(),[](const auto& v){return v.size()>1;});
            int cols=std::clamp((width-26)/(multi?58:38),5,12),stride=3*cols;
            int first=selection/stride*stride;
            previousPage=first?first-stride:((count-1)/stride)*stride;
            nextPage=first+stride>=count?0:first+stride;
            add(width-129,y,width-93,y+25,L"‹",Symbol,EarlierHit);
            add(width-90,y,width-55,y+25,std::to_wstring(first/stride+1)+L"/"+std::to_wstring((count+stride-1)/stride),Label);
            add(width-51,y,width-13,y+25,L"›",Symbol,MoreHit);
            y+=30;
            const int cell=(width-22)/cols;
            for(int i=first;i<std::min(count,first+stride);i++){
                int x=13+cell*((i-first)%cols),top=y+35*((i-first)/cols);
                add(x,top,x+cell-4,top+32,review.value(i),selection==i?Picked:Token,i);
            }
            y+=35*std::min(3,(count-first+cols-1)/cols)+5;
        }else{
            if(part||range)y+=30;
            SelectObject(dc,regular);
            const int maxChip=width-73;
            vector<int> starts{0},widths;
            int position=13;
            for(int i=0;i<count;i++){
                auto value=review.value(i);
                // Keep a full-width target per Han character even if a
                // fallback font reports a narrow missing-glyph advance.
                int minimum=19*int(std::count_if(value.begin(),value.end(),han));
                int w=std::clamp(std::max(measure(value),minimum)+27,47,maxChip);
                widths.push_back(w);
                if(position+w>width-51&&position>13){starts.push_back(i);position=13;}
                position+=w+4;
            }
            auto page=std::upper_bound(starts.begin(),starts.end(),selection)-starts.begin()-1;
            nextPage=starts[(page+1)%starts.size()];
            previousPage=starts[(page+starts.size()-1)%starts.size()];
            position=13;
            for(int i=starts[page];i<(nextPage?nextPage:count);i++){
                auto name=review.value(i);
                int w=widths[i];
                add(position,y,position+w,y+37,name,selection==i?Picked:Token,i);
                position+=w+4;
            }
            if(starts.size()>1)add(width-45,y,width-13,y+37,L"›",Symbol,MoreHit);
            y+=47;
        }
    }
    SelectObject(dc,small);
    add(14,y,width-14,y+1,L"",Rule);y+=10;
    if(edit){
        add(12,y,100,y+32,local(L"Back",L"返回"),Action,BackHit);
        if(review.editedKeys())
            add(width-126,y,width-12,y+32,local(L"Convert",L"转换"),Main,ConvertHit);
    }else{
        const bool roomy=width>=462;
        int x=roomy?111:83;
        add(12,y,x,y+32,local(roomy?L"Edit keys":L"Edit",L"改拼写"),Action,EditHit);
        const bool literal=review.literal()&&!review.hasCharacters();
        const bool retry=literal&&(review.fromSelection||review.menu.options.empty());
        int mid=x;
        // When live English already appears beside matching Chinese
        // readings, both spelling and conversion are available in the row.
        if(!literal||retry){
            auto label=retry?local(L"Convert",L"再转换"):
                review.fromSelection?local(L"Letters",L"用字母"):local(L"As typed",L"原文");
            mid=roomy?211:162;
            add(x+2,y,mid,y+32,label,Action,retry?RetryHit:LiteralHit);
        }
        // Budget the guide first. In particular, never cut "Space" off
        // after a six-character entry, or abbreviate the text being saved.
        auto guide=local(L"Space selects",L"空格选中");
        int guideWidth=measure(guide)+8;
        int edge=pending?width-107:width-16-guideWidth;
        if(!name.empty()){
            auto label=review.remember?local(review.saved?L"Saved":L"Save",L"已记住"):
                review.saved?local(L"Forget",L"忘记"):local(L"Remember",L"记住");
            int available=edge-mid-4;
            if(!review.remember&&!review.saved&&measure(label+L" "+name)+24>available)
                label=local(L"Save",L"记住");
            if(measure(label+L" "+name)+2<=available)label+=L" "+name;
            add(mid+4,y,edge,y+32,label,review.remember?Highlight:Action,RememberHit);
            mid=edge;
        }
        if(pending)
            add(width-101,y,width-12,y+32,local(L"Apply  Ctrl",L"应用  Ctrl"),Main,ApplyHit);
        else add(std::max(mid+4,width-12-guideWidth),y,width-12,y+32,guide,Label);
    }
    SelectObject(dc,old);ReleaseDC(hwnd,dc);
    y+=43;
    place(caret,m.rcWork,width,y);
}
void Candidates::paint(HDC dc,const RECT &area){
    HIGHCONTRASTW contrast={sizeof(contrast)};
    bool high=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(contrast),&contrast,0)&&
        (contrast.dwFlags&HCF_HIGHCONTRASTON);
    auto colors=dark?ui::dark:ui::light;
    if(high){
        const auto paper=GetSysColor(COLOR_WINDOW),ink=GetSysColor(COLOR_WINDOWTEXT);
        colors={paper,ink,GetSysColor(COLOR_HIGHLIGHT),GetSysColor(COLOR_HIGHLIGHTTEXT),
                paper,ink,paper,ink,paper,ink};
    }else if(!dark){
        // Neutral surfaces let the original spelling remain legible in
        // color-managed editors. Use the theme accent for chosen text.
        colors.paper=RGB(252,253,250);colors.border=RGB(206,220,207);
        colors.subtle=RGB(242,246,240);colors.ink=RGB(26,48,40);
        colors.muted=RGB(76,98,88);colors.primary=RGB(22,101,70);
        colors.chip=RGB(229,242,230);colors.chipText=RGB(24,92,61);
    }
    auto paper=bubble&&hover==OpenHit?colors.subtle:colors.paper;
    HBRUSH bg=CreateSolidBrush(paper);FillRect(dc,&area,bg);DeleteObject(bg);
    roundBox(dc,area,paper,colors.border,px(19));
    SetBkMode(dc,TRANSPARENT);
    if(icon)DrawIconEx(dc,px(11),px(bubble?8:12),icon,px(19),px(19),0,nullptr,DI_NORMAL);
    auto previous=SelectObject(dc,small);
    for(auto &item:items){
        RECT r=item.box;
        bool hovered=hover!=NoHit&&item.index==hover;
        auto style=item.style;
        if(style==Rule){
            auto pen=CreateSolidBrush(colors.border);FillRect(dc,&r,pen);DeleteObject(pen);continue;
        }
        const bool selectedRange=dragStart>=0&&dragEnd!=dragStart&&item.start>=0&&
            item.start<=std::max(dragStart,dragEnd)&&item.start+(int)item.text.size()>std::min(dragStart,dragEnd);
        const bool focused=style==Focus||selectedRange;
        const bool target=hover>=0?hovered:style==Picked;
        const bool emphasized=target||style==Main;
        const bool accent=style==Highlight||focused;
        const bool padded=style==Key||style==Field||style==Tag;
        auto fill=emphasized?colors.primary:hovered?colors.hover:accent?colors.chip:padded?colors.subtle:paper;
        auto ink=emphasized?colors.activeText:accent?colors.chipText:
            (style==Muted||style==Label||style==Action)&&!hovered?colors.muted:colors.ink;
        if(style==Text&&bubble)fill=paper;
        if(fill!=paper||padded||style==Token||style==Tag||focused)
            roundBox(dc,r,fill,high?colors.ink:(style==Field||focused)?colors.primary:style==Key?colors.border:fill,px(13));
        SelectObject(dc,(style==Picked||style==Token||style==Tag||style==Focus||style==Symbol)?regular:small);
        if(item.index==CursorBase){
            r.left+=px(9);
            if(insertion>=0){
                RECT caretBar{insertion,r.top+px(8),insertion+px(2),r.bottom-px(8)};
                auto brush=CreateSolidBrush(colors.primary);FillRect(dc,&caretBar,brush);DeleteObject(brush);
            }
        }
        const Byte* mask=nullptr;
        if(style==Symbol){
            mask=item.index==CloseHit?ui::close:
                (item.index==PriorPart||item.index==PriorGlyph||item.index==EarlierHit)?ui::previous:ui::next;
            glyph(dc,(r.left+r.right-px(15))/2,(r.top+r.bottom-px(15))/2,px(15),mask,ink,fill);
            continue;
        }
        if(item.index==RememberHit)mask=style==Highlight?ui::check:ui::save;
        if(item.index==SpaceHit)mask=ui::keyboard;
        if(item.index==EditHit&&style==Action)mask=ui::edit;
        if(item.index==LiteralHit)mask=ui::typed;
        if(item.index==BackHit)mask=ui::back;
        if(item.index==ConvertHit||item.index==RetryHit)mask=ui::enter;
        if(mask){
            int room=r.right-r.left-textWidth(dc,item.text)-px(21);
            if(room>=0){
                int x=r.left+room/2;
                glyph(dc,x,(r.top+r.bottom-px(16))/2,px(16),mask,ink,fill);
                r.left+=px(21);
            }
        }
        text(dc,r,item.text,ink,style==Text||item.index==CursorBase||style==Muted?DT_LEFT:DT_CENTER);
    }
    SelectObject(dc,previous);
}
int Candidates::glyphAt(POINT point)const{
    for(const auto& item:items)if(item.start>=0&&PtInRect(&item.box,point)){
        int n=(int)item.text.size();
        // Use the actual label bounds, excluding the padding of a word.
        int span=std::max(1,std::min(int(item.box.right-item.box.left),px(19)*n));
        int offset=point.x-(item.box.left+item.box.right-span)/2;
        return item.start+std::clamp(offset*n/span,0,n-1);
    }
    return -1;
}
void Candidates::endDrag(){
    bool captured=dragStart>=0;
    dragStart=dragEnd=-1;
    if(captured&&hwnd&&GetCapture()==hwnd)ReleaseCapture();
}
int Candidates::hit(POINT point)const{
    if(bubble)return OpenHit;
    for(const auto& item:items)if(PtInRect(&item.box,point)){
        if(item.style==Focus&&item.start>=0&&item.text.size()>1)
            return GlyphBase-glyphAt(point);
        if(item.index==CursorBase&&!editStops.empty()){
            auto pos=std::min_element(editStops.begin(),editStops.end(),[&](auto a,auto b){
                return std::abs(point.x-a.first)<std::abs(point.x-b.first);
            });
            return CursorBase-pos->second;
        }
        return item.index;
    }
    return NoHit;
}
LRESULT CALLBACK Candidates::procedure(HWND w,UINT message,WPARAM wp,LPARAM lp){
    auto *self=reinterpret_cast<Candidates*>(GetWindowLongPtrW(w,GWLP_USERDATA));
    if(message==WM_NCCREATE){
        self=static_cast<Candidates*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(w,GWLP_USERDATA,(LONG_PTR)self);
    }
    if(!self)return DefWindowProcW(w,message,wp,lp);
    switch(message){
    case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
    case WM_ERASEBKGND:return TRUE;
    case WM_CLOSE:return 0;
    case predictionReady:if(self->host)self->host->prediction((DWORD)wp);return 0;
    case layoutChanged:
        // Give queued key events priority over a non-interactive hint.
        // Explicit panel placement and host layout changes stay immediate.
        if(wp&&SetTimer(w,LayoutTimer,16,nullptr))return 0;
        if(self->host)self->host->reposition();
        return 0;
    case WM_TIMER:
        if(wp==LayoutTimer){
            KillTimer(w,LayoutTimer);
            if(self->host)self->host->reposition();
            return 0;
        }
        if(wp==HintTimer&&self->bubble){self->hide();return 0;}
        if(wp==IdleTimer&&self->host){KillTimer(w,IdleTimer);self->host->idle();}
        return 0;
    case WM_LBUTTONDOWN:{
        if(!self->bubble){
            POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            self->dragStart=self->dragEnd=self->glyphAt(point);
            if(self->dragStart>=0)SetCapture(w);
        }
        return 0;
    }
    case WM_CANCELMODE:
    case WM_CAPTURECHANGED:
        self->endDrag();InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_LBUTTONUP:{
        POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        int first=self->dragStart,last=self->glyphAt(point);
        self->endDrag();
        if(first>=0){
            if(last<0)return 0;
            if(first!=last){
                if(self->host&&IsWindowVisible(w))self->host->selectSpan(first,last);
                return 0;
            }
        }
        int index=self->hit(point);
        if(self->host&&IsWindowVisible(w)){
            if(index==MoreHit)self->host->page(self->nextPage);
            else if(index==EarlierHit)self->host->page(self->previousPage);
            else if(index>=0)self->host->choose(index);
            else if(index!=NoHit)self->host->control(index);
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        if(self->host&&!self->bubble)self->host->page(GET_WHEEL_DELTA_WPARAM(wp)>0?self->previousPage:self->nextPage);
        return 0;
    case WM_MOUSEMOVE:{
        POINT point{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
        int hit=self->hit(point);
        if(self->dragStart>=0){
            int end=self->glyphAt(point);
            if(end>=0&&end!=self->dragEnd){
                self->dragEnd=end;InvalidateRect(w,nullptr,FALSE);
            }
        }
        if(hit!=self->hover){self->hover=hit;InvalidateRect(w,nullptr,FALSE);}
        SetCursor(LoadCursorW(nullptr,hit<=CursorBase?IDC_IBEAM:hit==NoHit?IDC_ARROW:IDC_HAND));
        if(!self->tracking){
            TRACKMOUSEEVENT event={sizeof(event),TME_LEAVE,w,0};
            self->tracking=!!TrackMouseEvent(&event);
        }
        return 0;
    }
    case WM_MOUSELEAVE:self->tracking=false;self->hover=-1;InvalidateRect(w,nullptr,FALSE);return 0;
    case WM_PAINT:{
        PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);RECT area{};
        GetClientRect(w,&area);
        Frame frame(dc,area.right,area.bottom);
        if(frame)self->paint(frame.dc,area);
        if(dc&&!upload(w,frame,area.right,area.bottom,nullptr)&&
           (!frame||!BitBlt(dc,0,0,area.right,area.bottom,frame.dc,0,0,SRCCOPY)))
            self->paint(dc,area);
        EndPaint(w,&ps);return 0;
    }
    case WM_NCDESTROY:SetWindowLongPtrW(w,GWLP_USERDATA,0);break;
    }
    return DefWindowProcW(w,message,wp,lp);
}
}
