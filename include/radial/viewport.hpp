#pragma once
// Geometría de la cámara; independiente del circuito y de Windows.
#include <algorithm>
#include <cmath>
namespace radial::visual {
struct Viewport {
    double zoom{1}, x{}, y{};
    static double fit(double cw,double ch,double sw,double sh) {
        return std::min(std::max(1.,cw)/std::max(1.,sw),std::max(1.,ch)/std::max(1.,sh));
    }
    void constrain(double cw,double ch,double sw,double sh) {
        zoom=std::clamp(std::isfinite(zoom)?zoom:1.,1.,8.);
        const double scale=fit(cw,ch,sw,sh)*zoom,w=sw*scale,h=sh*scale;
        if(!std::isfinite(x))x=0;
        if(!std::isfinite(y))y=0;
        // A dimension that fits stays centred. Neither outer edge can be
        // dragged into the viewport to expose empty space outside the scene.
        x=w<=cw?(cw-w)/2:std::clamp(x,cw-w,0.);
        y=h<=ch?(ch-h)/2:std::clamp(y,ch-h,0.);
    }
    void zoomAt(double multiplier,double cursorX,double cursorY,double cw,double ch,double sw,double sh) {
        constrain(cw,ch,sw,sh);double previousScale=fit(cw,ch,sw,sh)*zoom;
        double localX=(cursorX-x)/previousScale,localY=(cursorY-y)/previousScale;
        zoom=std::clamp(zoom*multiplier,1.,8.);double scale=fit(cw,ch,sw,sh)*zoom;
        x=cursorX-localX*scale;y=cursorY-localY*scale;constrain(cw,ch,sw,sh);
    }
    void move(double dx,double dy,double cw,double ch,double sw,double sh) {
        if(zoom>1){x+=dx;y+=dy;}constrain(cw,ch,sw,sh);
    }
};
}
