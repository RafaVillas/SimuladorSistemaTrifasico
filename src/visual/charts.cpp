#include "radial/visual.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <limits>
#include <numeric>
#include <optional>
#include <sstream>

namespace radial::visual {
namespace {
constexpr double pi=3.14159265358979323846;
constexpr const char* red="#c5443e";
constexpr const char* green="#278154";
constexpr const char* blue="#326bb0";
constexpr const char* orange="#d07d18";
constexpr const char* purple="#8656a3";
constexpr const char* teal="#14818a";
constexpr const char* gray="#68727e";
const std::array<std::string,3> phases={"a","b","c"};
std::string phaseColor(const std::string& p){if(p=="a"||p=="ab")return red;if(p=="b"||p=="bc")return green;if(p=="c"||p=="ca")return blue;return gray;}
std::string fmt(double value,int precision=4){std::ostringstream out;out<<std::setprecision(precision)<<value;return out.str();}
std::string phasor(Complex z,const std::string& unit){return fmt(std::abs(z))+" ∠"+fmt(std::arg(z)*180/pi,4)+"° "+unit;}
Complex sum(const std::map<std::string,Complex>& powers){Complex value{};for(auto& [key,p]:powers)value+=p;return value;}
std::string shorten(const std::string& s,std::size_t n=35){return s.size()>n?s.substr(0,n-2)+"…":s;}
std::optional<Complex> referenceAt(const Solution& s,int bus,const std::string& reference){
    if(reference=="source"||reference=="ll")return s.voltages.at("0:n");
    std::string id=reference=="local"?std::to_string(bus)+":n":reference+":n";
    auto it=s.voltages.find(id);if(it==s.voltages.end())return {};return it->second;
}
std::optional<Complex> phaseAt(const Solution& s,int bus,const std::string& p,const std::string& ref){
    auto r=referenceAt(s,bus,ref);auto i=s.voltages.find(std::to_string(bus)+":"+p);
    if(!r||i==s.voltages.end())return {};
    return i->second-*r;
}
std::string referenceLabel(const std::string& ref){
    if(ref=="local")return "neutro físico local N";
    if(ref=="ll")return "diferencias entre fases";
    if(ref=="source")return "neutro n₀ de la fuente";
    return "estrella individual "+ref;
}

struct Plane {
    Scene& scene;
    double left{},top{},right{},bottom{},xmin{},xmax{},ymin{},ymax{};
    double rotation{};
    Plane(Scene& s,const std::vector<Complex>& values,double l,double t,double r,double b,double angle=0)
        :scene(s),left(l),top(t),right(r),bottom(b),rotation(angle){
        xmin=ymin=std::numeric_limits<double>::infinity();xmax=ymax=-xmin;
        for(auto v:values){v*=std::polar(1.,angle*pi/180);xmin=std::min(xmin,v.real());xmax=std::max(xmax,v.real());ymin=std::min(ymin,v.imag());ymax=std::max(ymax,v.imag());}
        if(values.empty()){xmin=ymin=-1;xmax=ymax=1;}
        double span=std::max({xmax-xmin,ymax-ymin,1e-9});
        if(span<1e-8){span=1.;xmin=ymin=-.5;xmax=ymax=.5;}
        double centerX=(xmin+xmax)/2,centerY=(ymin+ymax)/2;
        double scale=std::max(span*.10,std::max((xmax-xmin)/(right-left),(ymax-ymin)/(bottom-top))*30.);
        xmin-=scale;xmax+=scale;ymin-=scale;ymax+=scale;
        double step=std::max((xmax-xmin)/(right-left),(ymax-ymin)/(bottom-top));
        xmin=centerX-(right-left)*step/2;xmax=centerX+(right-left)*step/2;
        ymin=centerY-(bottom-top)*step/2;ymax=centerY+(bottom-top)*step/2;
    }
    Point at(Complex value)const{
        value*=std::polar(1.,rotation*pi/180);
        return {left+(value.real()-xmin)/(xmax-xmin)*(right-left),bottom-(value.imag()-ymin)/(ymax-ymin)*(bottom-top)};
    }
    Point raw(double x,double y)const{return {left+(x-xmin)/(xmax-xmin)*(right-left),bottom-(y-ymin)/(ymax-ymin)*(bottom-top)};}
    void axes(const std::string& unit,bool mini=false){
        rectangle(scene,{left,top},{right,bottom},"#c6cdd4","white",1);
        for(int k=0;k<=4;++k){
            double x=xmin+(xmax-xmin)*k/4,y=ymin+(ymax-ymin)*k/4;
            Point xp=raw(x,0),yp=raw(0,y);
            line(scene,{xp.x,top},{xp.x,bottom},"#e3e8ed",1);
            line(scene,{left,yp.y},{right,yp.y},"#e3e8ed",1);
            if(!mini){text(scene,{xp.x,bottom+21},fmt(x,3),gray,11,"middle");text(scene,{left-8,yp.y+4},fmt(y,3),gray,11,"end");}
        }
        if(xmin<=0&&xmax>=0){auto p=raw(0,0);line(scene,{p.x,top},{p.x,bottom},"#88929c",1.3);}
        if(ymin<=0&&ymax>=0){auto p=raw(0,0);line(scene,{left,p.y},{right,p.y},"#88929c",1.3);}
        if(!mini){text(scene,{(left+right)/2,bottom+45},"Parte real ["+unit+"]",gray,12,"middle");text(scene,{left,top-13},"Parte imaginaria ["+unit+"]",gray,12);}
    }
    void vector(const std::string& id,const std::string& label,Complex origin,Complex delta,const std::string& color,
                const std::string& unit,bool dashed=false,bool labelAtTip=true,double displayScale=1.,double width=2.3){
        scene.vectors.push_back({id,label,unit,origin,delta});
        auto a=at(origin*displayScale),b=at((origin+delta)*displayScale);
        arrow(scene,a,b,color,width,dashed,id);
        if(labelAtTip&&std::abs(delta)>1e-12){
            double dx=b.x-a.x,dy=b.y-a.y;
            Point p={b.x+(dx<0?-8:8),b.y+(dy<0?-9:18)};
            p.x=std::clamp(p.x,left+6,right-6);p.y=std::clamp(p.y,top+15,bottom-8);
            text(scene,p,label,color,12,dx<0?"end":"start",id+":label");
        }
    }
};

void title(Scene& s,const std::string& a,const std::string& b){text(s,{24,32},a,"#172b3e",21);text(s,{24,59},b,gray,12);}
void missing(Scene& s,const std::string& message){text(s,{30,125},message,"#8b5c14",15);text(s,{30,155},"Seleccione n₀ como referencia o el centro estrella existente de una carga.",gray,13);}
void legend(Scene& s,double x,double y,const std::string& label,Complex value,const std::string& unit,const std::string& color){
    line(s,{x,y-5},{x+20,y-5},color,2.2);text(s,{x+28,y},shorten(label,31),color,12);text(s,{x+28,y+18},phasor(value,unit),gray,11);
}

Scene chain(const Solution& s,const PlotOptions& o,double w,double h,const Solution* previous){
    Scene out;out.width=w;out.height=h;
    title(out,"Tensiones de barra y caídas de línea punta–cola","Fase "+o.phase+" · referencia: "+referenceLabel(o.reference)+" · giro visual "+fmt(o.rotationDegrees)+"°");
    std::vector<Complex> values{0};std::vector<std::pair<int,Complex>> buses;
    auto& net=s.topology.network;
    int count=static_cast<int>(net.at("segments").size());
    for(int bus=0;bus<=count;++bus){auto v=phaseAt(s,bus,o.phase,o.reference);if(!v){missing(out,"No hay una referencia común determinada en todas las barras de esta vista.");return out;}buses.emplace_back(bus,*v);values.push_back(*v);}
    if(o.showAll)for(auto phase:phases)if(phase!=o.phase)for(int bus=0;bus<=count;++bus)if(auto v=phaseAt(s,bus,phase,o.reference))values.push_back(*v);
    if(previous)for(int b=0;b<=static_cast<int>(previous->topology.network.at("segments").size());++b)if(auto v=phaseAt(*previous,b,o.phase,o.reference))values.push_back(*v);
    Plane p(out,values,76,116,w-310,h-120,o.rotationDegrees);p.axes("V");
    if(previous)for(int b=0;b<=static_cast<int>(previous->topology.network.at("segments").size());++b)if(auto v=phaseAt(*previous,b,o.phase,o.reference))p.vector("previous:bus:"+std::to_string(b),"",0.,*v,purple,"V",true,false,1.,1.3);
    // Clustered voltage tips need separate labels: dropping a few volts must
    // not make every bus name print on top of its neighbours.
    std::vector<Point> labelPositions;
    for(auto [bus,value]:buses){p.vector("bus:"+std::to_string(bus),"V"+o.phase+std::to_string(bus),0.,value,phaseColor(o.phase),"V",bus==0,false,1.,bus==count?2.8:1.4);auto tip=p.at(value);circle(out,tip,3,phaseColor(o.phase),"white");
        bool labelsDown=tip.y<p.top+30+(count+1)*22;
        Point label{std::clamp(tip.x+12,p.left+65,p.right-8),std::clamp(tip.y+(labelsDown?18:-12),p.top+18,p.bottom-10)};
        for(int attempt=0;attempt<30;++attempt){bool overlap=false;for(auto q:labelPositions)if(std::abs(q.x-label.x)<75&&std::abs(q.y-label.y)<19)overlap=true;if(!overlap)break;label.y=std::clamp(label.y+(labelsDown?22:-22),p.top+15,p.bottom-8);}
        labelPositions.push_back(label);line(out,tip,{label.x-4,label.y+3},"#a6aeb8",.8);
        text(out,label,"V"+o.phase+","+std::to_string(bus),phaseColor(o.phase),12,"end");
    }
    for(auto& seg:net.at("segments")){
        int a=seg.at("from_bus"),b=seg.at("to_bus");Complex drop=buses[a].second-buses[b].second;
        p.vector("drop:"+seg.at("id").get<std::string>(),"ΔV "+seg.at("id").get<std::string>(),buses[b].second,drop,orange,"V",false,false,1.,2.7);
    }
    if(o.showAll)for(auto phase:phases)if(phase!=o.phase){
        for(int bus=0;bus<=count;++bus)if(auto v=phaseAt(s,bus,phase,o.reference))p.vector("all:"+phase+":bus:"+std::to_string(bus),bus==count?"V"+phase+std::to_string(bus):"",0.,*v,phaseColor(phase),"V",bus==0,bus==count,1.,1.1);
        for(auto& seg:net.at("segments")){auto from=phaseAt(s,seg.at("from_bus"),phase,o.reference),to=phaseAt(s,seg.at("to_bus"),phase,o.reference);if(from&&to)p.vector("all:"+phase+":drop:"+seg.at("id").get<std::string>(),"",*to,*from-*to,orange,"V",false,false,1.,2.);
        }
    }
    double ly=105;for(auto [bus,value]:buses){legend(out,w-275,ly,"Barra "+std::to_string(bus),value,"V",phaseColor(o.phase));ly+=40;}
    auto segIt=std::find_if(net.at("segments").begin(),net.at("segments").end(),[&](auto& n){return n.at("id")==o.segmentId;});
    if(segIt==net.at("segments").end())segIt=net.at("segments").begin();
    const auto& seg=*segIt;std::string sid=seg.at("id");
    auto findBranch=[&](const std::string& ph)->const Branch*{for(auto& b:s.topology.branches)if(b.id=="line:"+sid+":"+ph)return &b;return nullptr;};
    const Branch* b=findBranch(o.phase);
    if(b){
        Complex i=s.branchCurrents.at(b->id),r=b->z.real()*i,x=Complex(0,b->z.imag())*i,n{};
        if(o.reference=="local")if(auto bn=findBranch("n"))n=-bn->z*s.branchCurrents.at(bn->id);
        double top=std::max(ly+35,h-292.);
        text(out,{w-276,top-13},"Detalle ΔV en "+sid+" · escala propia",gray,12);
        std::vector<Complex> v{0.,r,r+x,r+x+n};Plane small(out,v,w-267,top,w-33,h-95,0);small.axes("V",true);
        small.vector("detail:R","RI",0.,r,red,"V",false,false);
        small.vector("detail:X","jXI",r,x,blue,"V",false,false);
        if(std::abs(n)>1e-12)small.vector("detail:N","−ZN IN",r+x,n,gray,"V",false,false);
        small.vector("detail:total","ΔV",0.,r+x+n,orange,"V",true,false);
        text(out,{w-275,h-65},"RI="+phasor(r,"V"),red,11);text(out,{w-275,h-47},"jXI="+phasor(x,"V"),blue,11);
        if(o.reference=="local")text(out,{w-275,h-29},"Retorno −ZN IN="+phasor(n,"V"),gray,11);
    }
    text(out,{24,h-58},"Las flechas naranjas unen Vdestino → Vorigen; no parten de cero: Vorigen = Vdestino + ΔV.",orange,12);
    text(out,{24,h-36},o.reference=="local"?"ΔVfase−N = Zfase Ifase − ZN IN. Las corrientes de fase y neutro se orientan hacia el final.":"Referencia fija: ΔVfase = Zfase Ifase. V0 corresponde a la barra de salida de la fuente.",gray,12);
    return out;
}

Scene phaseLine(const Solution& s,const PlotOptions& o,double w,double h,const Solution* previous){
    Scene out;out.width=w;out.height=h;
    title(out,"Relaciones fasoriales fase–neutro y fase–fase","Barra "+std::to_string(o.bus)+" · referencia: "+referenceLabel(o.reference)+" · giro visual común "+fmt(o.rotationDegrees)+"°");
    std::array<Complex,3> v;std::vector<Complex> ext{0.};
    for(int k=0;k<3;++k){auto found=phaseAt(s,o.bus,phases[k],o.reference);if(!found){missing(out,"No existe el neutro / centro estrella seleccionado en esta barra.");return out;}v[k]=*found;ext.push_back(v[k]);}
    // A translated copy of Vab from the origin makes the ±30° relation visible.
    ext.push_back(v[0]-v[1]);
    Plane p(out,ext,75,118,w-310,h-125,o.rotationDegrees);p.axes("V");
    for(int k=0;k<3;++k)p.vector("phase:"+phases[k],"V"+phases[k]+"N",0.,v[k],phaseColor(phases[k]),"V",false,true);
    std::array<std::string,3> pair={"ab","bc","ca"};
    for(int k=0;k<3;++k){int n=(k+1)%3;auto delta=v[k]-v[n];p.vector("ll:"+pair[k],"V"+pair[k],v[n],delta,phaseColor(pair[k]),"V",false,false,1.,2.8);
        Point a=p.at(v[n]),b=p.at(v[k]);Point mid{(a.x+b.x)/2,(a.y+b.y)/2};text(out,{mid.x,mid.y-10},"V"+pair[k]+" = V"+phases[k]+"N − V"+phases[n]+"N",phaseColor(pair[k]),11,"middle");}
    p.vector("ll:ab:translated","Vab trasladado",0.,v[0]-v[1],orange,"V",true,false,1.,1.5);
    if(previous)for(int k=0;k<3;++k)if(auto pv=phaseAt(*previous,o.bus,phases[k],o.reference))p.vector("previous:phase:"+phases[k],"",0.,*pv,purple,"V",true,false,1.,1.3);
    double y=110;for(int k=0;k<3;++k){legend(out,w-276,y,"V"+phases[k]+"N",v[k],"V",phaseColor(phases[k]));y+=42;}
    for(int k=0;k<3;++k){int n=(k+1)%3;legend(out,w-276,y,"V"+pair[k]+": punta "+phases[n]+" → "+phases[k],v[k]-v[n],"V",phaseColor(pair[k]));y+=42;}
    double amplitude=std::max({std::abs(v[0]),std::abs(v[1]),std::abs(v[2]),1.});
    bool balanced=std::abs(v[0]+v[1]+v[2])<amplitude*1e-7&&std::abs(std::abs(v[0])-std::abs(v[1]))<amplitude*1e-7&&std::abs(std::abs(v[0])-std::abs(v[2]))<amplitude*1e-7&&std::abs(v[0])>1e-8;
    if(balanced){double angle=std::arg((v[0]-v[1])/v[0])*180/pi;bool positive=std::arg(v[1]/v[0])<0;
        text(out,{w-276,y+5},std::string("Balance medido: ")+(positive?"abc":"acb"),gray,12);
        text(out,{w-276,y+28},"|Vab| / |VaN| = "+fmt(std::abs((v[0]-v[1])/v[0]),6),orange,12);
        text(out,{w-276,y+50},"∠Vab − ∠VaN = "+fmt(angle,4)+"°",orange,12);
        text(out,{24,h-58},std::string("Caso balanceado ")+(positive?"abc: Vab = √3 VaN ∠(+30°).":"acb: Vab = √3 VaN ∠(−30°)."),gray,13);
    }else{
        text(out,{w-276,y+8},"Sistema desbalanceado",orange,13);
        text(out,{w-276,y+31},"Sin imponer √3 ni ±30°.",gray,12);
        text(out,{24,h-58},"Las tensiones de línea se calculan por resta compleja, aunque las magnitudes o los ángulos estén desbalanceados.",gray,12);
    }
    text(out,{24,h-35},"Vab es la flecha desde la punta de VbN hacia la punta de VaN. La copia naranja parte de cero para comparar ángulos.",orange,12);
    return out;
}

Scene currents(const Solution& s,const PlotOptions& o,double w,double h,const Solution* previous){
    Scene out;out.width=w;out.height=h;title(out,"Corrientes RMS de conductores y ramas","Tramo "+o.segmentId+" · V de referencia: "+(o.loadId.empty()?referenceLabel(o.reference):"cada rama de "+o.loadId)+" · escala de V independiente.");
    std::vector<const Branch*> branches,loads;std::vector<Complex> ext{0.};
    double maxI=0,maxV=0;bool missingReference=false;std::vector<std::pair<const Branch*,Complex>> refs;
    for(auto& b:s.topology.branches){if(b.kind=="line"&&b.owner==o.segmentId)branches.push_back(&b);if(b.kind=="load"&&b.owner==o.loadId)loads.push_back(&b);}
    for(auto group:{branches,loads})for(auto b:group){auto i=s.branchCurrents.at(b->id);ext.push_back(i);maxI=std::max(maxI,std::abs(i));}
    for(auto b:loads.empty()?branches:loads){
        Complex voltage{};
        if(!loads.empty())voltage=s.voltages.at(b->u)-s.voltages.at(b->v);
        else{if(b->phase=="n")continue;int bus=s.topology.nodes.at(b->v).bus;auto value=phaseAt(s,bus,b->phase,o.reference);if(value)voltage=*value;else {missingReference=true;continue;}}
        refs.emplace_back(b,voltage);maxV=std::max(maxV,std::abs(voltage));
    }
    double vscale=(maxI>1e-9?maxI:1.)/std::max(maxV,1e-9);for(auto [b,v]:refs)ext.push_back(v*vscale);
    if(previous)for(auto b:branches){auto it=previous->branchCurrents.find(b->id);if(it!=previous->branchCurrents.end())ext.push_back(it->second);}
    Plane p(out,ext,75,118,w-310,h-120,o.rotationDegrees);p.axes("A");double y=110;
    for(auto b:branches){auto i=s.branchCurrents.at(b->id);p.vector(b->id,"IL "+b->phase,0.,i,phaseColor(b->phase),"A",false,true);legend(out,w-275,y,"Línea "+b->phase,i,"A",phaseColor(b->phase));y+=40;}
    for(auto b:loads){auto i=s.branchCurrents.at(b->id);p.vector(b->id,"Irama "+b->phase,0.,i,phaseColor(b->phase),"A",true,true,1.,2.1);legend(out,w-275,y,"Rama "+o.loadId+" · "+b->phase,i,"A",phaseColor(b->phase));y+=40;}
    for(auto [b,v]:refs)p.vector("voltage-reference:"+b->id,"",0.,v,phaseColor(b->phase),"V",true,false,vscale,1.0);
    if(previous)for(auto b:branches){auto it=previous->branchCurrents.find(b->id);if(it!=previous->branchCurrents.end())p.vector("previous:"+b->id,"",0.,it->second,purple,"A",true,false,1.,1.4);}
    text(out,{24,h-60},"Ejes en amperes. Escala de V de referencia: 1 V se dibuja como "+fmt(vscale,4)+" A; no compare longitudes V–I.",gray,12);
    text(out,{24,h-36},missingReference?"La referencia de tensión seleccionada no existe: se muestran corrientes sin inventar un neutro.":"Cada corriente de rama usa su propia tensión Vu−Vv. En Δ no se aplica IL/√3 bajo desbalance.",gray,12);return out;
}

Scene powers(const Solution& s,const PlotOptions&,double w,double h,const Solution* previous){
    Scene out;out.width=w;out.height=h;title(out,"Suma de potencias complejas: cargas, compensación y red","Ámbito: potencia entregada a la barra 0. Eje P en kW; eje Q en kvar. Q capacitiva negativa.");
    std::vector<std::pair<std::string,Complex>> items={{"Cargas",sum(s.loadPowers)},{"Bancos",sum(s.bankPowers)},{"Líneas",sum(s.segmentPowers)},{"Fallas",sum(s.faultPowers)},{"Retorno tierra",s.earthPower}};
    std::vector<std::string> colors={red,teal,orange,purple,gray};
    std::vector<Complex> ext{0.,s.sourcePower/1000.,s.idealSourcePower/1000.};Complex cursor{};for(auto& [name,value]:items){cursor+=value/1000.;ext.push_back(cursor);}if(previous)ext.push_back(previous->sourcePower/1000.);
    ext.push_back(Complex(s.sourcePower.real()/1000.,0));
    Plane p(out,ext,75,118,w-310,h-135);p.axes("kW / kvar");
    // Replace generic axis captions with the physical P and Q names.
    for(auto& primitive:out.items)if(primitive.kind==Primitive::Kind::Text){if(primitive.text=="Parte real [kW / kvar]")primitive.text="Potencia activa P [kW]";if(primitive.text=="Parte imaginaria [kW / kvar]")primitive.text="Potencia reactiva Q [kvar]";}
    cursor=0.;double y=108;
    for(std::size_t k=0;k<items.size();++k){auto& [name,value]=items[k];p.vector("power:"+name,name,cursor,value/1000.,colors[k],"kVA",false,false,1.,3.);cursor+=value/1000.;
        line(out,{w-276,y-5},{w-253,y-5},colors[k],3);text(out,{w-245,y},name,colors[k],12);text(out,{w-245,y+18},fmt(value.real()/1000.)+" kW "+(value.imag()<0?"− ":"+ ")+fmt(std::abs(value.imag())/1000.)+"j kvar",gray,11);y+=43;}
    Complex origin=s.sourcePower/1000.;p.vector("power:source","S origen",0.,origin,"#182d40","kVA",true,true,1.,2.);
    auto zero=p.at(0.),realTip=p.at(Complex(origin.real(),0.)),tip=p.at(origin);line(out,zero,realTip,"#8f98a3",1.2,true);line(out,realTip,tip,"#8f98a3",1.2,true);
    if(std::abs(s.sourceLossPower)>1e-8)p.vector("power:source-loss","Z fuente",origin,s.sourceLossPower/1000.,"#8a7d6d","kVA",true,false);
    if(previous)p.vector("power:previous","S antes",0.,previous->sourcePower/1000.,purple,"kVA",true,false,1.,1.5);
    double pf=powerFactor(s.sourcePower),phi=std::arg(s.sourcePower)*180/pi;
    text(out,{w-276,y+10},"Origen: "+phasor(s.sourcePower/1000.,"kVA"),"#172b3e",12);
    text(out,{w-276,y+34},std::isfinite(pf)?"FP="+fmt(pf,6)+" · φ="+fmt(phi)+"°":"FP no definido: sin consumo",gray,12);
    if(std::abs(origin)>1e-8){double radius=std::abs(origin)*.2,angle=std::arg(origin);std::vector<Point> arc;for(int k=0;k<=20;++k)arc.push_back(p.at(std::polar(radius,angle*k/20.)));polyline(out,arc,gray,1.1);text(out,p.at(std::polar(radius*1.2,angle/2)),"φ",gray,13);}
    double residual=std::abs(s.sourcePower-(sum(s.loadPowers)+sum(s.bankPowers)+sum(s.segmentPowers)+sum(s.faultPowers)+s.earthPower));
    text(out,{24,h-76},"S origen = ΣS cargas + ΣS bancos + ΣS líneas + ΣS fallas + S retorno tierra. Residuo = "+fmt(residual,3)+" VA.",gray,12);
    text(out,{24,h-52},"Los vectores se conectan punta–cola. El banco parte de la punta de la carga y desplaza Q hacia abajo.",teal,12);
    text(out,{24,h-28},"Fuente interna: "+fmt(s.idealSourcePower.real()/1000.)+" kW "+fmt(s.idealSourcePower.imag()/1000.)+"j kvar; pérdidas Z fuente: "+fmt(s.sourceLossPower.real())+" W.",gray,12);
    return out;
}

std::map<int,double> distances(const Json& net){std::map<int,double> result{{0,0.}};for(auto& seg:net.at("segments"))result[seg.at("to_bus")]=result.at(seg.at("from_bus"))+seg.at("length_km").get<double>();return result;}

Scene profile(const Solution& s,const PlotOptions& o,double w,double h,const Solution* previous){
    Scene out;out.width=w;out.height=h;title(out,"Perfil longitudinal de tensión RMS","Referencia: "+referenceLabel(o.reference)+" · se interpola el fasor complejo y después su magnitud.");
    auto labels=o.reference=="ll"?std::array<std::string,3>{"ab","bc","ca"}:phases;
    double xmax=0,ymin=std::numeric_limits<double>::infinity(),ymax=-ymin;
    std::vector<std::tuple<const Solution*,std::string,std::vector<ProfileSample>,bool>> curves;
    for(auto which:{&s,previous})if(which)for(auto& label:labels){auto samples=voltageProfileSamples(*which,o.reference,label);for(auto& v:samples){xmax=std::max(xmax,v.distanceKm);ymin=std::min(ymin,std::abs(v.voltage));ymax=std::max(ymax,std::abs(v.voltage));}curves.emplace_back(which,label,std::move(samples),which!=&s);}
    if(!std::isfinite(ymin)){missing(out,"No existe una tensión con esta referencia para dibujar el perfil.");return out;}
    double nominal=s.topology.network.at("source").at("v_ll").get<double>()/(o.reference=="ll"?1:std::sqrt(3.));ymin=std::min(ymin,nominal);ymax=std::max(ymax,nominal);
    double padding=std::max((ymax-ymin)*.12,nominal*.005);ymin-=padding;ymax+=padding;xmax=std::max(xmax,.01);
    double left=80,right=w-38,top=130,bottom=h-165;
    auto at=[&](double x,double y){return Point{left+x/xmax*(right-left),bottom-(y-ymin)/(ymax-ymin)*(bottom-top)};};
    rectangle(out,{left,top},{right,bottom},"#b9c2cc","white");
    for(int k=0;k<=5;++k){double x=xmax*k/5.,y=ymin+(ymax-ymin)*k/5.;auto a=at(x,y);line(out,{a.x,top},{a.x,bottom},"#e2e7ec",1);line(out,{left,a.y},{right,a.y},"#e2e7ec",1);text(out,{a.x,bottom+24},fmt(x,4),gray,11,"middle");text(out,{left-8,a.y+4},fmt(y,5),gray,11,"end");}
    auto a=at(0,nominal),b=at(xmax,nominal);line(out,a,b,gray,1.3,true,"profile:nominal");text(out,{right,top-12},"Nominal declarada: "+fmt(nominal)+" V",gray,12,"end");
    for(auto& [which,label,samples,old]:curves){std::vector<Point> points;int number=0;for(auto& sample:samples){if(sample.breakBefore&&!points.empty()){polyline(out,points,old?purple:phaseColor(label),old?1.5:2.5,old,"profile:"+label+":"+std::to_string(number++));points.clear();}points.push_back(at(sample.distanceKm,std::abs(sample.voltage)));if(sample.fraction==0||sample.fraction==1)circle(out,points.back(),2.5,old?purple:phaseColor(label),"white");}if(!points.empty())polyline(out,points,old?purple:phaseColor(label),old?1.5:2.5,old,"profile:"+label+":"+std::to_string(number));}
    auto ds=distances(s.topology.network);for(auto& [bus,x]:ds){auto q=at(x,ymin);line(out,{q.x,bottom},{q.x,bottom+6},gray,1);text(out,{q.x,bottom+43},"Barra "+std::to_string(bus),gray,11,"middle");int devices=0;for(auto category:{"loads","banks","faults"})for(auto& device:s.topology.network.value(category,Json::array()))if(device.value("enabled",true)&&device.at("bus")==bus)++devices;if(devices)text(out,{q.x,top-31},std::to_string(devices)+" dispositivo(s)",gray,11,"middle");}
    text(out,{(left+right)/2,bottom+69},"Distancia desde la fuente [km]",gray,13,"middle");text(out,{left,top-49},"Magnitud de tensión RMS [V]",gray,13);
    for(int k=0;k<3;++k){double x=left+k*165;line(out,{x,h-62},{x+26,h-62},phaseColor(labels[k]),2.5);text(out,{x+36,h-58},"Actual "+labels[k],phaseColor(labels[k]),12);}
    text(out,{24,h-32},o.reference=="local"?"Donde el neutro está abierto sólo se muestran tensiones nodales; no se une el corte con una curva ficticia.":"Las curvas pueden subir o bajar; su forma resulta de la red. Discontinuo violeta: escenario comparado en sus distancias originales.",gray,12);return out;
}

Scene results(const Solution& s,double w,double h){
    Scene out;out.width=std::max(w,1050.);out.height=std::max(h,195.+s.topology.branches.size()*25.);
    title(out,"Resultados complejos de la topología resuelta","Orientación u→v; U = Vu−Vv; S absorbida = U conj(I). Todos los fasores son RMS.");
    text(out,{24,96},"Fuente barra 0: "+phasor(s.sourcePower/1000.,"kVA")+" · LCK relativa "+fmt(s.diagnostics.kclRelative,3)+" · balance relativo "+fmt(s.diagnostics.powerRelative,3),gray,13);
    std::array<double,7> xs={24,300,470,600,730,860,965};std::array<std::string,7> names={"Rama / corriente u→v","Terminal + / −","Z [Ω]","|I| [A]","∠I [°]","P [W]","Q [var]"};
    for(int k=0;k<7;++k)text(out,{xs[k],133},names[k],"#183047",12);
    double y=164;for(auto& b:s.topology.branches){line(out,{20,y+8},{out.width-20,y+8},"#e3e8ed",1);auto current=s.branchCurrents.at(b.id),power=s.branchPowers.at(b.id);text(out,{xs[0],y},shorten(b.id,32),phaseColor(b.phase),12);text(out,{xs[1],y},shorten(b.u+" / "+b.v,25),gray,11);text(out,{xs[2],y},fmt(b.z.real(),3)+(b.z.imag()<0?"":"+")+fmt(b.z.imag(),3)+"j",gray,11);text(out,{xs[3],y},fmt(std::abs(current),5),gray,12);text(out,{xs[4],y},fmt(std::arg(current)*180/pi,5),gray,12);text(out,{xs[5],y},fmt(power.real(),5),gray,12);text(out,{xs[6],y},fmt(power.imag(),5),gray,12);y+=25;}
    return out;
}
} // namespace

std::vector<ProfileSample> voltageProfileSamples(const Solution& s,const std::string& reference,const std::string& phase){
    std::vector<ProfileSample> result;auto ds=distances(s.topology.network);
    for(auto& seg:s.topology.network.at("segments")){
        int origin=seg.at("from_bus"),dest=seg.at("to_bus");std::string id=seg.at("id");
        std::optional<Complex> a,b;
        if(reference=="ll"){
            if(phase.size()!=2)continue;
            a=s.voltages.at(std::to_string(origin)+":"+phase.substr(0,1))-s.voltages.at(std::to_string(origin)+":"+phase.substr(1,1));
            b=s.voltages.at(std::to_string(dest)+":"+phase.substr(0,1))-s.voltages.at(std::to_string(dest)+":"+phase.substr(1,1));
        }else{a=phaseAt(s,origin,phase,reference);b=phaseAt(s,dest,phase,reference);}
        if(!a||!b)continue;
        bool cut=reference=="local"&&std::none_of(s.topology.branches.begin(),s.topology.branches.end(),[&](auto& branch){return branch.id=="line:"+id+":n";});
        if(cut){result.push_back({ds.at(origin),0,*a,id,true});result.push_back({ds.at(dest),1,*b,id,true});continue;}
        for(int k=0;k<=50;++k){double fraction=k/50.;result.push_back({ds.at(origin)+fraction*(ds.at(dest)-ds.at(origin)),fraction,*a+fraction*(*b-*a),id,k==0});}
    }
    return result;
}

Scene chartScene(View view,const Solution& s,const PlotOptions& o,double width,double height,const Solution* previous){
    switch(view){
    case View::VoltageChain:return chain(s,o,width,height,previous);
    case View::PhaseLine:return phaseLine(s,o,width,height,previous);
    case View::Current:return currents(s,o,width,height,previous);
    case View::Power:return powers(s,o,width,height,previous);
    case View::Profile:return profile(s,o,width,height,previous);
    default:return results(s,width,height);
    }
}
} // namespace radial::visual
