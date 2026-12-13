#include "radial/viewport.hpp"
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <array>
using radial::visual::Viewport;
int main(){int passed=0;auto check=[&](bool b){if(!b)throw std::runtime_error("La cámara salió del contenido relevante");++passed;};
    try{for(auto dimensions:{std::array<double,4>{900,600,1100,700},std::array<double,4>{700,500,2100,1900},std::array<double,4>{1500,900,1000,600}}){
        auto [cw,ch,sw,sh]=dimensions;Viewport v;v.constrain(cw,ch,sw,sh);auto x=v.x,y=v.y;
        v.move(100000,-100000,cw,ch,sw,sh);check(std::abs(v.x-x)<1e-10&&std::abs(v.y-y)<1e-10);
        v.zoomAt(.01,300,250,cw,ch,sw,sh);check(v.zoom==1);
        for(auto z:{1.,1.1,2.,4.,8.})for(double dx:{-1e6,0.,1e6})for(double dy:{-1e6,0.,1e6}){
            v.zoom=z;v.x=dx;v.y=dy;v.constrain(cw,ch,sw,sh);double scale=Viewport::fit(cw,ch,sw,sh)*v.zoom;
            if(sw*scale>cw){check(v.x<=1e-10);check(v.x+sw*scale>=cw-1e-10);}else check(std::abs(v.x-(cw-sw*scale)/2)<1e-10);
            if(sh*scale>ch){check(v.y<=1e-10);check(v.y+sh*scale>=ch-1e-10);}else check(std::abs(v.y-(ch-sh*scale)/2)<1e-10);
        }
        v.zoom=1;v.constrain(cw,ch,sw,sh);v.zoomAt(100,300,200,cw,ch,sw,sh);check(v.zoom==8.);v.zoomAt(.0001,300,200,cw,ch,sw,sh);check(v.zoom==1.);
    }
    std::cout<<"Vista: "<<passed<<" comprobaciones de limites aprobadas\n";return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
