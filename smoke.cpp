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
    std::wstring id=L"RedhandedTest-"+std::to_wstring(GetCurrentProcessId());
    std::wstring folder=std::wstring(temp)+id+L"\\",oldFolder=std::wstring(temp)+id+L"-old";
    assert(CreateDirectoryW(oldFolder.c_str(),nullptr));
    adoptShots(oldFolder,std::wstring(temp)+id);
    assert(GetFileAttributesW(oldFolder.c_str())==INVALID_FILE_ATTRIBUTES);
    std::wstring key=L"Software\\"+id,oldKey=key+L"-old";
    DWORD kept=7,size=sizeof(kept);
    RegSetKeyValueW(HKEY_CURRENT_USER,oldKey.c_str(),L"Ink",REG_DWORD,&kept,size);
    adoptSettings(oldKey.c_str(),id.c_str());kept=0;
    RegGetValueW(HKEY_CURRENT_USER,key.c_str(),L"Ink",RRF_RT_REG_DWORD,nullptr,&kept,&size);
    RegDeleteTreeW(HKEY_CURRENT_USER,oldKey.c_str());RegDeleteTreeW(HKEY_CURRENT_USER,key.c_str());
    assert(kept==7);
    auto touch=[&](std::wstring name){
        HANDLE file=CreateFileW((folder+name).c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,0,nullptr);
        assert(file!=INVALID_HANDLE_VALUE);CloseHandle(file);
    };
    touch(L"Redhanded-other.png");
    touch(L"Redhanded-20000101-000000-000.png");
    touch(L"Bloodshot-20000102-000000-000.png");
    prune(folder,1);
    assert(GetFileAttributesW((folder+L"Bloodshot-20000102-000000-000.png").c_str())!=INVALID_FILE_ATTRIBUTES);
    assert(savePng(out.bmp,folder,1));
    assert(GetFileAttributesW((folder+L"Bloodshot-20000102-000000-000.png").c_str())==INVALID_FILE_ATTRIBUTES);
    assert(GetFileAttributesW((folder+L"Redhanded-20000101-000000-000.png").c_str())==INVALID_FILE_ATTRIBUTES);
    assert(DeleteFileW((folder+L"Redhanded-other.png").c_str()));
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
    {
        PatBlt(frame.dc,200,200,100,40,BLACKNESS);
        Graphics g(frame.dc);
        text(g,L"Copy",{200,200,300,240},0xffff0000);
        int left=0,right=0;
        for(int y=200;y<240;++y)for(int x=200;x<300;++x)if(COLORREF c=GetPixel(frame.dc,x,y)){
            assert(!GetGValue(c) && !GetBValue(c));++(x<250?left:right);
        }
        assert(left>10 && right>10);
    }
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
    Wav wav;shutter(wav);
    auto peak=[&](int from,int to){int most=0;for(int i=from;i<to;++i)most=std::max(most,std::abs(int(wav.samples[i])));return most;};
    static_assert(sizeof(Wav)==44+sizeof(wav.samples));
    assert(peak(0,400)>4000 && peak(3528,4400)>8000 && peak(0,13230)<32767 && peak(12000,13230)<50);
    GdiplusShutdown(token);
    puts("PNG, crop, drawing, undo, dock, magnifier, palette, shutter and retention passed");
}
