// Punto de entrada sin interfaz para reproducir cálculos y exportar figuras.
#include "radial/core.hpp"
#include "radial/io.hpp"
#include "radial/visual.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#endif
static std::filesystem::path utf8Path(const char* value){return std::filesystem::path(reinterpret_cast<const char8_t*>(value));}
int main(int argc,char** argv){
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    // Windows suministra argv en la página ANSI. Convertir la línea nativa evita
    // perder tildes/ñ en rutas aunque la terminal no use UTF-8.
    int wideCount=0;auto wideArgs=CommandLineToArgvW(GetCommandLineW(),&wideCount);
    std::vector<std::string> utfArgs;
    for(int i=0;i<wideCount;++i){int size=WideCharToMultiByte(CP_UTF8,0,wideArgs[i],-1,nullptr,0,nullptr,nullptr);std::string arg(size,'\0');WideCharToMultiByte(CP_UTF8,0,wideArgs[i],-1,arg.data(),size,nullptr,nullptr);arg.pop_back();utfArgs.push_back(std::move(arg));}
    LocalFree(wideArgs);std::vector<char*> pointers;for(auto& a:utfArgs)pointers.push_back(a.data());argc=wideCount;argv=pointers.data();
#endif
    try{
        radial::Json network;std::filesystem::path input,output,all;int example=1;bool list=false,writeScenarios=false;
        for(int i=1;i<argc;++i){std::string a=argv[i];if(a=="--scenario"&&i+1<argc)example=std::stoi(argv[++i]);else if(a=="--solve"&&i+1<argc)input=utf8Path(argv[++i]);else if(a=="--output"&&i+1<argc)output=utf8Path(argv[++i]);else if(a=="--export-all"&&i+1<argc)all=utf8Path(argv[++i]);else if(a=="--list")list=true;else if(a=="--write-scenarios"&&i+1<argc){all=utf8Path(argv[++i]);writeScenarios=true;}else{std::cerr<<"Uso: radial_cli --list | --scenario N | --solve red.json [--output resultados.json] [--export-all carpeta]\n";return 2;}}
        auto examples=radial::exampleNetworks();if(list){for(std::size_t i=0;i<examples.size();++i)std::cout<<i+1<<". "<<examples[i].first<<'\n';return 0;}
        if(writeScenarios){std::filesystem::create_directories(all);for(std::size_t i=0;i<examples.size();++i)radial::saveNetwork(examples[i].second,all/(std::to_string(i+1)+"_caso.json"));return 0;}
        network=input.empty()?radial::exampleNetwork(static_cast<std::size_t>(example-1)):radial::loadNetwork(input);auto solution=radial::solveNetwork(network);auto result=radial::solutionJson(solution);
        if(output.empty())std::cout<<result.dump(2)<<'\n';else{std::ofstream out(output);out<<result.dump(2);if(!out)throw std::runtime_error("No se pudo escribir el resultado.");}
        if(!all.empty() && network.contains("buses")){
            std::filesystem::create_directories(all);
            radial::saveNetwork(network,all/"red.json");
            std::ofstream(all/"resultados.json")<<result.dump(2);
            std::ofstream(all/"ramas.csv",std::ios::binary)<<radial::resultsCsv(solution);
            std::cerr<<"Red v3: se exportaron tablas. Usa el editor Qt para el diagrama PDF.\n";
        }else if(!all.empty()){std::filesystem::create_directories(all);radial::visual::PlotOptions options;options.bus=static_cast<int>(network["segments"].size());options.segmentId=network["segments"].back()["id"];if(!network["loads"].empty())options.loadId=network["loads"].back()["id"];
            std::string names[]={"circuito","caidas","fase_linea","corrientes","potencias","perfil","resultados"};
            for(int i=0;i<7;++i){auto scene=radial::visual::makeScene(static_cast<radial::visual::View>(i),solution,options,1200,760);std::ofstream(all/(names[i]+".svg"))<<radial::visual::exportSvg(scene);}
            radial::saveNetwork(network,all/"red.json");std::ofstream(all/"resultados.json")<<result.dump(2);std::ofstream(all/"ramas.csv",std::ios::binary)<<radial::resultsCsv(solution);
        }
        return 0;
    }catch(const std::exception& e){std::cerr<<"Error: "<<e.what()<<'\n';return 1;}
}
