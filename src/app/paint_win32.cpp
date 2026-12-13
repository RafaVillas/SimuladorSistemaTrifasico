#include "app_win32.hpp"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <cmath>
namespace gui {
std::wstring wide(const std::string& s) {
    if(s.empty()) return {};
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,s.data(),static_cast<int>(s.size()),nullptr,0);
    if(!n) return L"Texto UTF-8 inválido";
    std::wstring out(n,L' '); MultiByteToWideChar(CP_UTF8,0,s.data(),static_cast<int>(s.size()),out.data(),n); return out;
}
std::string utf8(const std::wstring& s) {
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),static_cast<int>(s.size()),nullptr,0,nullptr,nullptr);
    std::string out(n,' ');WideCharToMultiByte(CP_UTF8,0,s.data(),static_cast<int>(s.size()),out.data(),n,nullptr,nullptr);return out;
}
std::wstring format(double x,int decimals) {
    if(!std::isfinite(x))return L"no definido";
    std::wostringstream out;out<<std::fixed<<std::setprecision(decimals)<<x;return out.str();
}
std::wstring powerText(radial::Complex s) {return format(s.real()/1000.)+L" kW  "+(s.imag()<0?L"−":L"+")+format(std::abs(s.imag())/1000.)+L"j kvar";}
static Gdiplus::Color color(const std::string& hex) {
    if(hex=="none"||hex.empty())return Gdiplus::Color(0,0,0,0);
    if(hex=="white")return Gdiplus::Color(255,255,255,255);
    if(hex=="black")return Gdiplus::Color(255,0,0,0);
    unsigned c=0x334155;try{c=std::stoul(hex.substr(hex[0]=='#'?1:0),nullptr,16);}catch(...){}
    return Gdiplus::Color(255,(c>>16)&255,(c>>8)&255,c&255);
}
void paintScene(HDC dc,const radial::visual::Scene& scene,int w,int h,double zoom,double px,double py) {
    using namespace Gdiplus;Graphics g(dc);g.Clear(Color(255,255,255));
    g.SetSmoothingMode(SmoothingModeAntiAlias);g.SetTextRenderingHint(TextRenderingHintClearTypeGridFit);
    // Native and SVG exporters consume the same logical coordinates and vectors.
    double scale=std::min(w/scene.width,h/scene.height)*zoom;
    g.TranslateTransform(static_cast<REAL>(px),static_cast<REAL>(py));
    g.ScaleTransform(static_cast<REAL>(scale),static_cast<REAL>(scale));
    for(const auto& p:scene.items) {
        Pen pen(color(p.color),static_cast<REAL>(p.width));
        if(p.dashed)pen.SetDashStyle(DashStyleDash);
        SolidBrush fill(color(p.fill)),ink(color(p.color));
        std::vector<PointF> v;for(auto q:p.points)v.emplace_back(static_cast<REAL>(q.x),static_cast<REAL>(q.y));
        using K=radial::visual::Primitive::Kind;
        if(p.kind==K::Line&&v.size()>=2)g.DrawLine(&pen,v[0],v[1]);
        else if(p.kind==K::Polyline&&v.size()>1)g.DrawLines(&pen,v.data(),static_cast<INT>(v.size()));
        else if(p.kind==K::Polygon&&v.size()>2){if(p.fill!="none")g.FillPolygon(&fill,v.data(),static_cast<INT>(v.size()));g.DrawPolygon(&pen,v.data(),static_cast<INT>(v.size()));}
        else if(p.kind==K::Rect&&v.size()>1){RectF r(v[0].X,v[0].Y,v[1].X-v[0].X,v[1].Y-v[0].Y);if(p.fill!="none")g.FillRectangle(&fill,r);g.DrawRectangle(&pen,r);}
        else if(p.kind==K::Circle&&!v.empty()){REAL r=static_cast<REAL>(p.radius);if(p.fill!="none")g.FillEllipse(&fill,v[0].X-r,v[0].Y-r,2*r,2*r);g.DrawEllipse(&pen,v[0].X-r,v[0].Y-r,2*r,2*r);}
        else if(p.kind==K::Text&&!v.empty()) {
            Font font(L"Segoe UI",static_cast<REAL>(p.fontSize),FontStyleRegular,UnitPixel);
            StringFormat fmt;fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsMeasureTrailingSpaces);
            auto txt=wide(p.text);RectF measured;
            g.MeasureString(txt.c_str(),static_cast<INT>(txt.size()),&font,PointF(0,0),&fmt,&measured);
            REAL x=v[0].X;if(p.anchor=="middle")x-=measured.Width/2;else if(p.anchor=="end")x-=measured.Width;
            // Scene coordinates specify a baseline, independent of output target.
            PointF start(x,v[0].Y-static_cast<REAL>(p.fontSize)*1.03f);
            g.DrawString(txt.c_str(),static_cast<INT>(txt.size()),&font,start,&fmt,&ink);
        }
    }
}
bool saveWindowBmp(HWND hwnd,const std::filesystem::path& path) {
    RECT rc;GetClientRect(hwnd,&rc);int w=rc.right,h=rc.bottom;
    HDC screen=GetDC(hwnd),mem=CreateCompatibleDC(screen);
    BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;
    info.bmiHeader.biPlanes=1;info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;void* bits=nullptr;
    HBITMAP bmp=CreateDIBSection(screen,&info,DIB_RGB_COLORS,&bits,nullptr,0);auto old=SelectObject(mem,bmp);
    FillRect(mem,&rc,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    // WM_PRINT expects a window DC; offset it so the output starts at client 0,0.
    POINT origin{0,0};ClientToScreen(hwnd,&origin);RECT outer;GetWindowRect(hwnd,&outer);
    SetViewportOrgEx(mem,outer.left-origin.x,outer.top-origin.y,nullptr);
    SendMessageW(hwnd,WM_PRINT,reinterpret_cast<WPARAM>(mem),PRF_CLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
    SetViewportOrgEx(mem,0,0,nullptr);
    BITMAPFILEHEADER header{};header.bfType=0x4D42;header.bfOffBits=sizeof(header)+sizeof(BITMAPINFOHEADER);
    header.bfSize=header.bfOffBits+w*h*4;
    std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<char*>(&header),sizeof(header));
    out.write(reinterpret_cast<char*>(&info.bmiHeader),sizeof(BITMAPINFOHEADER));out.write(static_cast<char*>(bits),w*h*4);
    bool ok=out.good();SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);ReleaseDC(hwnd,screen);return ok;
}
}
