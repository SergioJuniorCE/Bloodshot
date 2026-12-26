#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <shlobj.h>
#include <winhttp.h>
#include <bcrypt.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <cwchar>
using namespace Gdiplus;

// Keep in step with package.blood. build.ps1 checks it.
#define VERSION "0.3.0"

namespace {
HWND overlay;
int ox,oy,w,h,tool,weight;
bool drawNext;
POINT cursor;
RECT crop,bar;
bool hidden;
ULONG_PTR token;
HFONT font;
struct Surface {
    HDC dc{};
    HBITMAP bmp{};
    HGDIOBJ prior{};
    bool create(HDC src,int width,int height) {
        dc=CreateCompatibleDC(src);
        bmp=CreateCompatibleBitmap(src,width,height);
        if(!dc || !bmp) return false;
        prior=SelectObject(dc,bmp);
        return prior!=nullptr;
    }
    ~Surface(){if(prior) SelectObject(dc,prior); if(dc) DeleteDC(dc); if(bmp) DeleteObject(bmp);}
} snapshot,frame,dim;
struct Stroke {int type;DWORD color;int width; std::vector<POINT> points;};
std::vector<Stroke> strokes;
DWORD ink=0xfffa4054;
float hue,sat,val; // The wheel's view of ink. Hue runs 0 to 6.
bool palette;
int picking,swatchAt; // picking: 1 drags the wheel, 2 the brightness slider.
struct Item {int key,size; const wchar_t *label,*tip;};
// Keys below 1 are not buttons: -1 is the hint, 0 is the thickness.
const std::vector<Item> selectItems={{-1,176,L"",L""},{68,56,L"Draw",L"Draw before copying  D"},{77,36,L"",L"Monitor  M"},{65,36,L"",L"All screens  A"},{27,36,L"",L"Cancel  Esc"}};
const std::vector<Item> editItems={{83,36,L"",L"Reselect  S"},{49,36,L"",L"Pen  1"},{50,36,L"",L"Box  2"},{51,36,L"",L"Oval  3"},{52,36,L"",L"Line  4"},{53,36,L"",L"Arrow  5"},{67,36,L"",L"Color  C"},{189,30,L"",L"Thinner  -"},{0,24,L"",L""},{187,30,L"",L"Thicker  +"},{90,36,L"",L"Undo  Z"},{27,36,L"",L"Cancel  Esc"},{13,56,L"Copy",L"Copy + save  Enter"}};
// Polylines on a 24 unit grid. A key can have several.
const std::vector<std::pair<int,std::vector<Point>>> icons={
    {83,{{7,2},{7,17},{22,17}}},{83,{{2,7},{17,7},{17,22}}},
    {49,{{4,20},{5,16},{16,5},{19,8},{8,19},{4,20}}},
    {50,{{4,6},{20,6},{20,18},{4,18},{4,6}}},
    {52,{{5,19},{19,5}}},{53,{{5,19},{19,5}}},{53,{{10,5},{19,5},{19,14}}},
    {189,{{7,12},{17,12}}},{187,{{7,12},{17,12}}},{187,{{12,7},{12,17}}},
    {90,{{9,14},{4,9},{9,4}}},{90,{{4,9},{14,9}}},{90,{{14,20},{11,20}}},
    {13,{{9,9},{20,9},{20,21},{9,21},{9,9}}},{13,{{5,15},{4,15},{4,3},{15,3},{15,5}}},
    {27,{{6,6},{18,18}}},{27,{{18,6},{6,18}}},
    {77,{{3,4},{21,4},{21,16},{3,16},{3,4}}},{77,{{9,20},{15,20}}},
    {65,{{2,6},{11,6},{11,16},{2,16},{2,6}}},{65,{{13,6},{22,6},{22,16},{13,16},{13,6}}}};
enum Side {Top,Right,Bottom,Left,Free};
struct Dock {int side,x,y;} dock{};
RECT mon,grip;
bool moving;
int dpi=96;
int px(int n){return MulDiv(n,dpi,96);}
bool upright(int side){return side==Left||side==Right;}
bool skipped(const Item& item,int side){return item.key==-1&&upright(side);}
RECT place(int side){
    int length=px(10),across=px(44),tab=px(18);
    for(const auto& item:tool?editItems:selectItems)if(!skipped(item,side))length+=px(item.size);
    int bw=upright(side)?across:length,bh=upright(side)?length:across;
    int x=(mon.left+mon.right-bw)/2,y=(mon.top+mon.bottom-bh)/2;
    if(side==Top)y=mon.top;
    if(side==Bottom)y=mon.bottom-bh;
    if(side==Left)x=mon.left;
    if(side==Right)x=mon.right-bw;
    if(side==Free){
        x=std::max<int>(mon.left,std::min<int>(mon.left+dock.x-bw/2,mon.right-bw));
        y=std::max<int>(mon.top,std::min<int>(mon.top+dock.y-bh-tab/2,mon.bottom-bh-tab));
    }
    return {x,y,x+bw,y+bh};
}
void layout(){
    bar=place(dock.side);
    int cx=(bar.left+bar.right)/2,cy=(bar.top+bar.bottom)/2,half=px(26),tab=px(18);
    if(dock.side==Left)grip={bar.right,cy-half,bar.right+tab,cy+half};
    else if(dock.side==Right)grip={bar.left-tab,cy-half,bar.left,cy+half};
    else if(dock.side==Bottom)grip={cx-half,bar.top-tab,cx+half,bar.top};
    else grip={cx-half,bar.bottom,cx+half,bar.bottom+tab};
}
// Close to an edge pins there. Anywhere else floats with the grip under the pointer.
void moveDock(){
    int gaps[]={cursor.y-mon.top,mon.right-cursor.x,mon.bottom-cursor.y,cursor.x-mon.left};
    int side=int(std::min_element(gaps,gaps+4)-gaps);
    dock={gaps[side]<px(96)?side:Free,cursor.x-mon.left,cursor.y-mon.top};
    layout();
}
void rounded(GraphicsPath& path,RECT r,int radius){
    int d=radius*2,x=r.left,y=r.top,right=r.right-d,bottom=r.bottom-d;
    path.AddArc(x,y,d,d,180,90);path.AddArc(right,y,d,d,270,90);
    path.AddArc(right,bottom,d,d,0,90);path.AddArc(x,bottom,d,d,90,90);
    path.CloseFigure();
}
void fill(Graphics& g,RECT r,int radius,DWORD color){
    GraphicsPath path;rounded(path,r,radius);
    SolidBrush brush(Color{color});g.FillPath(&brush,&path);
}
void icon(Graphics& g,int key,int cx,int cy,DWORD color){
    auto state=g.Save();
    float unit=dpi/96.f*.75f;
    g.TranslateTransform(float(cx),float(cy));g.ScaleTransform(unit,unit);g.TranslateTransform(-12,-12);
    Pen pen(Color{color},2);
    pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);pen.SetLineJoin(LineJoinRound);
    for(const auto& line:icons)if(line.first==key)g.DrawLines(&pen,line.second.data(),int(line.second.size()));
    if(key==51)g.DrawEllipse(&pen,3,5,18,14);
    if(key==90)g.DrawArc(&pen,8,9,12,11,270,180);
    if(key==77)g.DrawLine(&pen,12,16,12,20);
    g.Restore(state);
}
void text(Graphics& g,const wchar_t* label,RECT r,DWORD color){
    Font face(frame.dc,font);
    SolidBrush brush(Color{color});
    StringFormat format(StringFormatFlagsNoWrap);
    format.SetAlignment(StringAlignmentCenter);format.SetLineAlignment(StringAlignmentCenter);
    g.DrawString(label,-1,&face,RectF(float(r.left),float(r.top),float(r.right-r.left),float(r.bottom-r.top)),&format,&brush);
}
// Places a box on the inner side of the dock, lined up with a button and kept on the monitor.
RECT beside(RECT button,int bw,int bh){
    int gap=px(24);
    int x=(button.left+button.right-bw)/2,y=(button.top+button.bottom-bh)/2;
    if(dock.side==Left)x=bar.right+gap;
    else if(dock.side==Right)x=bar.left-gap-bw;
    else if(dock.side==Bottom || (dock.side==Free && bar.bottom+gap+bh>mon.bottom))y=bar.top-gap-bh;
    else y=bar.bottom+gap;
    x=std::max<int>(mon.left,std::min<int>(x,mon.right-bw));
    y=std::max<int>(mon.top,std::min<int>(y,mon.bottom-bh));
    return {x,y,x+bw,y+bh};
}
void drawTip(Graphics& g,const Item& item,RECT button){
    Font face(frame.dc,font);
    RectF size;g.MeasureString(item.tip,-1,&face,PointF(0,0),&size);
    RECT r=beside(button,int(size.Width)+px(14),px(30));
    fill(g,r,px(6),0xfff4f5f7);text(g,item.tip,r,0xff17191d);
}
DWORD mix(DWORD a,DWORD b,int percent){
    DWORD out=0xff000000;
    for(int shift:{16,8,0})out|=DWORD((int(a>>shift&255)*(100-percent)+int(b>>shift&255)*percent)/100)<<shift;
    return out;
}
const int swatchColumns=8,swatchCount=32;
// Rows: full color, light, dark, then white to black.
DWORD swatch(int i){
    const DWORD base[]={0xfffa4054,0xffff7a1a,0xffffbb23,0xff35db91,0xff16b8c4,0xff348cff,0xff8b5cf6,0xffec4899};
    int column=i%swatchColumns,row=i/swatchColumns;
    if(row==3)return mix(0xffffffff,0xff171820,column*100/7);
    return row==0?base[column]:mix(base[column],row==1?0xffffffff:0xff000000,row==1?55:45);
}
DWORD fromHsv(float h6,float s,float v){
    auto channel=[&](float n){
        float k=std::fmod(n+h6,6.f);
        return DWORD(std::lround(255*(v-v*s*std::max(0.f,std::min({k,4-k,1.f})))));
    };
    return 0xff000000|channel(5)<<16|channel(3)<<8|channel(1);
}
void setInk(DWORD color){
    ink=0xff000000|color;
    float r=(ink>>16&255)/255.f,g=(ink>>8&255)/255.f,b=(ink&255)/255.f;
    float high=std::max({r,g,b}),range=high-std::min({r,g,b});
    val=high;sat=high>0?range/high:0;
    // Greys have no hue, so keep the last one.
    if(range>0)hue=std::fmod((high==r?(g-b)/range:high==g?2+(b-r)/range:4+(r-g)/range)+6,6.f);
}
RECT palettePlace(){
    int at=px(5);
    for(const auto& item:editItems){if(item.key==67)break;at+=px(item.size);}
    RECT button=upright(dock.side)?RECT{bar.left,bar.top+at,bar.right,bar.top+at+px(36)}:RECT{bar.left+at,bar.top,bar.left+at+px(36),bar.bottom};
    return beside(button,px(232),px(300));
}
RECT swatchPlace(int i){
    RECT box=palettePlace();
    int x=box.left+px(12+i%swatchColumns*26),y=box.top+px(12+i/swatchColumns*26);
    return {x,y,x+px(26),y+px(26)};
}
RECT wheelPlace(){RECT box=palettePlace();return {box.left+px(12),box.top+px(128),box.left+px(172),box.top+px(288)};}
RECT sliderPlace(){RECT box=palettePlace();return {box.left+px(188),box.top+px(128),box.left+px(220),box.top+px(288)};}
void saveInk(){RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"Ink",REG_DWORD,&ink,sizeof(ink));}
void loadInk(){
    DWORD saved=ink,size=sizeof(saved);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"Ink",RRF_RT_REG_DWORD,nullptr,&saved,&size)!=ERROR_SUCCESS)saved=ink;
    setInk(saved);
}
void palettePick(){
    if(picking==1){
        RECT r=wheelPlace();
        float radius=(r.right-r.left)/2.f,dx=cursor.x-(r.left+radius),dy=cursor.y-(r.top+radius);
        hue=std::fmod(std::atan2(dy,dx)*3/3.14159265f+6,6.f);
        sat=std::min(1.f,std::sqrt(dx*dx+dy*dy)/radius);
    }else{
        RECT r=sliderPlace();
        val=std::max(0.f,std::min(1.f,float(r.bottom-cursor.y)/(r.bottom-r.top)));
    }
    ink=fromHsv(hue,sat,val);
}
void palettePress(){
    for(int i=0;i<swatchCount;++i){
        RECT r=swatchPlace(i);
        if(PtInRect(&r,cursor)){swatchAt=i;setInk(swatch(i));saveInk();palette=false;return;}
    }
    RECT wheel=wheelPlace(),slider=sliderPlace();
    if(PtInRect(&wheel,cursor)){
        picking=1;
        // From near black, every spot on the wheel would look the same.
        if(val<.25f)val=1;
    }else if(PtInRect(&slider,cursor))picking=2;
    if(picking)palettePick();
}
void drawPalette(){
    Graphics g(frame.dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    RECT box=palettePlace(),edge=box;InflateRect(&edge,1,1);
    fill(g,edge,px(12),0xff4a505c);fill(g,box,px(12),0xff17191d);
    for(int i=0;i<swatchCount;++i){
        RECT r=swatchPlace(i);
        bool hover=PtInRect(&r,cursor);
        InflateRect(&r,-px(2),-px(2));
        if(swatch(i)==ink || hover)fill(g,r,px(6),swatch(i)==ink?0xffffffff:0xffa9b0bd);
        else fill(g,r,px(6),0xff4a505c);
        int line=swatch(i)==ink||hover?px(2):1;
        InflateRect(&r,-line,-line);fill(g,r,px(4),swatch(i));
    }
    RECT r=wheelPlace();
    int d=r.right-r.left;
    float radius=d/2.f;
    Bitmap wheel(d,d,PixelFormat32bppARGB);
    BitmapData data;Rect all(0,0,d,d);
    if(wheel.LockBits(&all,ImageLockModeWrite,PixelFormat32bppARGB,&data)==Ok){
        // Never fully dark, so the hues stay readable at low brightness.
        float shown=std::max(val,.35f);
        for(int y=0;y<d;++y){
            auto row=(DWORD*)((BYTE*)data.Scan0+y*data.Stride);
            for(int x=0;x<d;++x){
                float dx=x+.5f-radius,dy=y+.5f-radius,far_=std::sqrt(dx*dx+dy*dy);
                DWORD alpha=DWORD(255*std::max(0.f,std::min(1.f,radius-far_)));
                row[x]=(fromHsv(std::fmod(std::atan2(dy,dx)*3/3.14159265f+6,6.f),std::min(1.f,far_/radius),shown)&0xffffff)|alpha<<24;
            }
        }
        wheel.UnlockBits(&data);
        g.DrawImage(&wheel,int(r.left),int(r.top),d,d);
    }
    auto marker=[&](float x,float y){
        float size=float(px(12));
        Pen dark(Color{0xff17191d},float(px(4))),light(Color{0xffffffff},float(px(2)));
        SolidBrush brush(Color{ink});
        g.FillEllipse(&brush,x-size/2,y-size/2,size,size);
        g.DrawEllipse(&dark,x-size/2,y-size/2,size,size);g.DrawEllipse(&light,x-size/2,y-size/2,size,size);
    };
    float angle=hue*3.14159265f/3;
    marker(r.left+radius+std::cos(angle)*sat*radius,r.top+radius+std::sin(angle)*sat*radius);
    RECT s=sliderPlace();
    GraphicsPath track;rounded(track,s,px(8));
    LinearGradientBrush shade(Point(0,s.top-1),Point(0,s.bottom+1),Color{fromHsv(hue,sat,1)},Color{0xff000000});
    Pen rim(Color{0xff4a505c},1);
    g.FillPath(&shade,&track);g.DrawPath(&rim,&track);
    marker((s.left+s.right)/2.f,s.bottom-val*(s.bottom-s.top));
}
// Paints the dock, or returns what is under the pointer: a key, -1 for the dock itself, -2 for the grip.
int toolbar(bool paint) {
    if(hidden) return 0;
    if(!paint){
        if(PtInRect(&grip,cursor))return -2;
        if(!PtInRect(&bar,cursor))return 0;
    }
    Graphics g(frame.dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetClip(Rect(int(mon.left),int(mon.top),int(mon.right-mon.left),int(mon.bottom-mon.top)));
    bool tall=upright(dock.side);
    if(paint){
        if(moving)for(int side=Top;side<Free;++side)if(side!=dock.side){
            GraphicsPath zone;rounded(zone,place(side),px(12));
            SolidBrush brush(Color(70,255,255,255));Pen pen(Color(190,255,255,255),float(px(2)));
            pen.SetDashStyle(DashStyleDash);
            g.FillPath(&brush,&zone);g.DrawPath(&pen,&zone);
        }
        // Run the pinned edge off the monitor so only the inner corners look rounded.
        RECT body=bar,tab=grip;
        int r=px(12);
        if(dock.side==Top)body.top-=r;
        if(dock.side==Bottom)body.bottom+=r;
        if(dock.side==Left)body.left-=r;
        if(dock.side==Right)body.right+=r;
        if(dock.side==Left)tab.left-=r;
        else if(dock.side==Right)tab.right+=r;
        else if(dock.side==Bottom)tab.bottom+=r;
        else tab.top-=r;
        for(int edge:{1,0}){
            InflateRect(&body,edge?1:-1,edge?1:-1);InflateRect(&tab,edge?1:-1,edge?1:-1);
            fill(g,body,r,edge?0xff4a505c:0xff17191d);fill(g,tab,px(8),edge?0xff4a505c:0xff17191d);
        }
        SolidBrush dots(Color{moving||PtInRect(&grip,cursor)?0xffffffff:0xffa9b0bd});
        int cx=(grip.left+grip.right)/2,cy=(grip.top+grip.bottom)/2,d=px(4);
        for(int i=0;i<6;++i){
            int along=px((i%3-1)*8),side=px(i<3?-3:3);
            g.FillEllipse(&dots,cx+(tall?side:along)-d/2,cy+(tall?along:side)-d/2,d,d);
        }
    }
    int at=(tall?bar.top:bar.left)+px(5);
    const Item* tipped=nullptr;RECT tipAt{};
    for(const auto& item:tool?editItems:selectItems){
        if(skipped(item,dock.side))continue;
        int next=at+px(item.size);
        // The whole depth of the dock is clickable, so the pointer can rest on the screen edge.
        RECT hit=tall?RECT{bar.left,at,bar.right,next}:RECT{at,bar.top,next,bar.bottom};
        RECT r=tall?RECT{bar.left+px(5),at+1,bar.right-px(5),next-1}:RECT{at+1,bar.top+px(5),next-1,bar.bottom-px(5)};
        at=next;
        bool hover=item.key>0&&!moving&&PtInRect(&hit,cursor);
        if(!paint){if(hover)return item.key;continue;}
        if(hover){tipped=&item;tipAt=r;}
        bool chosen=tool?item.key==48+tool:drawNext&&item.key==68;
        DWORD bg=item.key==13?(hover?0xffb81a32:0xffd3213c):chosen?0xffffffff:hover?0xff343943:0;
        if(bg)fill(g,r,px(8),bg);
        int cx=(r.left+r.right)/2,cy=(r.top+r.bottom)/2;
        if(item.key==67){
            int d=px(18);
            SolidBrush brush(Color{ink});Pen ring(Color(150,255,255,255),float(px(1)));
            g.FillEllipse(&brush,cx-d/2,cy-d/2,d,d);g.DrawEllipse(&ring,cx-d/2,cy-d/2,d,d);
        }else if(item.key==0)text(g,std::to_wstring(weight).c_str(),r,0xffffffff);
        else if(item.key==-1)text(g,drawNext?L"Click or drag to draw":L"Click or drag to copy",r,0xffffffff);
        else if(*item.label&&!tall)text(g,item.label,r,chosen?0xff17191d:0xffffffff);
        else icon(g,item.key==68?49:item.key,cx,cy,chosen?0xff17191d:0xffffffff);
    }
    if(tipped&&!palette)drawTip(g,*tipped,tipAt);
    return paint?0:-1;
}
void render(HDC dc, int offsetX,int offsetY){
    Graphics g(dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(-offsetX),float(-offsetY));
    g.SetClip(Rect(int(crop.left),int(crop.top),int(crop.right-crop.left),int(crop.bottom-crop.top)));
    for(const auto& s:strokes){
        Pen pen(Color{s.color},float(s.width));
        pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        pen.SetLineJoin(LineJoinRound);
        auto a=s.points.front(),b=s.points.back();
        int x=std::min(a.x,b.x),y=std::min(a.y,b.y),dx=abs(a.x-b.x),dy=abs(a.y-b.y);
        if(s.type==1){
            GraphicsPath path;
            for(size_t i=1;i<s.points.size();++i){
                auto p=s.points[i-1],q=s.points[i];
                path.AddLine(int(p.x),int(p.y),int(q.x),int(q.y));
            }
            if(s.points.size()==1 || path.GetPointCount()==0){
                SolidBrush fill(Color{s.color});
                g.FillEllipse(&fill,int(a.x)-s.width/2,int(a.y)-s.width/2,s.width,s.width);
            }else g.DrawPath(&pen,&path);
        }else if(s.type==2) g.DrawRectangle(&pen,x,y,dx,dy);
        else if(s.type==3) g.DrawEllipse(&pen,x,y,dx,dy);
        else {
            AdjustableArrowCap arrow(4,5);
            if(s.type==5)pen.SetCustomEndCap(&arrow);
            g.DrawLine(&pen,int(a.x),int(a.y),int(b.x),int(b.y));
        }
    }
}
LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp){
    if(msg==WM_PAINT){
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        BitBlt(dc,0,0,w,h,frame.dc,0,0,SRCCOPY);
        EndPaint(hwnd,&ps);
        return 0;
    }
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_SETCURSOR){
        POINT saved=cursor;
        GetCursorPos(&cursor);cursor.x-=ox;cursor.y-=oy;
        int hit=toolbar(false);
        RECT box=palettePlace();
        if(palette&&PtInRect(&box,cursor))hit=-1;
        cursor=saved;
        SetCursor(LoadCursorW(nullptr,hit==-2?IDC_SIZEALL:hit?IDC_ARROW:IDC_CROSS));
        return TRUE;
    }
    if(msg==WM_CLOSE || msg==WM_DISPLAYCHANGE || (msg==WM_ACTIVATEAPP && !wp && IsWindowEnabled(hwnd))){PostQuitMessage(0);return 0;}
    return DefWindowProcW(hwnd,msg,wp,lp);
}
// Outside the crop, so it never covers the shot. The outer line keeps dark ink visible on a dark screen.
void drawBorder(){
    RECT edge=crop;
    SetDCBrushColor(frame.dc,RGB(ink>>16,ink>>8,ink));
    for(int i=0;i<px(2);++i){InflateRect(&edge,1,1);FrameRect(frame.dc,&edge,(HBRUSH)GetStockObject(DC_BRUSH));}
    InflateRect(&edge,1,1);
    FrameRect(frame.dc,&edge,(HBRUSH)GetStockObject(val<.4f?WHITE_BRUSH:BLACK_BRUSH));
}
RECT monitorAtCursor(){
    MONITORINFO info{sizeof(info)};
    GetMonitorInfoW(MonitorFromPoint({cursor.x+ox,cursor.y+oy},MONITOR_DEFAULTTONEAREST),&info);
    OffsetRect(&info.rcMonitor,-ox,-oy);
    return info.rcMonitor;
}
void findMonitor(){mon=monitorAtCursor();}
// An odd count puts the pixel under the pointer in the exact middle.
const int lensPixels=15;
// Sits below right of the pointer and flips when that would leave the screen.
RECT lensPlace(RECT screen){
    int size=lensPixels*px(8),tall=size+px(36),gap=px(20);
    int x=cursor.x+gap+size>screen.right?cursor.x-gap-size:cursor.x+gap;
    int y=cursor.y+gap+tall>screen.bottom?cursor.y-gap-tall:cursor.y+gap;
    return {x,y,x+size,y+size};
}
void drawLens(RECT screen){
    RECT lens=lensPlace(screen);
    int zoom=px(8),half=lensPixels/2;
    int saved=SaveDC(frame.dc);
    HRGN circle=CreateEllipticRgnIndirect(&lens);
    SelectClipRgn(frame.dc,circle);DeleteObject(circle);
    FillRect(frame.dc,&lens,(HBRUSH)GetStockObject(BLACK_BRUSH));
    // Only read pixels that exist. Past the desktop edge stays black.
    RECT want{cursor.x-half,cursor.y-half,cursor.x+half+1,cursor.y+half+1},desktop{0,0,w,h},from;
    if(IntersectRect(&from,&want,&desktop)){
        SetStretchBltMode(frame.dc,COLORONCOLOR);
        StretchBlt(frame.dc,lens.left+(from.left-want.left)*zoom,lens.top+(from.top-want.top)*zoom,
            (from.right-from.left)*zoom,(from.bottom-from.top)*zoom,
            snapshot.dc,from.left,from.top,from.right-from.left,from.bottom-from.top,SRCCOPY);
    }
    RestoreDC(frame.dc,saved);
    Graphics g(frame.dc);
    g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    int size=lens.right-lens.left,x=lens.left+half*zoom,y=lens.top+half*zoom;
    Pen dark(Color{0xff17191d},float(px(5))),light(Color{0xffffffff},float(px(2)));
    g.DrawEllipse(&dark,int(lens.left),int(lens.top),size,size);
    g.DrawEllipse(&light,int(lens.left),int(lens.top),size,size);
    // Red inside white shows on any color.
    Pen outer(Color{0xffffffff},1),inner(Color{0xffd3213c},1);
    g.SetSmoothingMode(SmoothingModeNone);
    g.DrawRectangle(&outer,x-2,y-2,zoom+3,zoom+3);g.DrawRectangle(&inner,x-1,y-1,zoom+1,zoom+1);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    if(IsRectEmpty(&crop))return;
    auto label=std::to_wstring(crop.right-crop.left)+L" \u00d7 "+std::to_wstring(crop.bottom-crop.top);
    RECT pill{lens.left,lens.bottom+px(8),lens.right,lens.bottom+px(36)};
    fill(g,pill,px(8),0xff17191d);text(g,label.c_str(),pill,0xffffffff);
}
void loadDock(){
    Dock saved{};DWORD size=sizeof(saved);
    if(RegGetValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"Dock",RRF_RT_REG_BINARY,nullptr,&saved,&size)==ERROR_SUCCESS
        && size==sizeof(saved) && saved.side>=Top && saved.side<=Free
        && abs(saved.x)<=65536 && abs(saved.y)<=65536)dock=saved;
}
void saveDock(){RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"Dock",REG_BINARY,&dock,sizeof(dock));}
}
namespace {
bool newer(const std::string& tag,const char* current){
    int a[3],b[3];
    if(sscanf_s(tag.c_str(),"v%d.%d.%d",a,a+1,a+2)!=3||sscanf_s(current,"%d.%d.%d",b,b+1,b+2)!=3)return false;
    return std::lexicographical_compare(b,b+3,a,a+3);
}
// Reads "name":"value". Quotes inside JSON strings are escaped, so release notes cannot fake a match.
std::string field(const std::string& json,const std::string& name){
    std::string key="\""+name+"\":\"";
    size_t at=json.find(key);
    if(at==std::string::npos)return "";
    at+=key.size();
    size_t end=json.find('"',at);
    return end==std::string::npos?"":json.substr(at,end-at);
}
std::string sha256(const std::string& data){
    BYTE hash[32];
    if(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,(PUCHAR)data.data(),ULONG(data.size()),hash,32)!=0)return "";
    std::string out;
    for(BYTE b:hash){out+="0123456789abcdef"[b>>4];out+="0123456789abcdef"[b&15];}
    return out;
}
struct Web {HINTERNET handle;~Web(){if(handle)WinHttpCloseHandle(handle);}};
// Returns an empty string on any failure. The next check tries again.
std::string fetch(const wchar_t* host,const std::wstring& path){
    Web session{WinHttpOpen(L"Bloodshot",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0)};
    if(!session.handle)return "";
    WinHttpSetTimeouts(session.handle,10000,10000,10000,30000);
    Web server{WinHttpConnect(session.handle,host,INTERNET_DEFAULT_HTTPS_PORT,0)};
    if(!server.handle)return "";
    Web request{WinHttpOpenRequest(server.handle,L"GET",path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE)};
    if(!request.handle||!WinHttpSendRequest(request.handle,nullptr,0,nullptr,0,0,0)||!WinHttpReceiveResponse(request.handle,nullptr))return "";
    DWORD status=0,size=sizeof(status);
    if(!WinHttpQueryHeaders(request.handle,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&size,nullptr)||status!=200)return "";
    std::string body;
    std::vector<char> chunk(65536);
    for(DWORD got=0;;body.append(chunk.data(),got)){
        if(!WinHttpReadData(request.handle,chunk.data(),DWORD(chunk.size()),&got)||body.size()>(32u<<20))return "";
        if(!got)return body;
    }
}
// Windows lets a running exe be renamed but not overwritten.
bool swapExe(const std::wstring& exe,const std::string& data){
    std::wstring fresh=exe+L".new",old=exe+L".old";
    HANDLE file=CreateFileW(fresh.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,0,nullptr);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;
    bool ok=WriteFile(file,data.data(),DWORD(data.size()),&written,nullptr)&&written==data.size()&&FlushFileBuffers(file);
    CloseHandle(file);
    if(ok&&MoveFileExW(exe.c_str(),old.c_str(),MOVEFILE_REPLACE_EXISTING)){
        if(MoveFileW(fresh.c_str(),exe.c_str()))return true;
        MoveFileW(old.c_str(),exe.c_str());
    }
    DeleteFileW(fresh.c_str());
    return false;
}
std::wstring exePath(){
    std::wstring path(32768,0);
    path.resize(GetModuleFileNameW(nullptr,&path[0],DWORD(path.size())));
    return path;
}
ULONGLONG now(){FILETIME t;GetSystemTimeAsFileTime(&t);return ULONGLONG(t.dwHighDateTime)<<32|t.dwLowDateTime;}
bool updateDue(){
    DWORD enabled=1,size=sizeof(enabled);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"AutoUpdate",RRF_RT_REG_DWORD,nullptr,&enabled,&size);
    ULONGLONG last=0;size=sizeof(last);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"UpdateChecked",RRF_RT_REG_QWORD,nullptr,&last,&size);
    // A time in the future means the clock changed, so check again.
    return enabled && (last>now() || now()-last>864000000000ULL);
}
void update(){
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\BloodshotUpdate");
    if(!lock||GetLastError()==ERROR_ALREADY_EXISTS)return;
    ULONGLONG time=now();
    RegSetKeyValueW(HKEY_CURRENT_USER,L"Software\\Bloodshot",L"UpdateChecked",REG_QWORD,&time,sizeof(time));
    std::wstring exe=exePath();
    DeleteFileW((exe+L".old").c_str());
    std::string release=fetch(L"api.github.com",L"/repos/SergioJuniorCE/Bloodshot/releases/latest");
    std::string tag=field(release,"tag_name"),digest=field(release,"digest");
    if(!newer(tag,VERSION)||digest.size()!=71)return;
    std::string data=fetch(L"github.com",L"/SergioJuniorCE/Bloodshot/releases/download/"+std::wstring(tag.begin(),tag.end())+L"/Bloodshot.exe");
    if("sha256:"+sha256(data)==digest)swapExe(exe,data);
}
bool updaterProcess(){
    int count=0;
    LPWSTR* args=CommandLineToArgvW(GetCommandLineW(),&count);
    bool yes=args&&count==2&&!wcscmp(args[1],L"--update");
    LocalFree(args);
    return yes;
}
// A separate process, so a slow network never blocks the next capture.
void startUpdater(){
    std::wstring exe=exePath(),command=L"\""+exe+L"\" --update";
    STARTUPINFOW startup{sizeof(startup)};PROCESS_INFORMATION process{};
    if(CreateProcessW(exe.c_str(),&command[0],nullptr,nullptr,FALSE,BELOW_NORMAL_PRIORITY_CLASS,nullptr,nullptr,&startup,&process)){
        CloseHandle(process.hThread);CloseHandle(process.hProcess);
    }
}
}
extern "C" int bs_x(){return cursor.x;}
extern "C" int bs_y(){return cursor.y;}
extern "C" int bs_select(int mode,int x,int y){
    RECT r{0,0,w,h};
    // RECT ends are exclusive, so add one to keep the pixel under the pointer.
    if(mode==0)r={std::min<LONG>(x,cursor.x),std::min<LONG>(y,cursor.y),std::max<LONG>(x,cursor.x)+1,std::max<LONG>(y,cursor.y)+1};
    if(mode==1 || mode==2){
        POINT p{cursor.x+ox,cursor.y+oy};
        if(mode==2){
            MONITORINFO mi{sizeof(mi)};
            GetMonitorInfoW(MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST),&mi);
            r=mi.rcMonitor;
        }else{
            SetRectEmpty(&r);
            for(HWND win=GetTopWindow(nullptr);win;win=GetWindow(win,GW_HWNDNEXT)){
                if(win==overlay || !IsWindowVisible(win)||IsIconic(win))continue;
                DWORD cloaked=0;
                DwmGetWindowAttribute(win,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
                if(cloaked)continue;
                RECT bounds{};
                if(FAILED(DwmGetWindowAttribute(win,DWMWA_EXTENDED_FRAME_BOUNDS,&bounds,sizeof(bounds))))GetWindowRect(win,&bounds);
                if(PtInRect(&bounds,p)){r=bounds;break;}
            }
        }
        OffsetRect(&r,-ox,-oy);
    }
    RECT desktop{0,0,w,h};
    return IntersectRect(&crop,&r,&desktop);
}
extern "C" int bs_start(){
    if(updaterProcess()){update();return 0;}
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE lock=CreateMutexW(nullptr,FALSE,L"Local\\BloodshotCapture");
    if(!lock || GetLastError()==ERROR_ALREADY_EXISTS)return 0;
    GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 0;
    // shortcut: one scale from the primary monitor, use GetDpiForMonitor if mixed scaling looks wrong.
    dpi=GetDpiForSystem();
    ox=GetSystemMetrics(SM_XVIRTUALSCREEN);oy=GetSystemMetrics(SM_YVIRTUALSCREEN);
    w=GetSystemMetrics(SM_CXVIRTUALSCREEN);h=GetSystemMetrics(SM_CYVIRTUALSCREEN);
    HDC screen=GetDC(nullptr);
    if(!snapshot.create(screen,w,h)||!frame.create(screen,w,h)||!dim.create(screen,w,h)||
        !BitBlt(snapshot.dc,0,0,w,h,screen,ox,oy,SRCCOPY|CAPTUREBLT)){
        MessageBoxW(nullptr,L"Could not capture the desktop.",L"Bloodshot",MB_ICONERROR);return 0;
    }
    ReleaseDC(nullptr,screen);
    PatBlt(dim.dc,0,0,w,h,BLACKNESS);
    AlphaBlend(dim.dc,0,0,w,h,snapshot.dc,0,0,w,h,{AC_SRC_OVER,0,120,0});
    WNDCLASSW wc{};
    wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpszClassName=L"Bloodshot";wc.hCursor=LoadCursorW(nullptr,IDC_CROSS);
    RegisterClassW(&wc);
    overlay=CreateWindowExW(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,wc.lpszClassName,L"Bloodshot",WS_POPUP,ox,oy,w,h,nullptr,nullptr,wc.hInstance,nullptr);
    if(!overlay)return 0;
    GetCursorPos(&cursor);cursor.x-=ox;cursor.y-=oy;
    font=CreateFontW(-px(14),0,0,0,600,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    SelectObject(frame.dc,font);
    bs_select(1,0,0);loadInk();loadDock();findMonitor();layout();
    return 1;
}
extern "C" void bs_show(int t,int draw,int size){
    bool transition=(!tool)!=(!t);
    tool=t;drawNext=draw!=0;weight=size;
    if(!tool)palette=false;
    if(transition)findMonitor();
    layout();
    BitBlt(frame.dc,0,0,w,h,dim.dc,0,0,SRCCOPY);
    if(!IsRectEmpty(&crop)){
        BitBlt(frame.dc,crop.left,crop.top,crop.right-crop.left,crop.bottom-crop.top,snapshot.dc,crop.left,crop.top,SRCCOPY);
        if(tool)render(frame.dc,0,0);
        drawBorder();
    }
    toolbar(true);
    if(palette)drawPalette();
    // Mouse capture means a drag, which may cross the dock.
    if(!tool && !moving && (GetCapture()==overlay || !toolbar(false)))drawLens(monitorAtCursor());
    if(!IsWindowVisible(overlay)){ShowWindow(overlay,SW_SHOW);SetForegroundWindow(overlay);}
    InvalidateRect(overlay,nullptr,FALSE);UpdateWindow(overlay);
}
extern "C" int bs_event(){
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        if(palette && (msg.message==WM_RBUTTONDOWN || (msg.message==WM_KEYDOWN && (msg.wParam==VK_ESCAPE || msg.wParam==VK_RETURN)))){
            // Only the palette closes, so the drawing is never lost to a stray Esc.
            if(picking){picking=0;ReleaseCapture();saveInk();}
            palette=false;return 0;
        }
        if(palette && msg.message==WM_KEYDOWN && msg.wParam>=VK_LEFT && msg.wParam<=VK_DOWN){
            const int steps[]={-1,-swatchColumns,1,swatchColumns};
            swatchAt=(swatchAt+steps[msg.wParam-VK_LEFT]+swatchCount)%swatchCount;
            setInk(swatch(swatchAt));saveInk();return 0;
        }
        if(msg.message==WM_KEYDOWN){
            if(msg.wParam=='C' && GetKeyState(VK_CONTROL)<0)return 13;
            return int(msg.wParam);
        }
        if(msg.message==WM_RBUTTONDOWN)return 27;
        if(msg.message==WM_MOUSEMOVE || msg.message==WM_LBUTTONDOWN || msg.message==WM_LBUTTONUP){
            cursor={GET_X_LPARAM(msg.lParam),GET_Y_LPARAM(msg.lParam)};
            if(moving){
                if(msg.message==WM_MOUSEMOVE){findMonitor();moveDock();}
                if(msg.message==WM_LBUTTONUP){moving=false;ReleaseCapture();saveDock();}
                return 0;
            }
            if(picking){
                palettePick();
                if(msg.message==WM_LBUTTONUP){picking=0;ReleaseCapture();saveInk();}
                return 0;
            }
            if(msg.message==WM_LBUTTONDOWN){
                int hit=toolbar(false);
                if(palette){
                    RECT box=palettePlace();
                    if(PtInRect(&box,cursor)){palettePress();if(picking)SetCapture(overlay);return 0;}
                    palette=false;
                    if(!hit||hit==67)return 0;
                }
                if(hit==-2){moving=true;SetCapture(overlay);return 0;}
                if(hit)return hit;
                if(tool && !PtInRect(&crop,cursor))continue;
                SetCapture(overlay);
                return 256;
            }
            if(msg.message==WM_LBUTTONUP){
                if(GetCapture()!=overlay)continue;
                ReleaseCapture();return 258;
            }
            return 257;
        }
        DispatchMessageW(&msg);
    }
    return 27;
}
extern "C" void bs_toggle(){hidden=!hidden;palette=false;}
extern "C" void bs_palette(){palette=!palette;}
extern "C" void bs_draw(int phase){
    if(!phase)strokes.push_back({tool,ink,weight,{cursor}});
    else if(!strokes.empty()){
        auto& pts=strokes.back().points;
        if(pts.back().x!=cursor.x || pts.back().y!=cursor.y){
            if(tool!=1 && pts.size()>1)pts.back()=cursor;
            else pts.push_back(cursor);
        }
    }
}
extern "C" void bs_undo(){if(!strokes.empty())strokes.pop_back();}
extern "C" void bs_close(){
    DestroyWindow(overlay);GdiplusShutdown(token);
    if(updateDue())startUpdater();
}

