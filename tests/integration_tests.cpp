#include "radial/io.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>

namespace {
using namespace radial;
int checks=0;
std::filesystem::path projectRoot() {
    // Prefer the current project, so the bundled tests can move with the ZIP.
    auto path=std::filesystem::current_path();
    for(int depth=0;depth<12;++depth){if(std::filesystem::exists(path/"tests"/"reference_python.json"))return path;auto parent=path.parent_path();if(parent==path)break;path=parent;}
    return std::filesystem::path(RADIAL_SOURCE_DIR);
}
void expect(bool condition,const std::string& label) {
    ++checks;
    if(!condition)throw std::runtime_error(label);
}
void near(Complex actual,Complex expected,const std::string& label,double relative=1e-9,double absolute=1e-7) {
    expect(std::isfinite(actual.real())&&std::isfinite(actual.imag())&&
           std::abs(actual-expected)<=absolute+relative*std::abs(expected),label);
}
Complex stored(const Json& value) {return {value[0].get<double>(),value[1].get<double>()};}
Complex phaseSource(const Json& network,char phase) {
    const auto& source=network.at("source");
    const std::string p(1,phase);
    if(source.value("unbalanced",false)) {
        const auto& v=source.at("phases").at(p);
        return std::polar(v.at("magnitude_v").get<double>(),v.at("angle_deg").get<double>()*std::acos(-1.)/180.);
    }
    const double shifts[]{0.,-120.,120.};
    const double sign=source.value("sequence",std::string("abc"))=="abc"?1.:-1.;
    return std::polar(source.at("v_ll").get<double>()/std::sqrt(3.),
                     (source.value("angle_deg",0.)+sign*shifts[phase-'a'])*std::acos(-1.)/180.);
}

void compareMap(const std::map<std::string,Complex>& actual,const Json& reference,const std::string& group) {
    for(auto it=reference.begin();it!=reference.end();++it) {
        expect(actual.contains(it.key()),group+": falta "+it.key());
        near(actual.at(it.key()),stored(it.value()),group+" "+it.key());
    }
}

void pythonParity() {
    const auto root=projectRoot();
    std::ifstream file(root/"tests"/"reference_python.json");
    expect(static_cast<bool>(file),"Referencia Python realmente calculada disponible");
    Json references;file>>references;
    const auto cases=exampleNetworks();
    expect(cases.size()==13,"Trece configuraciones de ejemplo");
    expect(references.at("cases").size()==8,"Ocho referencias independientes del motor anterior");
    std::size_t index=0;
    for(const auto& ref:references.at("cases")) {
        const auto s=solveNetwork(cases[index].second);
        expect(cases[index].first==ref.at("name").get<std::string>(),"Orden e identidad de experimentos originales");
        near(s.sourcePower,stored(ref.at("source_power")),"Potencia fuente frente a SciPy: "+cases[index].first);
        compareMap(s.voltages,ref.at("voltages"),"V Python");
        compareMap(s.branchCurrents,ref.at("branch_currents"),"I Python");
        compareMap(s.loadPowers,ref.at("load_powers"),"S cargas Python");
        compareMap(s.bankPowers,ref.at("bank_powers"),"S bancos Python");
        compareMap(s.segmentPowers,ref.at("segment_powers"),"S líneas Python");
        near(s.sourceLossPower,0.,"Fuente interna ideal en los casos heredados");
        near(s.earthPower,0.,"Sin retorno de tierra en casos sin falla");
        const auto disk=solveNetwork(loadNetwork(root/"scenarios"/ref.at("file").get<std::string>()));
        near(disk.sourcePower,s.sourcePower,"JSON reproducible frente al caso embebido");
        ++index;
    }
}

Json faultBase(const std::string& kind,const std::string& phases,Complex contact={.01,.02}) {
    auto n=exampleNetwork(0);
    n["loads"]=Json::array();n["banks"]=Json::array();n["conductors"]=3;
    n["source"]["z"]={{"a",{.05,.10}},{"b",{.04,.08}},{"c",{.06,.12}}};
    n["segments"][0]["z"]={{"a",{.2,.10}},{"b",{.3,.15}},{"c",{.25,.12}}};
    n["earth_return_z"]={.1,.03};
    n["faults"]={Json{{"id","f1"},{"name","Falla analítica"},{"bus",1},{"kind",kind},
        {"phases",phases},{"enabled",true},{"z",Json::array({contact.real(),contact.imag()})}}};
    return n;
}
Complex seriesPhase(const Json& n,const std::string& phase) {
    return pairComplex(n.at("source").at("z").at(phase))+pairComplex(n.at("segments")[0].at("z").at(phase));
}
void faultAnalytical() {
    for(Complex contact:{Complex{.01,.02},Complex{0.,0.}}) {
        auto n=faultBase("LG","a",contact);
        auto s=solveNetwork(n);
        const Complex ea=phaseSource(n,'a'),ze=pairComplex(n["earth_return_z"]),za=seriesPhase(n,"a");
        const Complex ia=ea/(za+contact+ze);
        near(s.branchCurrents.at("line:s1:a"),ia,"LG: Ea/(Zs+ZL+Zf+Ztierra)");
        near(s.branchCurrents.at("line:s1:b"),0.,"LG: fase b abierta sin carga");
        near(s.branchCurrents.at("line:s1:c"),0.,"LG: fase c abierta sin carga");
        near(s.voltages.at("earth"),ia*ze,"LG: elevación del potencial del retorno de tierra");
        near(s.voltages.at("1:a")-s.voltages.at("earth"),ia*contact,"LG: tensión real de contacto; cero si franco");
        near(s.sourceLossPower,std::norm(ia)*pairComplex(n["source"]["z"]["a"]),"LG: disipación interna de fuente");
        near(s.idealSourcePower,ea*std::conj(ia),"LG: potencia ideal independiente");
        near(s.earthPower,std::norm(ia)*ze,"LG: potencia del retorno a tierra");
        near(s.faultPowers.at("f1"),std::norm(ia)*contact,"LG: potencia de la falla");
        near(s.idealSourcePower,s.sourcePower+s.sourceLossPower,"Separación de origen e interior de fuente");
    }
    {
        auto n=faultBase("LL","ab",{.03,.02});const auto s=solveNetwork(n);
        const auto current=(phaseSource(n,'a')-phaseSource(n,'b'))/(seriesPhase(n,"a")+seriesPhase(n,"b")+Complex{.03,.02});
        near(s.branchCurrents.at("line:s1:a"),current,"LL: Vab dividido por el lazo completo");
        near(s.branchCurrents.at("line:s1:b"),-current,"LL: corriente de retorno por b");
        near(s.branchCurrents.at("line:s1:c"),0.,"LL: fase c sin corriente");
        near(s.earthPower,0.,"LL: no inyecta corriente al retorno de tierra");
        expect(!s.voltages.contains("earth"),"LL no fabrica una conexión a tierra");
    }
    for(const auto& kind:{std::string("LLG"),std::string("3LG")}) {
        auto n=faultBase(kind,kind=="LLG"?"ab":"abc");
        if(kind=="3LG") {
            n["source"]["unbalanced"]=true;
            n["source"]["phases"]={{"a",{{"magnitude_v",220.},{"angle_deg",0.}}},
                {"b",{{"magnitude_v",210.},{"angle_deg",-120.}}},{"c",{{"magnitude_v",230.},{"angle_deg",130.}}}};
        }
        const auto s=solveNetwork(n);
        const auto phases=n["faults"][0]["phases"].get<std::string>();
        Complex numerator{},denominator{},returnCurrent{};
        const auto returnZ=pairComplex(n["faults"][0]["z"])+pairComplex(n["earth_return_z"]);
        denominator=1./returnZ;
        for(char p:phases) {
            const auto z=seriesPhase(n,std::string(1,p));
            numerator+=phaseSource(n,p)/z;denominator+=1./z;
        }
        const auto common=numerator/denominator;
        for(char p:phases) {
            const auto ip=(phaseSource(n,p)-common)/seriesPhase(n,std::string(1,p));
            near(s.branchCurrents.at("line:s1:"+std::string(1,p)),ip,kind+": corriente por admitancias independientes");
            near(s.voltages.at("1:"+std::string(1,p)),common,kind+": fases unidas al mismo punto de falla");
            returnCurrent+=ip;
        }
        near(s.voltages.at("earth"),returnCurrent*pairComplex(n["earth_return_z"]),kind+": retorno de tierra comparte la suma de corrientes");
        near(returnCurrent,common/returnZ,kind+": LCK del punto de falla");
        expect(s.diagnostics.kclRelative<1e-9,kind+": LCK validada por el motor");
        expect(s.diagnostics.powerRelative<1e-9,kind+": balance complejo validado por el motor");
    }
    {
        auto n=faultBase("LG","a");n["faults"][0]["enabled"]=false;
        const auto s=solveNetwork(n);
        for(const auto& [id,current]:s.branchCurrents)near(current,0.,"Falla desconectada: sin carga ni corriente");
        near(s.sourcePower,0.,"Falla desconectada: potencia origen nula");
        expect(!s.voltages.contains("earth"),"La falla apagada no conserva un retorno de tierra ficticio");
    }
    {
        auto n=faultBase("LG","a",0.);n["faults"][0]["bus"]=0;n["earth_return_z"]={0.,0.};
        for(auto p:{"a","b","c"})n["source"]["z"][p]={0.,0.};
        bool failed=false;try{(void)solveNetwork(n);}catch(const NetworkError&){failed=true;}
        expect(failed,"Cortocircuito directo de fuente ideal se rechaza; no se inventa corriente infinita");
    }
}

void persistenceAndAllExamples() {
    const auto root=projectRoot();
    const auto temporary=root/"artifacts"/"io_tests";
    std::filesystem::create_directories(temporary);
    const auto unicodePath=temporary/std::filesystem::path(u8"red con desbalance y ñ.json");
    auto n=exampleNetwork(4);
    saveNetwork(n,unicodePath);
    const auto restored=loadNetwork(unicodePath);
    near(solveNetwork(restored).sourcePower,solveNetwork(n).sourcePower,"Guardar/abrir JSON con ruta Unicode reproduce la red");
    expect(restored["schema_version"]==2,"Guardado normalizado en formato 2");
    auto legacy=exampleNetwork(0);legacy["schema_version"]=1;
    legacy["source"].erase("z");legacy.erase("faults");legacy.erase("earth_return_z");
    saveNetwork(legacy,temporary/"legacy.json");
    auto imported=loadNetwork(temporary/"legacy.json");
    expect(imported["schema_version"]==2,"Importa versión 1 y completa campos de versión 2");
    near(solveNetwork(imported).sourcePower,solveNetwork(exampleNetwork(0)).sourcePower,"Importar versión 1 no cambia el modelo eléctrico");
    for(const auto& [name,network]:exampleNetworks()) {
        const auto s=solveNetwork(network);
        const auto document=solutionJson(s);
        expect(document.at("branches").size()==s.topology.branches.size(),"Exportación contiene todas las ramas: "+name);
        near({document["source_power"]["re"].get<double>(),document["source_power"]["im"].get<double>()},s.sourcePower,"Exporta complejos completos");
        expect(document.dump().find("NaN")==std::string::npos,"JSON de resultados sin números no finitos");
        const auto csv=resultsCsv(s);
        expect(std::count(csv.begin(),csv.end(),'\n')==static_cast<long>(s.topology.branches.size()+1),"CSV contiene una fila por rama y cabecera");
        expect(s.diagnostics.kclRelative<1e-8,"LCK en cada ejemplo: "+name);
        expect(s.diagnostics.powerRelative<1e-8,"Potencia en cada ejemplo: "+name);
        near(s.idealSourcePower,s.sourcePower+s.sourceLossPower,"Potencia de fuente Thevenin: "+name);
    }
    auto empty=faultBase("LG","a");empty["faults"][0]["enabled"]=false;
    const auto emptyJson=solutionJson(solveNetwork(empty));
    expect(emptyJson["source_power_factor"].is_null(),"Consumo nulo exporta FP indefinido como null");
    {
        std::ofstream malformed(temporary/"invalid.json");malformed<<"{red incompleta";
    }
    bool rejected=false;try{(void)loadNetwork(temporary/"invalid.json");}catch(const NetworkError&){rejected=true;}
    expect(rejected,"JSON mal formado produce un error informativo");
    {
        std::ofstream trailing(temporary/"trailing.json");trailing<<n.dump()<<" texto sobrante";
    }
    rejected=false;try{(void)loadNetwork(temporary/"trailing.json");}catch(const NetworkError&){rejected=true;}
    expect(rejected,"No se acepta texto sobrante tras un objeto JSON válido");
}
}

int main() {
    try {
        pythonParity();faultAnalytical();persistenceAndAllExamples();
        std::cout<<"integration: "<<checks<<" comprobaciones aprobadas\n";
        return 0;
    }catch(const std::exception& error) {
        std::cerr<<"integration: FALLO tras "<<checks<<" comprobaciones: "<<error.what()<<'\n';
        return 1;
    }
}
