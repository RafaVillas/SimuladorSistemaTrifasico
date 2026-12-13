#include "radial/visual.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace radial::visual {
namespace {
std::string esc(const std::string& input) {
    std::string out;
    for (char c : input) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        default: out += c;
        }
    }
    return out;
}
}

void line(Scene& s, Point a, Point b, const std::string& color, double w, bool dash, const std::string& id) {
    Primitive p; p.kind=Primitive::Kind::Line; p.points={a,b}; p.color=color;p.width=w;p.dashed=dash;p.id=id;
    s.items.push_back(std::move(p));
}
void polyline(Scene& s, const std::vector<Point>& points, const std::string& color, double w, bool dash, const std::string& id) {
    Primitive p;p.kind=Primitive::Kind::Polyline;p.points=points;p.color=color;p.width=w;p.dashed=dash;p.id=id;
    s.items.push_back(std::move(p));
}
void text(Scene& s, Point position, const std::string& value,const std::string& color,double size,const std::string& anchor,const std::string& id) {
    Primitive p;p.kind=Primitive::Kind::Text;p.points={position};p.text=value;p.color=color;p.fontSize=size;p.anchor=anchor;p.id=id;
    s.items.push_back(std::move(p));
}
void circle(Scene& s, Point center,double radius,const std::string& color,const std::string& fill,const std::string& id) {
    Primitive p;p.kind=Primitive::Kind::Circle;p.points={center};p.radius=radius;p.color=color;p.fill=fill;p.id=id;
    s.items.push_back(std::move(p));
}
void rectangle(Scene& s,Point a,Point b,const std::string& color,const std::string& fill,double w,const std::string& id) {
    Primitive p;p.kind=Primitive::Kind::Rect;p.points={a,b};p.color=color;p.fill=fill;p.width=w;p.id=id;
    s.items.push_back(std::move(p));
}
void arrow(Scene& s,Point a,Point b,const std::string& color,double w,bool dashed,const std::string& id) {
    line(s,a,b,color,w,dashed,id);
    double dx=b.x-a.x,dy=b.y-a.y,len=std::hypot(dx,dy);
    if(len<.1)return;
    double size=std::min(9.,len*.4),ux=dx/len,uy=dy/len;
    Primitive p;p.kind=Primitive::Kind::Polygon;p.color=color;p.fill=color;p.width=.8;
    p.points={b,{b.x-size*ux+size*.42*uy,b.y-size*uy-size*.42*ux},
                {b.x-size*ux-size*.42*uy,b.y-size*uy+size*.42*ux}};
    p.id=id.empty()?"":id+":tip";s.items.push_back(std::move(p));
}

std::string viewName(View view) {
    switch(view) {
    case View::Circuit:return "Circuito construido";
    case View::VoltageChain:return "Tensiones y caídas punta–cola";
    case View::PhaseLine:return "Relación fase–neutro / fase–fase";
    case View::Current:return "Corrientes de línea y de rama";
    case View::Power:return "Potencia compleja y compensación";
    case View::Profile:return "Perfil longitudinal de tensión";
    default:return "Resultados y comprobaciones";
    }
}

Scene makeScene(View view,const Solution& sol,const PlotOptions& options,double width,double height,const Solution* comparison) {
    width=std::max(width,700.);height=std::max(height,560.);
    if(view==View::Circuit)return circuitScene(sol,options,width,height);
    return chartScene(view,sol,options,width,height,comparison);
}

std::string exportSvg(const Scene& s) {
    std::ostringstream out;out<<std::setprecision(10);
    out<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<s.width<<"\" height=\""<<s.height
       <<"\" viewBox=\"0 0 "<<s.width<<" "<<s.height<<"\" role=\"img\" aria-label=\"Gráfico de resultados eléctricos RMS\">\n";
    out<<"<rect width=\"100%\" height=\"100%\" fill=\"white\"/><g font-family=\"Segoe UI,Arial,sans-serif\">\n";
    for(const auto& p:s.items) {
        if(p.points.empty())continue;
        const auto& a=p.points[0];
        std::string attrs=" stroke=\""+esc(p.color)+"\" fill=\""+esc(p.fill)+"\" stroke-width=\""+std::to_string(p.width)+"\"";
        if(p.dashed)attrs+=" stroke-dasharray=\"6 4\"";
        if(!p.id.empty())attrs+=" data-id=\""+esc(p.id)+"\"";
        switch(p.kind) {
        case Primitive::Kind::Line:
            if(p.points.size()<2)break;
            out<<"<line x1=\""<<a.x<<"\" y1=\""<<a.y<<"\" x2=\""<<p.points[1].x<<"\" y2=\""<<p.points[1].y<<"\""<<attrs<<"/>\n";break;
        case Primitive::Kind::Polyline:
        case Primitive::Kind::Polygon:
            out<<(p.kind==Primitive::Kind::Polygon?"<polygon points=\"":"<polyline points=\"");
            for(auto point:p.points)out<<point.x<<","<<point.y<<" ";
            out<<"\""<<attrs<<"/>\n";break;
        case Primitive::Kind::Rect:
            if(p.points.size()<2)break;
            out<<"<rect x=\""<<a.x<<"\" y=\""<<a.y<<"\" width=\""<<p.points[1].x-a.x<<"\" height=\""<<p.points[1].y-a.y<<"\""<<attrs<<"/>\n";break;
        case Primitive::Kind::Circle:
            out<<"<circle cx=\""<<a.x<<"\" cy=\""<<a.y<<"\" r=\""<<p.radius<<"\""<<attrs<<"/>\n";break;
        case Primitive::Kind::Text:
            out<<"<text x=\""<<a.x<<"\" y=\""<<a.y<<"\" font-size=\""<<p.fontSize<<"\" fill=\""<<esc(p.color)<<"\" text-anchor=\""<<esc(p.anchor)<<"\"";
            if(!p.id.empty())out<<" data-id=\""<<esc(p.id)<<"\"";
            out<<">"<<esc(p.text)<<"</text>\n";break;
        }
    }
    out<<"</g><metadata>";
    for(const auto& v:s.vectors)
        out<<esc(v.id)<<": "<<esc(v.label)<<"; origin=("<<v.origin.real()<<","<<v.origin.imag()<<"); delta=("<<v.delta.real()<<","<<v.delta.imag()<<") "<<esc(v.unit)<<"; ";
    out<<"</metadata></svg>\n";return out.str();
}
} // namespace radial::visual
