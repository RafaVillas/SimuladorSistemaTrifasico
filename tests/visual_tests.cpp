#include "radial/visual.hpp"
#include "radial/io.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <numbers>

using namespace radial;
using namespace radial::visual;
namespace {
int checks=0;
void require(bool ok,const std::string& what){++checks;if(!ok)throw std::runtime_error(what);}
void close(Complex a,Complex b,const std::string& what){require(std::abs(a-b)<1e-7+std::abs(b)*1e-9,what);}
const VectorData& vector(const Scene& s,const std::string& id){auto i=std::find_if(s.vectors.begin(),s.vectors.end(),[&](auto& v){return v.id==id;});if(i==s.vectors.end())throw std::runtime_error("Vector ausente: "+id);return *i;}
bool containsText(const Scene& s,const std::string& phrase){return std::any_of(s.items.begin(),s.items.end(),[&](auto& p){return p.kind==Primitive::Kind::Text&&p.text.find(phrase)!=std::string::npos;});}
void finiteScene(const Scene& s){require(s.width>0&&s.height>0,"Dimensiones positivas");for(auto& p:s.items)for(auto point:p.points)require(std::isfinite(point.x)&&std::isfinite(point.y),"Coordenadas finitas");}
}
int main(int argc,char** argv){try{
    auto net=exampleNetwork(0);auto s=solveNetwork(net);PlotOptions o;
    auto phase=makeScene(View::PhaseLine,s,o,1100,700);
    Complex ea=polarDegrees(380/std::sqrt(3.),0), zline{.15,.12},zy{10,6};
    Complex ua=ea*zy/(zline+zy),ub=ua*polarDegrees(1,-120),uc=ua*polarDegrees(1,120);
    close(vector(phase,"phase:a").delta,ua,"Va de solución analítica serie");
    close(vector(phase,"ll:ab").origin,ub,"Vab empieza en punta Vb");
    close(vector(phase,"ll:ab").delta,ua-ub,"Vab = Va-Vb independiente");
    close(vector(phase,"ll:ab").origin+vector(phase,"ll:ab").delta,ua,"Vab termina en punta Va");
    close(vector(phase,"ll:bc").origin+vector(phase,"ll:bc").delta,ub,"Vbc termina en punta Vb");
    close(vector(phase,"ll:ca").origin+vector(phase,"ll:ca").delta,uc,"Vca termina en punta Vc");
    close(vector(phase,"ll:ab").delta,ua*polarDegrees(std::sqrt(3.),30),"Relación abc medida +30");
    auto rotated=o;rotated.rotationDegrees=73;auto r=makeScene(View::PhaseLine,s,rotated,1100,700);
    close(vector(r,"ll:ab").delta,vector(phase,"ll:ab").delta,"Giro de vista conserva los complejos físicos");
    net["source"]["sequence"]="acb";auto negative=makeScene(View::PhaseLine,solveNetwork(net),o,1100,700);
    close(vector(negative,"ll:ab").delta,ua*polarDegrees(std::sqrt(3.),-30),"Relación acb medida -30");

    // Independent single-phase loop: both the phase and neutral drop matter.
    net=exampleNetwork(0);auto load=net["loads"][0];load["kind"]="LN";load["phases"]="a";load["z"]={{"a",{10.,6.}}};net["loads"]={load};
    auto mono=solveNetwork(net);o.reference="local";auto ch=makeScene(View::VoltageChain,mono,o,1100,700);
    Complex zn{.2,.1},i=ea/(zline+zn+zy),loadU=zy*i;
    close(vector(ch,"bus:1").delta,loadU,"Tensión LN real de la carga");
    close(vector(ch,"drop:s1").origin,loadU,"Caída parte de la punta de tensión receptora");
    close(vector(ch,"drop:s1").delta,(zline+zn)*i,"Caída completa fase y retorno por solución de lazo");
    close(vector(ch,"drop:s1").origin+vector(ch,"drop:s1").delta,ea,"Caída conecta las puntas receptor y fuente");
    close(vector(ch,"detail:R").delta,zline.real()*i,"Componente RI de fase");
    close(vector(ch,"detail:X").delta,Complex(0,zline.imag())*i,"Componente jXI de fase");
    close(vector(ch,"detail:N").delta,zn*i,"Componente de retorno con signo correcto");
    auto allOptions=o;allOptions.showAll=true;auto all=makeScene(View::VoltageChain,mono,allOptions,1100,700);
    close(vector(all,"all:b:drop:s1").origin+vector(all,"all:b:drop:s1").delta,mono.voltages.at("0:b"),"Caída b conecta barra 1 con barra 0 al mostrar tres fases");
    close(vector(all,"all:c:drop:s1").delta,mono.voltages.at("0:c")-(mono.voltages.at("1:c")-mono.voltages.at("1:n")),"Tres fases conserva referencia de neutro local");

    // Sampling tests distinguish interpolation of complex values from magnitudes.
    auto synthetic=mono;synthetic.voltages["0:a"]={220,0};synthetic.voltages["1:a"]=polarDegrees(220,80);
    auto samples=voltageProfileSamples(synthetic,"source","a");require(samples.size()==51,"51 muestras de segmento continuo");
    close(samples[25].voltage,(synthetic.voltages["0:a"]+synthetic.voltages["1:a"])*.5,"Se interpola complejo antes del módulo");
    require(std::abs(std::abs(samples[25].voltage)-220)>40,"El módulo intermedio no se interpola como escalar");
    synthetic.topology.branches.erase(std::remove_if(synthetic.topology.branches.begin(),synthetic.topology.branches.end(),[](auto& b){return b.id=="line:s1:n";}),synthetic.topology.branches.end());
    auto cut=voltageProfileSamples(synthetic,"local","a");require(cut.size()==2&&cut[0].breakBefore&&cut[1].breakBefore,"Neutro abierto sin curva ficticia continua");

    // Floating star and unbalance must retain their own reference.
    net=exampleNetwork(0);net["conductors"]=3;net["loads"][0]["neutral"]="floating";
    net["loads"][0]["z"]={{"a",{8.,4.}},{"b",{18.,8.}},{"c",{30.,12.}}};
    auto floating=solveNetwork(net);o.reference="load:l1";auto fl=makeScene(View::PhaseLine,floating,o,1100,700);
    close(vector(fl,"phase:a").delta,floating.voltages.at("1:a")-floating.voltages.at("load:l1:n"),"Fase respecto de su estrella flotante");
    require(containsText(fl,"desbalanceado")&&!containsText(fl,"Balance medido"),"No afirmar relación balanceada bajo desbalance");
    o.reference="local";auto invalid=makeScene(View::PhaseLine,floating,o,1100,700);require(invalid.vectors.empty(),"Referencia local inexistente no inventa fasores");

    // Real bank power is connected head-to-tail, not anchored arbitrarily at zero.
    auto cases=exampleNetworks();auto bankIt=std::find_if(cases.begin(),cases.end(),[](auto& p){return !p.second["banks"].empty();});require(bankIt!=cases.end(),"Caso con banco disponible");
    auto cap=solveNetwork(bankIt->second);o.reference="source";auto pq=makeScene(View::Power,cap,o,1100,700);
    Complex sl{},sc{},slines{};for(auto& [id,p]:cap.loadPowers)sl+=p;for(auto& [id,p]:cap.bankPowers)sc+=p;for(auto& [id,p]:cap.segmentPowers)slines+=p;
    close(vector(pq,"power:Bancos").origin,sl/1000.,"El banco parte de la punta de Scargas");
    close(vector(pq,"power:Bancos").delta,sc/1000.,"Q capacitiva real representada");require(vector(pq,"power:Bancos").delta.imag()<0,"Banco apunta a Q negativa");
    close(vector(pq,"power:Líneas").origin,(sl+sc)/1000.,"Pérdidas se suman desde punta de carga compensada");
    close(vector(pq,"power:source").delta,(sl+sc+slines+cap.earthPower)/1000.,"Suma compleja coincide con origen");
    auto compare=makeScene(View::Power,cap,o,1100,700,&mono);close(vector(compare,"power:previous").delta,mono.sourcePower/1000.,"Comparación usa resultados realmente guardados");

    // Full result topology, including faults and Thevenin branches, must draw.
    for(auto& [name,network]:cases){auto solution=solveNetwork(network);for(auto view:{View::Circuit,View::VoltageChain,View::PhaseLine,View::Current,View::Power,View::Profile,View::Results}){
        PlotOptions opts;opts.bus=static_cast<int>(network["segments"].size());opts.loadId=network["loads"].empty()?"":network["loads"][0]["id"].get<std::string>();auto scene=makeScene(view,solution,opts,1100,700);finiteScene(scene);auto svg=exportSvg(scene);require(svg.find("<svg")!=std::string::npos&&svg.find("</svg>")!=std::string::npos,"SVG completo");
        if(view==View::Circuit)for(auto& b:solution.topology.branches)require(svg.find("data-id=\""+b.id+"\"")!=std::string::npos,"Todas las ramas del motor en esquema: "+b.id);
    }}
    auto escaped=s;escaped.topology.network["loads"][0]["name"]="Carga <A&B>";auto svg=exportSvg(makeScene(View::Circuit,escaped,o,1100,700));
    require(svg.find("Carga &lt;A&amp;B&gt;")!=std::string::npos,"Etiquetas SVG escapadas");
    if(argc>1){std::filesystem::path folder=argv[1];std::filesystem::create_directories(folder);int index=0;
        for(auto& [name,network]:cases){auto solution=solveNetwork(network);int viewIndex=0;
            for(auto view:{View::Circuit,View::VoltageChain,View::PhaseLine,View::Current,View::Power,View::Profile}){
                PlotOptions opts;opts.bus=static_cast<int>(network["segments"].size());opts.reference=network.value("conductors",4)==3&&network["loads"].size()?"load:"+network["loads"][0]["id"].get<std::string>():"source";
                std::ofstream file(folder/("case"+std::to_string(index)+"_view"+std::to_string(viewIndex++)+".svg"));file<<exportSvg(makeScene(view,solution,opts,1100,700));
            }++index;
        }
    }
    std::cout<<"visual_tests: "<<checks<<" checks passed\n";return 0;
}catch(const std::exception& error){std::cerr<<"visual_tests FAILED after "<<checks<<" checks: "<<error.what()<<"\n";return 1;}}
