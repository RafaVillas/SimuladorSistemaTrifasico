#include "app_win32.hpp"
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>
#include <algorithm>
#include <fstream>
#include <cmath>
#include <numeric>
#include <sstream>

using radial::Json;
using radial::Solution;
using radial::visual::View;
namespace {
enum Id { Scenarios=101,LoadScenario,Open,Save,Export,Help,Source,Lines,
    Devices=200,AddLoad,AddBank,AddFault,Edit,Toggle,Remove,Compensate,
    Demand=230,CapScale,DemandText,CapText,
    Views=300,Bus,Segment,Phase,Reference,LoadReference,Rotation,RotationText,Animate,ShowAll,
    Snapshot=330,ClearComparison,WithoutBanks,Fit,Metrics,Status };
struct State {
    HWND window{},canvas{};std::map<int,HWND> controls;Json network;
    std::optional<Solution> solution,comparison;std::vector<std::pair<std::string,Json>> examples;
    radial::visual::PlotOptions options;View view{View::VoltageChain};
    std::vector<std::pair<std::string,int>> deviceRows;std::vector<std::string> references,loadIds;
    std::string selectedDevice,error;double demand=1,capacitors=1,panX=0,panY=0,canvasZoom=1;
    bool changing=false,dragging=false;POINT dragStart{};double startPanX{},startPanY{};
    radial::visual::Scene scene;std::filesystem::path snapshot;bool check=false;int exitCode=0;
};
State app;

HWND control(int id,const wchar_t* cls,const std::wstring& t,DWORD style=0){
    HWND h=CreateWindowExW(cls==std::wstring(L"LISTBOX")?WS_EX_CLIENTEDGE:0,cls,t.c_str(),WS_CHILD|WS_VISIBLE|style,
        0,0,100,28,app.window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
    SendMessageW(h,WM_SETFONT,reinterpret_cast<WPARAM>(gui::uiFont),TRUE);app.controls[id]=h;return h;
}
void place(int id,int x,int y,int w,int h=28){MoveWindow(app.controls.at(id),x,y,w,h,TRUE);}
void text(int id,const std::wstring& s){SetWindowTextW(app.controls.at(id),s.c_str());}
void items(int id,const std::vector<std::wstring>& labels,int index=0){auto h=app.controls.at(id);SendMessageW(h,CB_RESETCONTENT,0,0);for(auto& s:labels)SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s.c_str()));if(!labels.empty())SendMessageW(h,CB_SETCURSEL,std::clamp(index,0,static_cast<int>(labels.size())-1),0);}
int selected(int id){return static_cast<int>(SendMessageW(app.controls.at(id),CB_GETCURSEL,0,0));}
Json effective(){return radial::editing::effective(app.network,app.demand,app.capacitors);}
void error(const std::exception& e){MessageBoxW(app.window,gui::wide(e.what()).c_str(),L"Revisa la red",MB_ICONINFORMATION);}
void render(){InvalidateRect(app.canvas,nullptr,FALSE);}
void boundViewport(){RECT r;GetClientRect(app.canvas,&r);radial::visual::Viewport v{app.canvasZoom,app.panX,app.panY};v.constrain(r.right,r.bottom,app.scene.width,app.scene.height);app.canvasZoom=v.zoom;app.panX=v.x;app.panY=v.y;}
std::wstring scientific(double value){std::wostringstream out;out.setf(std::ios::scientific);out.precision(2);out<<value;return out.str();}
void status(){
    auto s=app.solution?L"Origen: "+gui::powerText(app.solution->sourcePower)+L"   FP="+gui::format(radial::powerFactor(app.solution->sourcePower),5):L"Sin solución válida";
    if(app.solution){radial::Complex line{};for(auto& [id,p]:app.solution->segmentPowers)line+=p;
        s+=L"   Conductores: "+gui::format(line.real(),3)+L" W";
        if(std::abs(app.solution->sourceLossPower)>1e-8)s+=L"   Z de fuente: "+gui::format(app.solution->sourceLossPower.real(),3)+L" W";
        s+=L"\r\nLCK rel="+scientific(app.solution->diagnostics.kclRelative)+L"   Balance rel="+scientific(app.solution->diagnostics.powerRelative);
        if(app.comparison)s+=L"   Comparación guardada: FP="+gui::format(radial::powerFactor(app.comparison->sourcePower),5);
    }
    text(Metrics,s);text(DemandText,L"Demanda: admitancias × "+gui::format(app.demand,2));text(CapText,L"Capacidad de bancos × "+gui::format(app.capacitors,2));
    text(RotationText,L"Giro visual "+gui::format(app.options.rotationDegrees,0)+L"°");
    text(Status,app.error.empty()?L"Fasores RMS · rueda: ampliar · arrastrar sólo con zoom, dentro del contenido · Ajustar: vista completa · SVG: gráfico del cálculo":gui::wide(app.error));
}
void solve(){try{app.solution=radial::solveNetwork(effective());app.error.clear();}catch(const std::exception& e){app.solution.reset();app.error=e.what();}status();render();}
void contexts(){
    app.changing=true;int buses=static_cast<int>(app.network["segments"].size());app.options.bus=std::clamp(app.options.bus,0,buses);
    std::vector<std::wstring> names;for(int b=0;b<=buses;++b)names.push_back(L"Barra "+std::to_wstring(b));items(Bus,names,app.options.bus);
    names.clear();int segIndex=0,i=0;for(auto& s:app.network["segments"]){names.push_back(gui::wide(s.at("id").get<std::string>()));if(s.at("id").get<std::string>()==app.options.segmentId)segIndex=i;++i;}items(Segment,names,segIndex);app.options.segmentId=app.network["segments"].at(segIndex).at("id");
    names={L"Fase a",L"Fase b",L"Fase c"};items(Phase,names,static_cast<int>(app.options.phase[0]-'a'));
    app.references={"source","local","ll"};names={L"Fase–n₀ de fuente",L"Fase–neutro local N",L"Línea–línea (perfil)"};
    if(app.solution)for(auto& [id,node]:app.solution->topology.nodes)if(node.kind=="star"&&node.bus==app.options.bus){auto ref=id.substr(0,id.rfind(':'));app.references.push_back(ref);names.push_back(L"Estrella flotante "+gui::wide(node.owner));}
    auto ref=std::find(app.references.begin(),app.references.end(),app.options.reference);int refIndex=ref==app.references.end()?0:static_cast<int>(ref-app.references.begin());items(Reference,names,refIndex);app.options.reference=app.references[refIndex];
    app.loadIds={""};names={L"Corrientes de línea"};int loadIndex=0;
    for(auto& d:app.network["loads"]){app.loadIds.push_back(d.at("id"));names.push_back(gui::wide(d.value("name",d.at("id").get<std::string>())));if(d.at("id").get<std::string>()==app.options.loadId)loadIndex=static_cast<int>(app.loadIds.size())-1;}
    items(LoadReference,names,loadIndex);app.options.loadId=app.loadIds[loadIndex];
    app.deviceRows.clear();auto list=app.controls.at(Devices);SendMessageW(list,LB_RESETCONTENT,0,0);int current=-1;
    for(auto category:{"loads","banks","faults"}){auto& devices=app.network[category];for(int index=0;index<static_cast<int>(devices.size());++index){auto& d=devices[index];std::string id=d.at("id");std::string unique=std::string(category)+":"+id;
        auto conn=d.value("kind",d.value("connection",std::string("")));auto display=(d.value("enabled",true)?L"● ":L"○ ")+std::wstring(L"B")+std::to_wstring(d.at("bus").get<int>())+L" · "+gui::wide(conn)+L" · "+gui::wide(d.value("name",id));
        SendMessageW(list,LB_ADDSTRING,0,reinterpret_cast<LPARAM>(display.c_str()));app.deviceRows.push_back({category,index});if(unique==app.selectedDevice)current=static_cast<int>(app.deviceRows.size())-1;
    }}
    if(current<0&&!app.deviceRows.empty())current=0;SendMessageW(list,LB_SETCURSEL,current,0);
    EnableWindow(app.controls.at(ShowAll),app.view==View::VoltageChain);
    app.changing=false;status();
}
bool adopt(const Json& n,bool reset=false){try{auto candidate=radial::solveNetwork(n);auto normalized=candidate.topology.network;
    auto actual=radial::solveNetwork(radial::editing::effective(normalized,reset?1.:app.demand,reset?1.:app.capacitors));
    app.network=std::move(normalized);app.solution=std::move(actual);app.error.clear();
    if(reset){app.demand=app.capacitors=1;SendMessageW(app.controls.at(Demand),TBM_SETPOS,TRUE,100);SendMessageW(app.controls.at(CapScale),TBM_SETPOS,TRUE,100);}
    contexts();render();return true;
}catch(const std::exception& e){error(e);return false;}}

