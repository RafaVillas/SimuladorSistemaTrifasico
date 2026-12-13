#include "radial/visual.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iomanip>
#include <map>
#include <set>
#include <sstream>

namespace radial::visual {
namespace {
constexpr double pi=3.14159265358979323846;
const std::array<std::string,3> phases={"a","b","c"};
std::string color(const std::string& phase){if(phase=="a"||phase=="ab")return "#c5443e";if(phase=="b"||phase=="bc")return "#278154";if(phase=="c"||phase=="ca")return "#326bb0";return "#697482";}
std::string fmt(double v,int precision=4){std::ostringstream out;out<<std::setprecision(precision)<<v;return out.str();}
std::string polar(Complex z,const std::string& unit){return fmt(std::abs(z))+"∠"+fmt(std::arg(z)*180/pi)+"° "+unit;}
std::string impedance(Complex z){return fmt(z.real())+(z.imag()<0?"":"+")+fmt(z.imag())+"j Ω";}
std::string crop(const std::string& s,std::size_t n){return s.size()>n?s.substr(0,n)+"…":s;}

void terminal(Scene& scene,Point p,const std::string& id,const std::string& c,bool below=false){
    circle(scene,p,4,c,"white","node:"+id);text(scene,{p.x,p.y+(below?19:-12)},id,c,11,"middle");
}

void symbol(Scene& scene,Point a,Point b,const std::string& c,const Branch& branch,bool capacitor){
    double dx=b.x-a.x,dy=b.y-a.y,l=std::hypot(dx,dy);if(l<1e-8)return;
    double ux=dx/l,uy=dy/l,nx=-uy,ny=ux,mx=(a.x+b.x)/2,my=(a.y+b.y)/2;
    if(std::abs(branch.z)<1e-15){line(scene,a,b,c,2,false,branch.id);}
    else{
        double half=capacitor?4:14;Point start{mx-half*ux,my-half*uy},end{mx+half*ux,my+half*uy};
        line(scene,a,start,c,1.7,false,branch.id);line(scene,end,b,c,1.7);
        if(capacitor){line(scene,{start.x-nx*10,start.y-ny*10},{start.x+nx*10,start.y+ny*10},c,2.5);line(scene,{end.x-nx*10,end.y-ny*10},{end.x+nx*10,end.y+ny*10},c,2.5);}
        else{Primitive p;p.kind=Primitive::Kind::Polygon;p.color=c;p.fill="white";p.width=1.7;p.points={{start.x+nx*6,start.y+ny*6},{end.x+nx*6,end.y+ny*6},{end.x-nx*6,end.y-ny*6},{start.x-nx*6,start.y-ny*6}};scene.items.push_back(std::move(p));}
    }
    arrow(scene,{a.x+dx*.14,a.y+dy*.14},{a.x+dx*.27,a.y+dy*.27},c,1.2);
    text(scene,{a.x+dx*.10+nx*8,a.y+dy*.10+ny*8},"+",c,10,"middle");
    text(scene,{a.x+dx*.90+nx*8,a.y+dy*.90+ny*8},"−",c,10,"middle");
}
}

Scene circuitScene(const Solution& s,const PlotOptions& options,double width,double height){
    const auto& net=s.topology.network;const auto& branches=s.topology.branches;
    int segments=static_cast<int>(net.at("segments").size());
    Scene out;out.width=std::max(width,390.+segments*280.);
    double cardW=350,cardH=500,gap=18;int columns=std::max(1,static_cast<int>((out.width-40)/(cardW+gap)));
    std::vector<std::pair<std::string,Json>> devices;
    for(auto cat:{"loads","banks","faults"})for(auto& d:net.value(cat,Json::array()))devices.emplace_back(cat==std::string("loads")?"load":cat==std::string("banks")?"bank":"fault",d);
    int rows=static_cast<int>((devices.size()+columns-1)/columns);
    bool earth=s.voltages.contains("earth");
    out.height=std::max(height,505.+std::max(rows,1)*(cardH+gap)+(earth?80:0));
    text(out,{22,30},"Circuito realmente construido · fasores RMS", "#172b3e",21);
    text(out,{22,56},"Puertos con el MISMO identificador son el MISMO nodo eléctrico. Cruces sin punto no unen conductores.","#697482",12);
    text(out,{22,77},"Corriente de cada rama: u→v. Polaridad: Vu−Vv. Las fallas se dibujan como conexiones; no como cargas desbalanceadas.","#697482",12);
    std::map<std::string,double> yp={{"a",139},{"b",207},{"c",275},{"n",343}};
    std::map<int,double> bx{{0,340}};for(int k=1;k<=segments;++k)bx[k]=340+k*280;
    // Common source star is the physical source neutral n0.
    line(out,{30,139},{30,343},"#6b7581",2);
    for(auto& ph:phases){double y=yp[ph];auto c=color(ph);
        circle(out,{74,y},22,c,"white");std::vector<Point> wave;for(int i=0;i<=30;++i){double x=58+i*32./30;wave.push_back({x,y-7*std::sin((x-58)*2*pi/32)});}polyline(out,wave,c,1.3);
        line(out,{30,y},{52,y},c);circle(out,{30,y},2.7,"#6b7581","#6b7581");text(out,{45,y-27},"−",c,13);text(out,{100,y-27},"+",c,13);
        const Branch* zsource=nullptr;for(auto& branch:branches)if(branch.kind=="source"&&branch.phase==ph)zsource=&branch;
        Complex ideal=s.voltages.at(zsource?zsource->u:"0:"+ph);
        text(out,{132,y-29},polar(ideal,"V"),c,10,"middle");
        if(zsource){symbol(out,{96,y},{340,y},c,*zsource,false);text(out,{228,y-13},"Zs="+impedance(zsource->z),c,10,"middle");text(out,{109,y+17},zsource->u,c,10);}
        else{line(out,{96,y},{340,y},c,2);text(out,{225,y-14},"Zs=0 Ω",c,10,"middle");}
    }
    line(out,{30,343},{340,343},color("n"),2);circle(out,{30,343},3,color("n"),color("n"));
    line(out,{30,343},{30,364},color("n"));line(out,{18,364},{42,364},color("n"));line(out,{22,370},{38,370},color("n"));line(out,{26,376},{34,376},color("n"));
    text(out,{55,373},"n₀ = 0 V",color("n"),12);text(out,{22,412},"Fuente ideal Y · "+net.at("source").value("sequence",std::string("abc"))+" · "+fmt(net.at("source").value("frequency_hz",50.))+" Hz", "#334155",12);
    // The exact line branches are drawn along their actual bus endpoints.
    for(auto& seg:net.at("segments")){
        int a=seg.at("from_bus"),b=seg.at("to_bus");double x0=bx.at(a),x1=bx.at(b),m=(x0+x1)/2;std::string sid=seg.at("id");
        text(out,{m,108},sid+" · "+fmt(seg.at("length_km"))+" km","#334155",12,"middle");
        for(auto ph:{std::string("a"),std::string("b"),std::string("c"),std::string("n")}){
            if(ph=="n"&&net.value("conductors",4)==3)continue;
            auto found=std::find_if(branches.begin(),branches.end(),[&](auto& branch){return branch.id=="line:"+sid+":"+ph;});
            double y=yp[ph];
            if(found==branches.end()){
                if(ph=="n"){line(out,{x0,y},{m-20,y},color(ph));line(out,{m+20,y},{x1,y},color(ph));line(out,{m-20,y},{m+14,y-15},color(ph));circle(out,{m-20,y},2.5,color(ph),color(ph));circle(out,{m+20,y},2.5,color(ph),color(ph));text(out,{m,y+24},"Neutro abierto",color(ph),11,"middle");}
                continue;
            }
            symbol(out,{x0,y},{x1,y},color(ph),*found,false);
            text(out,{m,y-15},std::abs(found->z)<1e-15?"Conductor ideal":impedance(found->z),color(ph),10,"middle");
            text(out,{m,y+22},"I→ "+polar(s.branchCurrents.at(found->id),"A"),color(ph),10,"middle");
        }
    }
    for(auto& [bus,x]:bx){text(out,{x,393},"Barra "+std::to_string(bus),"#334155",12,"middle");
        for(auto ph:{std::string("a"),std::string("b"),std::string("c"),std::string("n")}){auto id=std::to_string(bus)+":"+ph;if(!s.voltages.contains(id))continue;circle(out,{x,yp[ph]},3.3,color(ph),color(ph));text(out,{x+7,yp[ph]-5},id,color(ph),10);}
        auto id=std::to_string(bus)+":n";if(s.voltages.contains(id))text(out,{x,414},"VNn₀ "+polar(s.voltages.at(id),"V"),color("n"),10,"middle");
    }
    double top=452;
    if(earth){
        const Branch* branch=nullptr;for(auto& b:branches)if(b.kind=="earth")branch=&b;
        text(out,{22,448},"Tierra común del modelo: puerto earth; su retorno hacia n₀ es una impedancia explícita.","#695281",12);
        if(branch){terminal(out,{125,484},branch->u,"#695281");terminal(out,{420,484},branch->v,"#695281");symbol(out,{125,484},{420,484},"#695281",*branch,false);text(out,{275,511},"Retorno: "+impedance(branch->z)+" · I "+polar(s.branchCurrents.at(branch->id),"A"),"#695281",11,"middle");text(out,{500,486},"Vearth−n₀ = "+polar(s.voltages.at("earth"),"V"),"#695281",12);}
        top=540;
    }
    text(out,{22,top},"Dispositivos y puertos de barra: cada símbolo corresponde a una rama de la matriz nodal.","#697482",12);
    top+=22;
    for(std::size_t index=0;index<devices.size();++index){
        auto& [kind,device]=devices[index];std::string id=device.at("id");int bus=device.at("bus");
        double x=22+(index%columns)*(cardW+gap),y=top+(index/columns)*(cardH+gap);
        bool selected=id==options.loadId;std::vector<const Branch*> own;for(auto& branch:branches)if(branch.kind==kind&&branch.owner==id)own.push_back(&branch);
        rectangle(out,{x,y},{x+cardW,y+cardH},selected?"#d18b20":"#bdc7d1",selected?"#fff7df":"white",selected?2.5:1,"device:"+id);
        text(out,{x+12,y+25},crop(device.value("name",id),36),"#173047",14);
        std::string connection=kind=="bank"?device.value("connection",std::string("Y")):device.value("kind",std::string("Y"));
        text(out,{x+12,y+46},id+" · barra "+std::to_string(bus)+" · "+connection+" · "+(own.empty()?"sin ramas activas":"activo"),"#697482",11);
        if(own.empty()){text(out,{x+24,y+130},"Desconectado: no se estampa admitancia.","#697482",12);continue;}
        std::vector<std::string> nodes;for(auto b:own)for(auto node:{b->u,b->v})if(std::find(nodes.begin(),nodes.end(),node)==nodes.end())nodes.push_back(node);
        std::map<std::string,Point> positions;
        if(connection=="D")positions={{std::to_string(bus)+":a",{x+cardW/2,y+90}},{std::to_string(bus)+":b",{x+50,y+222}},{std::to_string(bus)+":c",{x+cardW-50,y+222}}};
        else if(connection=="Y"){
            positions={{std::to_string(bus)+":a",{x+50,y+95}},{std::to_string(bus)+":b",{x+cardW/2,y+95}},{std::to_string(bus)+":c",{x+cardW-50,y+95}}};
            positions[own.front()->v]={x+cardW/2,y+222};
        }else if(kind=="fault"&&nodes.size()>2){
            int phaseCount=0;for(auto& node:nodes)if(node.find(std::to_string(bus)+":")==0&&node.back()!='n')++phaseCount;
            int k=0;for(auto& node:nodes){if(node.find(std::to_string(bus)+":")==0&&node.back()!='n')positions[node]={x+50+k++*(cardW-100)/std::max(phaseCount-1,1),y+93};else if(node=="earth")positions[node]={x+cardW/2,y+245};else positions[node]={x+cardW/2,y+175};}
        }else if(nodes.size()==2)positions={{nodes[0],{x+50,y+153}},{nodes[1],{x+cardW-50,y+153}}};
        for(auto& node:nodes)if(!positions.contains(node))positions[node]={x+cardW/2,y+220};
        for(auto b:own)symbol(out,positions.at(b->u),positions.at(b->v),kind=="fault"?"#8d3f83":color(b->phase),*b,kind=="bank");
        for(auto& node:nodes){const auto& p=positions.at(node);std::string phase=s.topology.nodes.at(node).phase;terminal(out,p,node,kind=="fault"?"#8d3f83":color(phase),p.y>y+190);}
        if(connection=="Y"){
            auto star=own.front()->v;bool floating=star.starts_with("load:")||star.starts_with("bank:");
            text(out,{x+12,y+270},floating?"Centro estrella flotante: sin unión al neutro.":"Centro estrella conectado al neutro físico.",floating?"#996714":"#697482",11);
            text(out,{x+12,y+290},"Vcentro−n₀ "+polar(s.voltages.at(star),"V"),"#697482",11);
        }
        if(kind=="fault")text(out,{x+12,y+290},"Z=0: contacto franco; I la limitan fuente y red.","#8d3f83",11);
        double row=y+315;
        for(auto b:own){if(row>y+447)break;
            Complex u=s.voltages.at(b->u)-s.voltages.at(b->v),i=s.branchCurrents.at(b->id);
            text(out,{x+12,row},crop(b->phase+": Z = "+impedance(b->z),45),"#334155",11);
            text(out,{x+12,row+16},"U+− "+polar(u,"V"),"#697482",11);text(out,{x+170,row+16},"I→ "+polar(i,"A"),"#697482",10);
            row+=42;
        }
        Complex total{};for(auto b:own)total+=s.branchPowers.at(b->id);
        text(out,{x+12,y+479},"S = "+fmt(total.real()/1000.)+(total.imag()<0?"":"+")+fmt(total.imag()/1000.)+"j kVA",kind=="fault"?"#8d3f83":"#173047",12);
    }
    return out;
}
} // namespace radial::visual