namespace {
bool owned(const wchar_t* name){
    const wchar_t* pattern=L"Bloodshot-00000000-000000-000.png";
    for(;*pattern;++pattern,++name)
        if(*pattern=='0'?(*name<'0'||*name>'9'):*name!=*pattern)return false;
    return !*name;
}
void prune(const std::wstring& folder,size_t limit){
    WIN32_FIND_DATAW item{};
    HANDLE search=FindFirstFileW((folder+L"Bloodshot-*.png").c_str(),&item);
    if(search==INVALID_HANDLE_VALUE)return;
    std::vector<std::wstring> names;
    do {
        if(!(item.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&owned(item.cFileName))
            names.emplace_back(item.cFileName);
    }while(FindNextFileW(search,&item));
    FindClose(search);
    std::sort(names.begin(),names.end());
    for(size_t i=limit;i<names.size();++i)
        DeleteFileW((folder+names[i-limit]).c_str());
}
bool savePng(HBITMAP image,const std::wstring& folder,int limit){
    SYSTEMTIME t;GetLocalTime(&t);
    wchar_t name[64];
    swprintf_s(name,L"Bloodshot-%04u%02u%02u-%02u%02u%02u-%03u.png",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    std::wstring file=folder+name;
    std::wstring temp=file+L".tmp";
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    Bitmap bitmap(image,nullptr);
    if(bitmap.Save(temp.c_str(),&png,nullptr)!=Ok || !MoveFileW(temp.c_str(),file.c_str())){
        DeleteFileW(temp.c_str());return false;
    }
    prune(folder,limit);
    return true;
}
bool copyImage(Surface& image){
    for(int i=0;i<10;++i){
        if(OpenClipboard(overlay)){
            bool ok=EmptyClipboard() && SetClipboardData(CF_BITMAP,image.bmp);
            if(ok)image.bmp=nullptr;
            CloseClipboard();return ok;
        }
        Sleep(20);
    }
    return false;
}
}
extern "C" int bs_save(int limit){
    Surface output;
    int width=crop.right-crop.left,height=crop.bottom-crop.top;
    if(!output.create(snapshot.dc,width,height)||
       !BitBlt(output.dc,0,0,width,height,snapshot.dc,crop.left,crop.top,SRCCOPY)){
        MessageBoxW(overlay,L"Capture failed. Try another selection.",L"Bloodshot",MB_ICONERROR);return 0;
    }
    render(output.dc,crop.left,crop.top);
    SelectObject(output.dc,output.prior);output.prior=nullptr;
    PWSTR path=nullptr;
    bool saved=false;
    if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Pictures,KF_FLAG_CREATE,nullptr,&path))){
        std::wstring folder=std::wstring(path)+L"\\Bloodshot";
        CoTaskMemFree(path);
        if(CreateDirectoryW(folder.c_str(),nullptr)||GetLastError()==ERROR_ALREADY_EXISTS)
            saved=savePng(output.bmp,folder+L"\\",limit);
    }
    bool copied=copyImage(output);
    if(!saved || !copied)MessageBoxW(overlay,saved?L"PNG saved. Clipboard unavailable.":copied?L"Copied. Could not save to Pictures\\Bloodshot.":L"Could not copy or save. Try again.",L"Bloodshot",MB_ICONWARNING);
    return copied||saved;
}

