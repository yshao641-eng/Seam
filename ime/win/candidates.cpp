#include "candidates.hpp"
#include "ui.hpp"
#include <windowsx.h>
namespace duet::win {
namespace {
constexpr wchar_t ClassName[]=L"Duet.Keyboard.Candidates.2fd9b666";
constexpr int IdleTimer=8;
constexpr int ContextHit=-2,MoreHit=-3;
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
    hwnd=CreateWindowExW(messagesOnly?0:WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST,ClassName,L"",
        messagesOnly?0:WS_POPUP,0,0,1,1,messagesOnly?HWND_MESSAGE:nullptr,nullptr,module,this);
    return !!hwnd;
}
void Candidates::destroy(){
    if(hwnd){
        DestroyWindow(hwnd);hwnd=nullptr;
        UnregisterClassW(ClassName,module);
    }
    if(regular)DeleteObject(regular);
    if(small)DeleteObject(small);
    regular=small=nullptr;dpi=0;host=nullptr;items.clear();reading.clear();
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
    regular=font(18,FW_MEDIUM,L"Microsoft YaHei UI");
    small=font(14,FW_MEDIUM,chinese?L"Microsoft YaHei UI":L"Segoe UI");
    icon=(HICON)LoadImageW(module,MAKEINTRESOURCEW(101),IMAGE_ICON,px(19),px(19),LR_SHARED);
}
void Candidates::resetTimer(bool enable){
    if(!hwnd)return;
    if(enable)SetTimer(hwnd,IdleTimer,30000,nullptr);
    else KillTimer(hwnd,IdleTimer);
}
void Candidates::hide(){
    if(hwnd&&IsWindowVisible(hwnd))ShowWindow(hwnd,SW_HIDE);
    items.clear();reading.clear();hover=-1;
}
void Candidates::show(const RECT& caret,UINT scale,const string& raw,const Choice& answer,int index,bool context){
    if(!hwnd||answer.text.empty()||raw.empty())return;
    fonts(scale);
    MONITORINFO m{sizeof(m)};
    if(!GetMonitorInfoW(MonitorFromRect(&caret,MONITOR_DEFAULTTONEAREST),&m))return;
    int maxWidth=std::min(px(740),int(m.rcWork.right-m.rcWork.left)-px(8));
    if(maxWidth<px(205)){hide();return;}
    dark=darkTheme();useNearby=context;
    selected=std::clamp(index,0,(int)answer.options.size());hover=-1;
    reading=widen(raw);
    if(!answer.corrected.empty()&&answer.corrected!=raw)reading+=L" \u2192 "+widen(answer.corrected);
    contextLabel=chinese?(context?L"上下文开":L"上下文关"):(context?L"Context on":L"Context off");
    HDC dc=GetDC(hwnd);
    if(!dc)return;
    auto previous=SelectObject(dc,small);
    const int switchWidth=std::max(px(102),textWidth(dc,contextLabel)+px(36));
    int label=px(42)+textWidth(dc,reading)+switchWidth+px(114);
    SelectObject(dc,regular);
    const int count=(int)answer.options.size()+1;
    auto layout=[&](int first,int limit){
        int current=px(8);
        items.clear();
        for(int i=first;i<count;i++){
            auto s=i?answer.options[i-1]:answer.text;
            if(!s.empty()&&s.front()==L' ')s.erase(s.begin());
            int width=std::clamp(textWidth(dc,s)+px(30),px(55),limit-px(17));
            if(current+width+px(8)>limit)break;
            items.push_back({{current,px(37),current+width,px(74)},i,std::move(s)});
            current+=width+px(3);
        }
        return current+px(5);
    };
    int content=layout(0,maxWidth);
    bool more=items.size()<(size_t)count;
    if(more){
        const int usable=maxWidth-px(30);
        int first=0;
        do{
            content=layout(first,usable)+px(30);
            if(items.empty())break;
            first=items.back().index+1;
        }while(selected>=first);
        nextPage=first==count?0:first;
    }
    SelectObject(dc,previous);ReleaseDC(hwnd,dc);
    int width=std::min(maxWidth,std::max({px(285),content,label}));
    int height=px(82);
    contextBox={width-px(9)-switchWidth,px(7),width-px(9),px(31)};
    pageBox=more?RECT{width-px(35),px(39),width-px(7),px(72)}:RECT{};
    int x=std::clamp(int(caret.left)-px(8),int(m.rcWork.left)+px(3),int(m.rcWork.right)-width-px(3));
    int y=caret.bottom+px(7);
    if(y+height+px(3)>m.rcWork.bottom)y=caret.top-height-px(7);
    y=std::max(y,int(m.rcWork.top)+px(3));
    HRGN border=CreateRoundRectRgn(0,0,width+1,height+1,px(21),px(21));
    if(border&&!SetWindowRgn(hwnd,border,FALSE))DeleteObject(border);
    SetWindowPos(hwnd,HWND_TOPMOST,x,y,width,height,SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_SHOWWINDOW);
    InvalidateRect(hwnd,nullptr,FALSE);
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
    }
    auto paper=colors.paper,muted=colors.muted;
    HBRUSH bg=CreateSolidBrush(paper);FillRect(dc,&area,bg);DeleteObject(bg);
    roundBox(dc,area,paper,colors.border,px(21));
    SetBkMode(dc,TRANSPARENT);
    if(icon)DrawIconEx(dc,px(12),px(9),icon,px(19),px(19),0,nullptr,DI_NORMAL);
    auto previous=SelectObject(dc,small);
    COLORREF fill=hover==ContextHit?colors.hover:useNearby?colors.chip:colors.subtle;
    COLORREF chipInk=useNearby?colors.chipText:colors.muted;
    roundBox(dc,contextBox,fill,high?colors.ink:fill,px(22));
    glyph(dc,contextBox.left+px(8),px(11),px(16),useNearby?ui::book:ui::off,chipInk,fill);
    text(dc,{contextBox.left+px(26),contextBox.top,contextBox.right-px(6),contextBox.bottom},
         contextLabel,chipInk,DT_CENTER);
    int edge=contextBox.left-px(11);
    if(edge>=px(165)){
        RECT key{edge-px(51),px(9),edge,px(30)};
        roundBox(dc,key,paper,colors.border,px(7));
        text(dc,key,chinese?L"空格":L"Space",muted,DT_CENTER);
        glyph(dc,key.left-px(38),px(12),px(14),ui::up,muted,paper);
        glyph(dc,key.left-px(23),px(12),px(14),ui::down,muted,paper);
        edge=key.left-px(45);
    }
    text(dc,{px(38),px(5),edge,px(33)},reading,colors.ink);
    SelectObject(dc,regular);
    for(const auto &item:items){
        auto r=item.box;
        bool current=item.index==selected;
        if(current)roundBox(dc,r,colors.primary,colors.primary,px(14));
        else if(item.index==hover)roundBox(dc,r,colors.hover,colors.border,px(14));
        r.left+=px(8);r.right-=px(8);
        text(dc,r,item.text,current?colors.activeText:colors.ink,DT_CENTER);
    }
    if(!IsRectEmpty(&pageBox)){
        COLORREF bgMore=hover==MoreHit?colors.hover:paper;
        if(hover==MoreHit)roundBox(dc,pageBox,bgMore,colors.border,px(12));
        glyph(dc,pageBox.left+px(6),pageBox.top+px(8),px(16),ui::next,colors.ink,bgMore);
    }
    SelectObject(dc,previous);
}
int Candidates::hit(POINT point)const{
    if(PtInRect(&contextBox,point))return ContextHit;
    if(PtInRect(&pageBox,point))return MoreHit;
    for(auto &item:items)if(PtInRect(&item.box,point))return item.index;
    return -1;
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
    case layoutChanged:if(self->host)self->host->reposition();return 0;
    case WM_TIMER:
        if(wp==IdleTimer&&self->host){KillTimer(w,IdleTimer);self->host->idle();}
        return 0;
    case WM_LBUTTONUP:{
        int index=self->hit({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        if(self->host&&IsWindowVisible(w)){
            if(index==ContextHit)self->host->toggleContext();
            else if(index==MoreHit)self->host->page(self->nextPage);
            else if(index>=0)self->host->choose(index);
        }
        return 0;
    }
    case WM_MOUSEMOVE:{
        int hit=self->hit({GET_X_LPARAM(lp),GET_Y_LPARAM(lp)});
        if(hit!=self->hover){self->hover=hit;InvalidateRect(w,nullptr,FALSE);}
        if(hit!=-1)SetCursor(LoadCursorW(nullptr,IDC_HAND));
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
        HDC buffer=CreateCompatibleDC(dc);auto bitmap=CreateCompatibleBitmap(dc,area.right,area.bottom);
        if(buffer&&bitmap){
            auto previous=SelectObject(buffer,bitmap);self->paint(buffer,area);
            BitBlt(dc,0,0,area.right,area.bottom,buffer,0,0,SRCCOPY);
            SelectObject(buffer,previous);
        }else self->paint(dc,area);
        if(bitmap)DeleteObject(bitmap);
        if(buffer)DeleteDC(buffer);
        EndPaint(w,&ps);return 0;
    }
    case WM_NCDESTROY:SetWindowLongPtrW(w,GWLP_USERDATA,0);break;
    }
    return DefWindowProcW(w,message,wp,lp);
}
}