std::optional<std::filesystem::path> fileDialog(bool save,const wchar_t* filter,const wchar_t* extension,const wchar_t* title){
    wchar_t path[32768]{};OPENFILENAMEW of{};of.lStructSize=sizeof(of);of.hwndOwner=app.window;of.lpstrFilter=filter;of.lpstrFile=path;of.nMaxFile=32768;of.lpstrDefExt=extension;of.lpstrTitle=title;of.Flags=OFN_EXPLORER|OFN_PATHMUSTEXIST|(save?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
    if(save?GetSaveFileNameW(&of):GetOpenFileNameW(&of))return std::filesystem::path(path);return {};
}
void exportView(){try{if(!app.solution)throw radial::NetworkError("Corrige la red antes de exportar.");auto p=fileDialog(true,L"Gráfico vectorial SVG\0*.svg\0Todos\0*.*\0",L"svg",L"Exportar gráfico y resultados");if(!p)return;
    RECT r;GetClientRect(app.canvas,&r);auto scene=radial::visual::makeScene(app.view,*app.solution,app.options,std::max(900L,r.right),std::max(580L,r.bottom),app.comparison?&*app.comparison:nullptr);
    std::ofstream out(*p);out<<radial::visual::exportSvg(scene);if(!out)throw radial::NetworkError("No se pudo escribir el SVG.");
    auto csv=*p;csv.replace_extension(".csv");std::ofstream(csv,std::ios::binary)<<radial::resultsCsv(*app.solution);
    auto result=*p;result.replace_extension(".resultados.json");std::ofstream(result)<<radial::solutionJson(*app.solution).dump(2);
    auto net=*p;net.replace_extension(".red.json");radial::saveNetwork(effective(),net);
    text(Status,L"Exportados: SVG + tabla CSV + resultados JSON + red reproducible.");
}catch(const std::exception& e){error(e);}}
void selection(){int i=static_cast<int>(SendMessageW(app.controls.at(Devices),LB_GETCURSEL,0,0));if(i<0||i>=static_cast<int>(app.deviceRows.size()))return;
    auto [cat,idx]=app.deviceRows[i];auto& d=app.network[cat][idx];app.selectedDevice=cat+":"+d.at("id").get<std::string>();app.options.bus=d.at("bus");if(cat=="loads")app.options.loadId=d.at("id");
    contexts();render();
}
void editSelected(){int i=static_cast<int>(SendMessageW(app.controls.at(Devices),LB_GETCURSEL,0,0));if(i<0||i>=static_cast<int>(app.deviceRows.size()))return;auto [c,index]=app.deviceRows[i];
    std::optional<Json> n;if(c=="loads")n=gui::loadDialog(app.window,app.network,index);else if(c=="banks")n=gui::bankDialog(app.window,app.network,index);else n=gui::faultDialog(app.window,app.network,index);if(n)adopt(*n);
}
void command(int id,int code){
    if(app.changing)return;
    try {
    if(id==LoadScenario){int i=selected(Scenarios);app.options.bus=1;app.options.loadId="";adopt(app.examples.at(i).second,true);app.panX=app.panY=0;app.canvasZoom=1;}
    else if(id==Source){if(auto n=gui::sourceDialog(app.window,app.network))adopt(*n);}
    else if(id==Lines){int seg=std::max(0,selected(Segment));if(auto n=gui::lineDialog(app.window,app.network,seg))adopt(*n);}
    else if(id==AddLoad){if(auto n=gui::loadDialog(app.window,app.network)){app.selectedDevice="loads:"+n->at("loads").back().at("id").get<std::string>();adopt(*n);}}
    else if(id==AddBank){if(auto n=gui::bankDialog(app.window,app.network)){app.selectedDevice="banks:"+n->at("banks").back().at("id").get<std::string>();adopt(*n);}}
    else if(id==AddFault){if(auto n=gui::faultDialog(app.window,app.network)){app.selectedDevice="faults:"+n->at("faults").back().at("id").get<std::string>();adopt(*n);}}
    else if(id==Devices&&(code==LBN_SELCHANGE||code==LBN_DBLCLK)){selection();if(code==LBN_DBLCLK)editSelected();}
    else if(id==Edit)editSelected();
    else if(id==Toggle||id==Remove){int i=static_cast<int>(SendMessageW(app.controls.at(Devices),LB_GETCURSEL,0,0));if(i>=0&&i<static_cast<int>(app.deviceRows.size())){auto [c,index]=app.deviceRows[i];auto n=app.network;if(id==Remove)n[c].erase(index);else n[c][index]["enabled"]=!n[c][index].value("enabled",true);adopt(n);}}
    else if(id==Compensate){if(auto proposal=gui::compensationDialog(app.window,effective())){app.comparison=proposal->before;adopt(proposal->network,true);text(Status,L"Banco instalado. FP alcanzado = "+gui::format(proposal->achievedPf,6)+L"; se conserva el estado anterior.");}}
    else if(id==Snapshot&&app.solution){app.comparison=*app.solution;status();render();}
    else if(id==ClearComparison){app.comparison.reset();status();render();}
    else if(id==WithoutBanks){auto n=effective();for(auto& d:n["banks"])d["enabled"]=false;app.comparison=radial::solveNetwork(n);status();render();}
    else if(id==Fit){app.canvasZoom=1;app.panX=app.panY=0;render();}
    else if(id==Bus&&code==CBN_SELCHANGE){app.options.bus=selected(Bus);contexts();render();}
    else if(id==Segment&&code==CBN_SELCHANGE){app.options.segmentId=app.network["segments"].at(selected(Segment)).at("id");render();}
    else if(id==Phase&&code==CBN_SELCHANGE){app.options.phase=std::string(1,"abc"[selected(Phase)]);render();}
    else if(id==Reference&&code==CBN_SELCHANGE){app.options.reference=app.references.at(selected(Reference));render();}
    else if(id==LoadReference&&code==CBN_SELCHANGE){app.options.loadId=app.loadIds.at(selected(LoadReference));render();}
    else if(id==ShowAll){app.options.showAll=SendMessageW(app.controls.at(ShowAll),BM_GETCHECK,0,0)==BST_CHECKED;render();}
    else if(id==Open){auto p=fileDialog(false,L"Red trifásica JSON\0*.json\0Todos\0*.*\0",L"json",L"Abrir red · admite JSON del simulador Python");if(p){auto red=radial::loadNetwork(*p);if(red.contains("buses"))throw radial::NetworkError("Abre la red de formato 3 con SimuladorTrifasico (Qt).");adopt(red,true);}}
    else if(id==Save){auto p=fileDialog(true,L"Red trifásica JSON\0*.json\0",L"json",L"Guardar configuración efectiva");if(p)radial::saveNetwork(effective(),*p);}
    else if(id==Export)exportView();
    else if(id==Help){auto exe=std::filesystem::path([](){wchar_t p[MAX_PATH];GetModuleFileNameW(nullptr,p,MAX_PATH);return std::wstring(p);}());auto folder=exe.parent_path();
        for(int i=0;i<5&&!std::filesystem::exists(folder/L"README.md");++i)folder=folder.parent_path();auto readme=folder/L"README.md";
        auto result=reinterpret_cast<INT_PTR>(ShellExecuteW(app.window,L"open",readme.c_str(),nullptr,nullptr,SW_SHOWNORMAL));
        if(result<=32){auto argument=L"\""+readme.wstring()+L"\"";ShellExecuteW(app.window,L"open",L"notepad.exe",argument.c_str(),nullptr,SW_SHOWNORMAL);}
    }
    }catch(const std::exception& e){error(e);}
}

LRESULT CALLBACK canvasProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_PAINT||m==WM_PRINTCLIENT){PAINTSTRUCT ps{};HDC dc=m==WM_PAINT?BeginPaint(h,&ps):reinterpret_cast<HDC>(wp);RECT r;GetClientRect(h,&r);
        HDC mem=CreateCompatibleDC(dc);HBITMAP bitmap=CreateCompatibleBitmap(dc,std::max(1L,r.right),std::max(1L,r.bottom));auto old=SelectObject(mem,bitmap);FillRect(mem,&r,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
        try{if(app.solution){app.scene=radial::visual::makeScene(app.view,*app.solution,app.options,std::max(800L,r.right),std::max(540L,r.bottom),app.comparison?&*app.comparison:nullptr);boundViewport();gui::paintScene(mem,app.scene,r.right,r.bottom,app.canvasZoom,app.panX,app.panY);}
        else{SelectObject(mem,gui::uiFont);SetBkMode(mem,TRANSPARENT);auto t=L"No se muestran resultados de otra red.\r\n\r\n"+gui::wide(app.error);RECT txt{30,30,r.right-30,r.bottom-30};DrawTextW(mem,t.c_str(),-1,&txt,DT_WORDBREAK);}}
        catch(const std::exception& e){auto t=gui::wide(e.what());SetBkMode(mem,TRANSPARENT);TextOutW(mem,20,30,t.c_str(),static_cast<int>(t.size()));}
        BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);if(m==WM_PAINT)EndPaint(h,&ps);return 0;
    }
    if(m==WM_ERASEBKGND)return 1;
    if(m==WM_MOUSEWHEEL){RECT r;GetClientRect(h,&r);POINT cursor{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&cursor);radial::visual::Viewport v{app.canvasZoom,app.panX,app.panY};v.zoomAt(GET_WHEEL_DELTA_WPARAM(wp)>0?1.15:1./1.15,cursor.x,cursor.y,r.right,r.bottom,app.scene.width,app.scene.height);app.canvasZoom=v.zoom;app.panX=v.x;app.panY=v.y;render();return 0;}
    if(m==WM_LBUTTONDOWN){if(app.canvasZoom<=1)return 0;app.dragging=true;app.dragStart={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};SetCapture(h);SetCursor(LoadCursor(nullptr,IDC_SIZEALL));return 0;}
    if(m==WM_MOUSEMOVE&&app.dragging){RECT r;GetClientRect(h,&r);radial::visual::Viewport v{app.canvasZoom,app.panX,app.panY};v.move(GET_X_LPARAM(lp)-app.dragStart.x,GET_Y_LPARAM(lp)-app.dragStart.y,r.right,r.bottom,app.scene.width,app.scene.height);app.panX=v.x;app.panY=v.y;app.dragStart={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};render();return 0;}
    if(m==WM_LBUTTONUP){app.dragging=false;ReleaseCapture();return 0;}
    return DefWindowProcW(h,m,wp,lp);
}
void layout(){RECT r;GetClientRect(app.window,&r);int w=r.right,h=r.bottom,side=300,x=side+16,cw=std::max(600,w-x-14);
    place(Scenarios,16,16,std::max(360,w-950),400);int bx=std::max(390,w-565);place(LoadScenario,bx,16,100);place(Open,bx+108,16,80);place(Save,bx+196,16,80);place(Export,bx+284,16,130);place(Help,bx+422,16,115);
    place(Metrics,16,58,w-30,53);
    place(Source,16,124,130,30);place(Lines,154,124,145,30);
    place(Devices,16,165,283,std::max(120,h-530));int y=165+std::max(120,h-530)+10;
    place(AddLoad,16,y,90,31);place(AddBank,112,y,90,31);place(AddFault,208,y,90,31);
    place(Edit,16,y+39,90,30);place(Toggle,112,y+39,90,30);place(Remove,208,y+39,90,30);
    place(Compensate,16,y+80,282,32);place(DemandText,16,y+128,282,22);place(Demand,16,y+151,282,30);
    place(CapText,16,y+190,282,22);place(CapScale,16,y+213,282,30);
    place(Snapshot,16,y+253,137,30);place(ClearComparison,161,y+253,137,30);place(WithoutBanks,16,y+291,282,30);
    place(Views,x,122,cw,30);place(Bus,x,165,112,250);place(Segment,x+120,165,100,250);place(Phase,x+228,165,100,250);place(Reference,x+336,165,std::max(210,cw-474),300);place(Fit,x+cw-130,165,130,28);
    place(LoadReference,x,204,260,300);place(RotationText,x+275,207,125,22);place(Rotation,x+405,203,std::max(120,cw-655),30);place(Animate,x+cw-240,204,100,28);place(ShowAll,x+cw-134,204,134,28);
    MoveWindow(app.canvas,x,244,cw,std::max(180,h-285),TRUE);place(Status,16,h-31,w-30,25);render();
}
void createControls(){
    control(Scenarios,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);std::vector<std::wstring> names;for(auto& [name,n]:app.examples)names.push_back(gui::wide(name));items(Scenarios,names);
    for(auto [id,t]:std::vector<std::pair<int,std::wstring>>{{LoadScenario,L"Cargar caso"},{Open,L"Abrir"},{Save,L"Guardar"},{Export,L"Exportar SVG"},{Help,L"Documentación"},{Source,L"Fuente / tierra"},{Lines,L"Tramos de línea"},{AddLoad,L"+ Carga"},{AddBank,L"+ Banco"},{AddFault,L"+ Falla"},{Edit,L"Editar"},{Toggle,L"Conectar / no"},{Remove,L"Eliminar"},{Compensate,L"Proponer compensación de FP"},{Snapshot,L"Guardar antes"},{ClearComparison,L"Quitar antes"},{WithoutBanks,L"Comparar sin bancos"},{Fit,L"Ajustar vista"}})control(id,L"BUTTON",t,BS_PUSHBUTTON|WS_TABSTOP);
    control(Metrics,L"STATIC",L"",SS_LEFT);control(Status,L"STATIC",L"",SS_LEFT);control(DemandText,L"STATIC",L"");control(CapText,L"STATIC",L"");control(RotationText,L"STATIC",L"");
    control(Devices,L"LISTBOX",L"",WS_VSCROLL|LBS_NOTIFY|LBS_NOINTEGRALHEIGHT|WS_TABSTOP);
    for(int id:{Bus,Segment,Phase,Reference,LoadReference})control(id,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
    control(Animate,L"BUTTON",L"Animar giro",BS_AUTOCHECKBOX|WS_TABSTOP);control(ShowAll,L"BUTTON",L"Tres fases",BS_AUTOCHECKBOX|WS_TABSTOP);
    control(Views,WC_TABCONTROLW,L"",WS_TABSTOP);int index=0;for(auto title:{L"Circuito",L"Caídas de tensión",L"Fase y línea",L"Corrientes",L"Potencias",L"Perfil",L"Resultados"}){TCITEMW item{};item.mask=TCIF_TEXT;item.pszText=const_cast<wchar_t*>(title);TabCtrl_InsertItem(app.controls[Views],index++,&item);}TabCtrl_SetCurSel(app.controls[Views],1);
    for(int id:{Demand,CapScale,Rotation}){auto h=control(id,TRACKBAR_CLASSW,L"",TBS_HORZ|TBS_NOTICKS|WS_TABSTOP);SendMessageW(h,TBM_SETRANGE,TRUE,MAKELONG(0,id==Rotation?360:400));SendMessageW(h,TBM_SETPOS,TRUE,id==Rotation?180:100);SendMessageW(h,TBM_SETPAGESIZE,0,10);}
    app.canvas=CreateWindowExW(WS_EX_CLIENTEDGE,L"RadialCanvas",L"Gráfico eléctrico",WS_CHILD|WS_VISIBLE,320,240,900,500,app.window,nullptr,GetModuleHandleW(nullptr),nullptr);
}
int nativeChecks(){
    int count=0;auto check=[&](bool yes,const char* what){if(!yes)throw std::runtime_error(what);++count;};
    check(app.solution.has_value(),"initial solution");check(app.controls.size()>=30,"native controls");
    gui::automaticDialogAccept=true;
    auto n=gui::loadDialog(app.window,app.network);check(n.has_value()&&n->at("loads").size()==app.network["loads"].size()+1,"load add dialog");
    check(adopt(*n),"adopt load");auto b=gui::bankDialog(app.window,app.network);check(b.has_value()&&b->at("banks").size()==1,"bank dialog");check(adopt(*b),"adopt bank");
    check(gui::sourceDialog(app.window,app.network).has_value(),"source dialog");check(gui::lineDialog(app.window,app.network).has_value(),"line dialog");
    auto f=gui::faultDialog(app.window,app.network);check(f.has_value()&&f->at("faults").size()==1,"fault dialog");
    auto proposal=gui::compensationDialog(app.window,app.network);check(proposal.has_value(),"compensation dialog");gui::automaticDialogAccept=false;
    app.comparison=app.solution;app.demand=1.2;solve();check(app.solution.has_value(),"live demand");
    for(int i=0;i<7;++i){auto sc=radial::visual::makeScene(static_cast<View>(i),*app.solution,app.options,1000,650,&*app.comparison);check(!sc.items.empty(),"native scene view");}
    app.scene=radial::visual::makeScene(View::VoltageChain,*app.solution,app.options,1000,650);app.canvasZoom=1;boundViewport();
    SendMessageW(app.canvas,WM_LBUTTONDOWN,0,MAKELPARAM(300,200));check(!app.dragging,"no pan at fit");
    POINT cursor{300,200};ClientToScreen(app.canvas,&cursor);
    SendMessageW(app.canvas,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(cursor.x,cursor.y));check(app.canvasZoom>1,"wheel zoom");
    SendMessageW(app.canvas,WM_LBUTTONDOWN,0,MAKELPARAM(300,200));SendMessageW(app.canvas,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(12000,12000));SendMessageW(app.canvas,WM_LBUTTONUP,0,MAKELPARAM(12000,12000));
    RECT area;GetClientRect(app.canvas,&area);auto scale=radial::visual::Viewport::fit(area.right,area.bottom,app.scene.width,app.scene.height)*app.canvasZoom;
    check(app.scene.width*scale<=area.right||app.panX<=1e-9,"pan cannot leave left edge");check(app.scene.height*scale<=area.bottom||app.panY<=1e-9,"pan cannot leave top edge");
    for(int i=0;i<10;++i)SendMessageW(app.canvas,WM_MOUSEWHEEL,MAKEWPARAM(0,static_cast<WORD>(-WHEEL_DELTA)),MAKELPARAM(cursor.x,cursor.y));check(app.canvasZoom==1,"wheel cannot shrink below fit");
    auto p=std::filesystem::current_path()/"artifacts";std::filesystem::create_directories(p);std::ofstream(p/"ui-check.json")<<Json{{"passed",count},{"failed",0},{"native_controls",app.controls.size()}}.dump(2);return 0;
}
LRESULT CALLBACK mainProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_CREATE){app.window=h;createControls();app.network=radial::validateNetwork(app.network);app.solution=radial::solveNetwork(app.network);contexts();SetTimer(h,1,60,nullptr);return 0;}
    if(m==WM_SIZE){if(app.canvas)layout();return 0;}
    if(m==WM_GETMINMAXINFO){auto p=reinterpret_cast<MINMAXINFO*>(lp);p->ptMinTrackSize={1120,720};return 0;}
    if(m==WM_COMMAND){command(LOWORD(wp),HIWORD(wp));return 0;}
    if(m==WM_NOTIFY){auto n=reinterpret_cast<NMHDR*>(lp);if(n->idFrom==Views&&n->code==TCN_SELCHANGE){app.view=static_cast<View>(TabCtrl_GetCurSel(app.controls.at(Views)));EnableWindow(app.controls.at(ShowAll),app.view==View::VoltageChain);app.canvasZoom=1;app.panX=app.panY=0;render();}return 0;}
    if(m==WM_HSCROLL){auto hCtrl=reinterpret_cast<HWND>(lp);if(hCtrl==app.controls[Demand]){app.demand=SendMessageW(hCtrl,TBM_GETPOS,0,0)/100.;solve();contexts();}else if(hCtrl==app.controls[CapScale]){app.capacitors=SendMessageW(hCtrl,TBM_GETPOS,0,0)/100.;solve();contexts();}else if(hCtrl==app.controls[Rotation]){app.options.rotationDegrees=SendMessageW(hCtrl,TBM_GETPOS,0,0)-180.;status();render();}return 0;}
    if(m==WM_TIMER){if(SendMessageW(app.controls[Animate],BM_GETCHECK,0,0)==BST_CHECKED){app.options.rotationDegrees+=1.5;if(app.options.rotationDegrees>180)app.options.rotationDegrees-=360;SendMessageW(app.controls[Rotation],TBM_SETPOS,TRUE,static_cast<LPARAM>(app.options.rotationDegrees+180));status();render();}return 0;}
    if(m==WM_APP+1){try{if(app.check)app.exitCode=nativeChecks();if(!app.snapshot.empty()){layout();UpdateWindow(h);if(!gui::saveWindowBmp(h,app.snapshot))app.exitCode=1;}}catch(const std::exception& e){app.exitCode=1;std::ofstream("native_check_error.txt")<<e.what();}DestroyWindow(h);return 0;}
    if(m==WM_ERASEBKGND||m==WM_PRINTCLIENT){RECT r;GetClientRect(h,&r);FillRect(reinterpret_cast<HDC>(wp),&r,GetSysColorBrush(COLOR_WINDOW));return 1;}
    if(m==WM_DESTROY){KillTimer(h,1);PostQuitMessage(app.exitCode);return 0;}
    return DefWindowProcW(h,m,wp,lp);
}
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show){
    SetProcessDPIAware();ULONG_PTR token;Gdiplus::GdiplusStartupInput input;Gdiplus::GdiplusStartup(&token,&input,nullptr);
    INITCOMMONCONTROLSEX common{sizeof(common),ICC_STANDARD_CLASSES|ICC_TAB_CLASSES|ICC_BAR_CLASSES};InitCommonControlsEx(&common);
    gui::uiFont=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    int exit=0;
    try{app.examples=radial::exampleNetworks();int example=0;bool hidden=false;int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
        for(int i=1;i<argc;++i){std::wstring a=argv[i];if(a==L"--scenario"&&i+1<argc)example=std::stoi(argv[++i])-1;
            else if(a==L"--snapshot"&&i+1<argc){app.snapshot=argv[++i];hidden=true;}
            else if(a==L"--ui-check"){app.check=true;hidden=true;}
            else if(a==L"--view"&&i+1<argc){auto v=std::wstring(argv[++i]);std::vector<std::wstring> names={L"circuit",L"drop",L"phase",L"current",L"power",L"profile",L"results"};auto it=std::find(names.begin(),names.end(),v);if(it!=names.end())app.view=static_cast<View>(it-names.begin());}
        }LocalFree(argv);app.network=app.examples.at(example).second;app.options.bus=static_cast<int>(app.network["segments"].size());
        WNDCLASSW canvas{};canvas.lpfnWndProc=canvasProc;canvas.hInstance=instance;canvas.lpszClassName=L"RadialCanvas";canvas.hCursor=LoadCursor(nullptr,IDC_CROSS);RegisterClassW(&canvas);
        WNDCLASSW main{};main.lpfnWndProc=mainProc;main.hInstance=instance;main.lpszClassName=L"RadialLaboratory";main.hCursor=LoadCursor(nullptr,IDC_ARROW);main.hIcon=LoadIcon(nullptr,IDI_APPLICATION);main.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&main);
        int width=hidden?1500:std::min(1500,GetSystemMetrics(SM_CXSCREEN)-40),height=hidden?940:std::min(940,GetSystemMetrics(SM_CYSCREEN)-70);
        HWND window=CreateWindowExW(0,L"RadialLaboratory",L"Laboratorio trifásico C++ · IEE2123",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,width,height,nullptr,nullptr,instance,nullptr);
        if(!window)throw std::runtime_error("No se pudo crear la ventana nativa.");layout();SendMessageW(app.controls[Scenarios],CB_SETCURSEL,example,0);TabCtrl_SetCurSel(app.controls[Views],static_cast<int>(app.view));
        ShowWindow(window,hidden?SW_HIDE:show);UpdateWindow(window);if(hidden)PostMessageW(window,WM_APP+1,0,0);
        MSG msg{};while(GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}exit=static_cast<int>(msg.wParam);
    }catch(const std::exception& e){MessageBoxW(nullptr,gui::wide(e.what()).c_str(),L"Laboratorio trifásico",MB_ICONERROR);exit=1;}
    DeleteObject(gui::uiFont);Gdiplus::GdiplusShutdown(token);return exit;
}
