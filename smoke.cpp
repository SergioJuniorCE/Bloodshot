#include "desktop.cpp"
#include <cassert>
int main(){
    GdiplusStartupInput input;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    HDC screen=GetDC(nullptr);
    Surface out;
    assert(out.create(screen,100,60));
    ReleaseDC(nullptr,screen);
    PatBlt(out.dc,0,0,100,60,WHITENESS);
    crop={20,30,120,90};weight=4;
    for(tool=1;tool<=5;++tool){
        cursor={30,30+tool*9};bs_draw(0);
        cursor={100,34+tool*9};bs_draw(2);
    }
    bs_undo();assert(strokes.size()==4);
    render(out.dc,20,30);
    assert(GetPixel(out.dc,10,9)!=RGB(255,255,255));
    SelectObject(out.dc,out.prior);out.prior=nullptr;
    wchar_t temp[MAX_PATH];GetTempPathW(MAX_PATH,temp);
    std::wstring folder=std::wstring(temp)+L"BloodshotTest-"+std::to_wstring(GetCurrentProcessId())+L"\\";
    assert(CreateDirectoryW(folder.c_str(),nullptr));
    auto touch=[&](std::wstring name){
        HANDLE file=CreateFileW((folder+name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
        assert(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    };
    touch(L"Bloodshot-other.png");
    touch(L"Bloodshot-20000101-000000-000.png");
    assert(savePng(out.bmp,folder,1));
    assert(GetFileAttributesW((folder+L"Bloodshot-20000101-000000-000.png").c_str())==INVALID_FILE_ATTRIBUTES);
    assert(DeleteFileW((folder+L"Bloodshot-other.png").c_str()));
    WIN32_FIND_DATAW data{};
    HANDLE found=FindFirstFileW((folder+L"*.png").c_str(),&data);
    assert(found!=INVALID_HANDLE_VALUE);FindClose(found);
    auto file=folder+data.cFileName;
    {
        Bitmap result(file.c_str());
        assert(result.GetWidth()==100 && result.GetHeight()==60);
        Color pixel;result.GetPixel(10,9,&pixel);
        assert(pixel.GetRed()>220 && pixel.GetGreen()<130 && pixel.GetAlpha()==255);
    }
    DeleteFileW(file.c_str());RemoveDirectoryW(folder.c_str());
    mon={100,50,2020,1130};
    auto dropAt=[](int x,int y){cursor={x,y};moveDock();return dock.side;};
    for(int t:{0,1}){
        tool=t;
        assert(dropAt(900,60)==Top && bar.top==mon.top && bar.left-mon.left==mon.right-bar.right);
        assert(dropAt(2010,600)==Right && bar.right==mon.right && bar.bottom-bar.top>bar.right-bar.left);
        assert(dropAt(900,1120)==Bottom && bar.bottom==mon.bottom && grip.bottom==bar.top);
        assert(dropAt(110,600)==Left && bar.left==mon.left && grip.left==bar.right);
        assert(dropAt(900,600)==Free && toolbar(false)==-2);
        assert(dropAt(200,600)==Free && bar.left>=mon.left);
    }
    for(int side:{Top,Right,Bottom,Left,Free}){
        dock.side=side;layout();
        cursor={bar.left+20,bar.top+20};assert(toolbar(false)==83);
        cursor={bar.right-20,bar.bottom-20};assert(toolbar(false)==13);
        cursor={bar.left-40,bar.top-40};assert(toolbar(false)==0);
    }
    RECT area{100,50,2020,1130};
    for(POINT at:{POINT{100,50},POINT{2019,50},POINT{100,1129},POINT{2019,1129},POINT{1000,600}}){
        cursor=at;RECT lens=lensPlace(area);
        assert(lens.left>=area.left && lens.right<=area.right && lens.top>=area.top && lens.bottom+px(36)<=area.bottom);
        assert(!PtInRect(&lens,cursor));
    }
    screen=GetDC(nullptr);w=h=400;
    assert(snapshot.create(screen,w,h) && frame.create(screen,w,h));
    ReleaseDC(nullptr,screen);
    PatBlt(snapshot.dc,0,0,w,h,WHITENESS);
    SetPixel(snapshot.dc,0,0,RGB(0,200,0));
    cursor={0,0};crop={0,0,120,80};RECT all{0,0,w,h};
    drawLens(all);
    RECT lens=lensPlace(all);
    int middle=(lens.right-lens.left)/2;
    assert(GetPixel(frame.dc,lens.left+middle,lens.top+middle)==RGB(0,200,0));
    assert(GetPixel(frame.dc,lens.left+middle+px(8)*2,lens.top+middle)==RGB(255,255,255));
    assert(GetPixel(frame.dc,lens.left+middle-px(8)*2,lens.top+middle)==RGB(0,0,0));
    auto selected=[](RECT want){return EqualRect(&crop,&want)!=0;};
    cursor={399,399};assert(bs_select(0,0,0) && selected({0,0,400,400}));
    cursor={0,0};assert(bs_select(0,399,399) && selected({0,0,400,400}));
    cursor={20,30};assert(bs_select(0,10,10) && selected({10,10,21,31}));
    PatBlt(frame.dc,0,0,w,h,WHITENESS);
    crop={50,50,100,100};setInk(0xffffbb23);drawBorder();
    assert(GetPixel(frame.dc,49,70)==RGB(0xff,0xbb,0x23) && GetPixel(frame.dc,101,70)==RGB(0xff,0xbb,0x23));
    assert(GetPixel(frame.dc,50,70)==RGB(255,255,255) && GetPixel(frame.dc,47,70)==RGB(0,0,0));
    setInk(0xff171820);drawBorder();
    assert(GetPixel(frame.dc,49,70)==RGB(0x17,0x18,0x20) && GetPixel(frame.dc,47,70)==RGB(255,255,255));
    for(int i=0;i<swatchCount;++i){setInk(swatch(i));assert(fromHsv(hue,sat,val)==swatch(i));}
    tool=1;mon={0,0,1366,768};
    auto press=[](int x,int y){cursor={x,y};picking=0;palette=true;palettePress();};
    for(int side:{Top,Right,Bottom,Left,Free}){
        dock={side,700,400};layout();
        RECT box=palettePlace(),both;
        assert(!IntersectRect(&both,&box,&bar) && !IntersectRect(&both,&box,&grip));
        assert(box.left>=mon.left && box.right<=mon.right && box.top>=mon.top && box.bottom<=mon.bottom);
    }
    RECT wheel=wheelPlace(),slider=sliderPlace();
    setInk(0xff171820);
    press(wheel.right-1,(wheel.top+wheel.bottom)/2);
    assert(picking==1 && (ink>>16&255)==255 && (ink&255)<8);
    press((wheel.left+wheel.right)/2,(wheel.top+wheel.bottom)/2);assert(ink==0xffffffff);
    press(slider.left+4,(slider.top+slider.bottom)/2);
    assert(picking==2 && (ink&255)>120 && (ink&255)<136);
    picking=0;
    assert(newer("v0.10.0","0.9.9") && newer("v1.0.0","0.9.9") && newer("v0.2.1","0.2.0"));
    assert(!newer("v0.2.0","0.2.0") && !newer("v0.1.9","0.2.0") && !newer("","0.2.0") && !newer("nightly","0.2.0"));
    std::string json=R"({"body":"\"tag_name\":\"v9.9.9\"","tag_name":"v0.3.0"})";
    assert(field(json,"tag_name")=="v0.3.0" && field(json,"digest").empty());
    assert(sha256("abc")=="ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    std::wstring exe=std::wstring(temp)+L"BloodshotTest-"+std::to_wstring(GetCurrentProcessId())+L".exe";
    auto content=[](const std::wstring& name){
        char text[16]{};DWORD got=0;
        HANDLE file=CreateFileW(name.c_str(),GENERIC_READ,0,nullptr,OPEN_EXISTING,0,nullptr);
        if(file!=INVALID_HANDLE_VALUE){ReadFile(file,text,15,&got,nullptr);CloseHandle(file);}
        return std::string(text,got);
    };
    assert(!swapExe(exe,"new") && content(exe+L".new").empty());
    HANDLE original=CreateFileW(exe.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
    DWORD wrote;WriteFile(original,"old",3,&wrote,nullptr);CloseHandle(original);
    assert(swapExe(exe,"new") && content(exe)=="new" && content(exe+L".old")=="old");
    DeleteFileW(exe.c_str());DeleteFileW((exe+L".old").c_str());
    GdiplusShutdown(token);
    puts("PNG, crop, drawing, undo, dock, magnifier, palette, updater and retention passed");
}
