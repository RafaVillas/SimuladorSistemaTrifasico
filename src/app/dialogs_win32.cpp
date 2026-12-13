#include "app_win32.hpp"
#include <algorithm>
#include <functional>
#include <cmath>
#include <map>
namespace gui {
using radial::Json;
bool automaticDialogAccept=false;
HFONT uiFont=nullptr;
namespace {
struct Control { HWND input{},label{}; int id{}; };
struct Form {
    HWND window{},owner{};int width{},height{};bool done=false,accepted=false;
    std::map<std::string,Control> fields;
    std::function<void()> submit;
    std::function<void(const std::string&,int)> change;
    std::wstring title,acceptCaption=L"Aplicar";
    Form(HWND parent,const std::wstring& caption,int w,int h):owner(parent),width(w),height(h),title(caption){}
    static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM wp,LPARAM lp) {
        auto* f=reinterpret_cast<Form*>(GetWindowLongPtrW(h,GWLP_USERDATA));
        if(m==WM_NCCREATE){f=static_cast<Form*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(f));f->window=h;}
        if(!f)return DefWindowProcW(h,m,wp,lp);
        if(m==WM_CLOSE){f->done=true;return 0;}
        if(m==WM_COMMAND){int id=LOWORD(wp),notification=HIWORD(wp);
            if(id==IDCANCEL){f->done=true;return 0;}
            if(id==IDOK){try{if(f->submit)f->submit();f->accepted=true;f->done=true;}catch(const std::exception& e){
                if(automaticDialogAccept){f->done=true;return 0;}
                MessageBoxW(h,wide(e.what()).c_str(),L"Revisa estos parámetros",MB_ICONINFORMATION);}
                return 0;}
            if(f->change)for(const auto& [key,c]:f->fields)if(c.id==id){f->change(key,notification);break;}
        }
        if(m==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect(reinterpret_cast<HDC>(wp),&r,GetSysColorBrush(COLOR_WINDOW));return 1;}
        return DefWindowProcW(h,m,wp,lp);
    }
    void create() {
        static bool registered=false;if(!registered){WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"RadialFormWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=GetSysColorBrush(COLOR_WINDOW);RegisterClassW(&wc);registered=true;}
        RECT pr;GetWindowRect(owner,&pr);int x=std::max<LONG>(0,(pr.left+pr.right-width)/2),y=std::max<LONG>(0,(pr.top+pr.bottom-height)/2);
        window=CreateWindowExW(WS_EX_DLGMODALFRAME,L"RadialFormWindow",title.c_str(),WS_CAPTION|WS_SYSMENU|WS_POPUP,
                               x,y,width,height,owner,nullptr,GetModuleHandleW(nullptr),this);
    }
    HWND raw(const wchar_t* cls,const std::wstring& value,int x,int y,int w,int h,int id,DWORD style=0) {
        HWND c=CreateWindowExW(cls==std::wstring(L"EDIT")?WS_EX_CLIENTEDGE:0,cls,value.c_str(),WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(c,WM_SETFONT,reinterpret_cast<WPARAM>(uiFont),TRUE);return c;
    }
    void label(const std::wstring& t,int x,int y,int w,int h=22){raw(L"STATIC",t,x,y,w,h,0,SS_LEFT);}
    void note(const std::wstring& t,int x,int y,int w,int h=58){raw(L"STATIC",t,x,y,w,h,0,SS_LEFT);}
    void input(const std::string& key,const std::wstring& labelText,int x,int y,int w,const std::wstring& value) {
        int id=500+static_cast<int>(fields.size());HWND l=raw(L"STATIC",labelText,x,y,w,22,0);
        HWND c=raw(L"EDIT",value,x,y+23,w,27,id,ES_AUTOHSCROLL|WS_TABSTOP);fields[key]={c,l,id};
    }
    void numeric(const std::string& key,const std::wstring& labelText,int x,int y,int w,double v){input(key,labelText,x,y,w,format(v,7));}
    void combo(const std::string& key,const std::wstring& labelText,int x,int y,int w,const std::vector<std::wstring>& options,int selected=0) {
        int id=500+static_cast<int>(fields.size());HWND l=raw(L"STATIC",labelText,x,y,w,22,0);
        HWND c=raw(L"COMBOBOX",L"",x,y+23,w,300,id,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
        fields[key]={c,l,id};items(key,options,selected);
    }
    void check(const std::string& key,const std::wstring& t,int x,int y,int w,bool yes) {
        int id=500+static_cast<int>(fields.size());HWND c=raw(L"BUTTON",t,x,y,w,25,id,BS_AUTOCHECKBOX|WS_TABSTOP);
        fields[key]={c,nullptr,id};SendMessageW(c,BM_SETCHECK,yes?BST_CHECKED:BST_UNCHECKED,0);
    }
    void button(const std::wstring& text,int x,int y,int w,int id) {raw(L"BUTTON",text,x,y,w,32,id,WS_TABSTOP|(id==IDOK?BS_DEFPUSHBUTTON:BS_PUSHBUTTON));}
    std::wstring value(const std::string& key)const {auto c=fields.at(key).input;int n=GetWindowTextLengthW(c);std::wstring s(n+1,L' ');GetWindowTextW(c,s.data(),n+1);s.resize(n);return s;}
    std::string string(const std::string& key)const{return utf8(value(key));}
    double number(const std::string& key)const {
        auto s=string(key);std::replace(s.begin(),s.end(),',','.');std::size_t used=0;double v;
        try{v=std::stod(s,&used);}catch(...){throw radial::NetworkError("Ingresa un número válido en "+key+".");}
        while(used<s.size()&&std::isspace(static_cast<unsigned char>(s[used])))++used;
        if(used!=s.size()||!std::isfinite(v))throw radial::NetworkError("El campo "+key+" debe ser un número finito.");return v;
    }
    int selected(const std::string& key)const{return static_cast<int>(SendMessageW(fields.at(key).input,CB_GETCURSEL,0,0));}
    bool checked(const std::string& key)const{return SendMessageW(fields.at(key).input,BM_GETCHECK,0,0)==BST_CHECKED;}
    void set(const std::string& key,double v){SetWindowTextW(fields.at(key).input,format(v,7).c_str());}
    void enabled(const std::string& key,bool yes){EnableWindow(fields.at(key).input,yes);}
    void visible(const std::string& key,bool yes){auto c=fields.at(key);ShowWindow(c.input,yes?SW_SHOW:SW_HIDE);if(c.label)ShowWindow(c.label,yes?SW_SHOW:SW_HIDE);}
    void caption(const std::string& key,const std::wstring& t){auto c=fields.at(key);if(c.label)SetWindowTextW(c.label,t.c_str());}
    void items(const std::string& key,const std::vector<std::wstring>& labels,int selected=0){auto h=fields.at(key).input;SendMessageW(h,CB_RESETCONTENT,0,0);for(auto& s:labels)SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(s.c_str()));SendMessageW(h,CB_SETCURSEL,std::clamp(selected,0,static_cast<int>(labels.size())-1),0);}
    bool run() {
        button(acceptCaption,width-250,height-90,115,IDOK);button(L"Cancelar",width-128,height-90,100,IDCANCEL);
        EnableWindow(owner,FALSE);ShowWindow(window,automaticDialogAccept?SW_HIDE:SW_SHOW);UpdateWindow(window);
        if(automaticDialogAccept)PostMessageW(window,WM_COMMAND,IDOK,0);
        MSG msg{};while(!done&&GetMessageW(&msg,nullptr,0,0)>0){if(!IsDialogMessageW(window,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}
        EnableWindow(owner,TRUE);if(!automaticDialogAccept)SetForegroundWindow(owner);DestroyWindow(window);return accepted;
    }
};
std::vector<std::wstring> busNames(const Json& n){std::vector<std::wstring> v;for(std::size_t b=0;b<=n.at("segments").size();++b)v.push_back(L"Barra "+std::to_wstring(b));return v;}
std::vector<std::string> keysFor(const std::string& kind,const std::string& phases){if(kind=="Y")return {"a","b","c"};if(kind=="D")return {"ab","bc","ca"};return {phases};}
Json checkedNetwork(const Json& candidate){auto sol=radial::solveNetwork(candidate);return sol.topology.network;}
double val(const Json& d,const char* key,double fallback){return d.contains(key)?d.at(key).get<double>():fallback;}
}

std::optional<Json> sourceDialog(HWND owner,const Json& network) {
    auto n=network;auto s=n.at("source");Form f(owner,L"Fuente · referencia, secuencia e impedancia",820,650);f.create();
    f.numeric("vll",L"Tensión nominal VLL",18,18,155,s.at("v_ll"));
    f.combo("units",L"Unidad",183,18,75,{L"V",L"kV"});int previousUnit=0;
    f.numeric("hz",L"Frecuencia [Hz]",278,18,150,s.value("frequency_hz",50.));
    f.combo("seq",L"Secuencia",450,18,140,{L"abc positiva",L"acb negativa"},s.value("sequence",std::string("abc"))=="abc"?0:1);
    f.numeric("angle",L"Ángulo Ean₀ [°]",610,18,170,s.value("angle_deg",0.));
    f.combo("wires",L"Conductores físicos",18,88,240,{L"4: a, b, c y neutro",L"3: a, b y c"},n.value("conductors",4)==4?0:1);
    f.check("custom",L"Definir las tres fuentes individualmente",278,111,470,s.value("unbalanced",false));
    f.label(L"Fuente interna RMS fase–n₀ · Zs limita la corriente de falla",18,166,770);
    for(int i=0;i<3;++i){auto p=std::string(1,"abc"[i]);int x=18+i*260;
        auto z=s.contains("z")?radial::pairComplex(s["z"][p]):radial::Complex{};
        auto ps=s.value("phases",Json::object()).value(p,Json{{"magnitude_v",radial::editing::nominalVoltage(s.at("v_ll"),"Y")},{"angle_deg",i==1?-120.:i==2?120.:0.}});
        f.numeric("em"+p,L"|E"+wide(p)+L"n₀| [V]",x,202,230,ps.at("magnitude_v"));f.numeric("ea"+p,L"Ángulo E"+wide(p)+L" [°]",x,260,230,ps.at("angle_deg"));
        f.numeric("rs"+p,L"Rs "+wide(p)+L" [Ω]",x,330,108,z.real());f.numeric("xs"+p,L"Xs "+wide(p)+L" [Ω]",x+120,330,110,z.imag());
    }
    auto earth=radial::pairComplex(n.value("earth_return_z",Json::array({0.,0.})));
    f.numeric("rg",L"Retorno tierra: R [Ω]",18,410,235,earth.real());f.numeric("xg",L"Retorno tierra: X [Ω]",278,410,235,earth.imag());
    f.note(L"n₀ es la referencia 0 V. El retorno por tierra es una rama explícita y común a las fallas a tierra. En tres hilos las Y quedan flotantes; una LN activa requiere el neutro físico.",18,485,770,65);
    auto refresh=[&](){for(char p:std::string("abc")){f.enabled("em"+std::string(1,p),f.checked("custom"));f.enabled("ea"+std::string(1,p),f.checked("custom"));}};
    f.change=[&](const std::string& key,int code){if(key=="custom"&&code==BN_CLICKED)refresh();if(key=="units"&&code==CBN_SELCHANGE){double physical=s.at("v_ll").get<double>();try{physical=f.number("vll")*(previousUnit==1?1000.:1.);}catch(...){}previousUnit=f.selected("units");f.set("vll",physical/(previousUnit==1?1000.:1.));}};refresh();
    f.submit=[&](){n=network;n["source"]["v_ll"]=f.number("vll")*(f.selected("units")==1?1000.:1.);n["source"]["frequency_hz"]=f.number("hz");n["source"]["sequence"]=f.selected("seq")==0?"abc":"acb";n["source"]["angle_deg"]=f.number("angle");n["source"]["unbalanced"]=f.checked("custom");
        for(char phase:std::string("abc")){std::string p(1,phase);n["source"]["z"][p]={f.number("rs"+p),f.number("xs"+p)};n["source"]["phases"][p]={{"magnitude_v",f.number("em"+p)},{"angle_deg",f.number("ea"+p)}};}
        n["conductors"]=f.selected("wires")==0?4:3;n["earth_return_z"]={f.number("rg"),f.number("xg")};
        if(n["conductors"]==3){for(auto& d:n["loads"])if(d.at("kind")=="Y")d["neutral"]="floating";for(auto& d:n["banks"])if(d.at("connection")=="Y")d["neutral"]="floating";}
        n=checkedNetwork(n);};if(f.run())return n;return {};
}

std::optional<Json> loadDialog(HWND owner,const Json& network,int index) {
    auto n=network;bool fresh=index<0;auto d=fresh?radial::editing::newLoad(n):n["loads"].at(index);
    Form f(owner,fresh?L"Añadir carga · conexión y barra":L"Editar carga · desbalance por rama",800,670);f.create();
    f.input("name",L"Nombre",18,16,320,wide(d.value("name",d.at("id").get<std::string>())));
    f.combo("bus",L"Ubicación",354,16,145,busNames(n),d.at("bus"));
    std::vector<std::string> kinds={"Y","D","LN","LL"};auto k=d.at("kind").get<std::string>();int ki=static_cast<int>(std::find(kinds.begin(),kinds.end(),k)-kinds.begin());
    f.combo("kind",L"Conexión",516,16,250,{L"Estrella Y",L"Triángulo Δ",L"Monofásica fase–neutro",L"Monofásica fase–fase"},ki);
    f.combo("model",L"Dato de cada rama",18,86,235,{L"Impedancia R + jX",L"Impedancia polar |Z|∠θ",L"P y Q nominales [W / var]",L"S y FP nominales [VA]"},d.value("model",std::string("Z"))=="PQ"?2:0);
    f.combo("phase",L"Fase o par monofásico",270,86,200,{L"a",L"b",L"c"});
    f.combo("neutral",L"Punto estrella Y",486,86,280,{L"Neutro físico de la barra",L"Centro estrella flotante"},d.value("neutral",std::string("bus"))=="floating"?1:0);
    bool imbalance=false;auto map=d.value(d.value("model",std::string("Z"))=="Z"?"z":"pq",Json::object());
    if(map.size()>1){auto first=map.begin().value();for(const auto& value:map)if(value!=first)imbalance=true;}
    auto bm=d.value("branch_multipliers",Json::object());for(const auto& v:bm)if(v.get<double>()!=1.)imbalance=true;
    f.check("unbal",L"Desbalance: editar ramas por separado",18,155,390,imbalance);
    f.check("on",L"Carga conectada",486,155,230,d.value("enabled",true));
    for(int i=0;i<3;++i){auto id=std::to_string(i);int y=205+i*64;
        f.numeric("p"+id,L"R [Ω]",18,y,195,12);f.numeric("q"+id,L"X [Ω]",230,y,195,8);
        f.numeric("m"+id,L"Admitancia de esta rama ×",442,y,200,1.);f.check("cap"+id,L"Q < 0",660,y+23,100,false);
    }
    f.numeric("vnom",L"Tensión nominal POR RAMA [V]",18,412,300,d.value("v_nom",radial::editing::nominalVoltage(n["source"]["v_ll"],k)));
    f.numeric("mult",L"Demanda de esta carga ×",345,412,280,d.value("multiplier",1.));
    f.note(L"Ramas iguales: basta una fila. En desbalance elige la barra y modifica la rama a/b/c o ab/bc/ca; factor 0 abre sólo esa rama. P/Q y VA definen Z constante al voltaje nominal por rama: el consumo real varía con la tensión.",18,488,748,78);
    std::vector<std::string> phaseOptions;
    auto refresh=[&](bool reload){
        auto kind=kinds.at(f.selected("kind"));bool mono=kind=="LN"||kind=="LL";
        auto old=f.selected("phase");phaseOptions=kind=="LL"?std::vector<std::string>{"ab","bc","ca","ba","cb","ac"}:std::vector<std::string>{"a","b","c"};
        if(reload){std::vector<std::wstring> labels;for(auto& p:phaseOptions)labels.push_back(wide(p));auto actual=d.value("phases",phaseOptions[0]);auto it=std::find(phaseOptions.begin(),phaseOptions.end(),actual);f.items("phase",labels,it==phaseOptions.end()?0:static_cast<int>(it-phaseOptions.begin()));}
        else if(old<0)SendMessageW(f.fields.at("phase").input,CB_SETCURSEL,0,0);
        f.enabled("phase",mono);f.enabled("neutral",kind=="Y");f.enabled("unbal",!mono);
        int model=f.selected("model");auto keys=keysFor(kind,phaseOptions.at(std::max(0,f.selected("phase"))));
        for(int i=0;i<3;++i){auto id=std::to_string(i);bool show=i==0||(!mono&&f.checked("unbal"));
            for(auto pre:{"p","q","m"})f.visible(pre+id,show);f.visible("cap"+id,show&&model==3);
            if(!show)continue;auto branch=keys.at(std::min(i,static_cast<int>(keys.size())-1));
            f.caption("p"+id,wide(branch)+L" · "+(model==0?L"R [Ω]":model==1?L"|Z| [Ω]":model==2?L"P nominal [W]":L"S nominal [VA]"));
            f.caption("q"+id,model==0?L"X [Ω]":model==1?L"Ángulo de Z [°]":model==2?L"Q nominal [var]":L"FP nominal [0 a 1]");
            if(reload){auto zz=d.value("z",Json::object()).value(branch,Json::array({12.,8.}));auto pq=d.value("pq",Json::object()).value(branch,Json::array({2000.,1000.}));auto z=radial::pairComplex(zz),s=radial::pairComplex(pq);
                f.set("p"+id,model==0?z.real():model==1?std::abs(z):model==2?s.real():std::abs(s));
                f.set("q"+id,model==0?z.imag():model==1?std::arg(z)*180/3.14159265358979323846:model==2?s.imag():(std::abs(s)>0?radial::powerFactor(s):1.));
                f.set("m"+id,d.value("branch_multipliers",Json::object()).value(branch,1.));SendMessageW(f.fields.at("cap"+id).input,BM_SETCHECK,s.imag()<0?BST_CHECKED:BST_UNCHECKED,0);
            }
        }
    };
    f.change=[&](const std::string& key,int code){if(code==CBN_SELCHANGE&&(key=="kind"||key=="model"||key=="phase")){if(key=="kind")f.set("vnom",radial::editing::nominalVoltage(n["source"]["v_ll"],kinds.at(f.selected("kind"))));refresh(true);}if(key=="unbal"&&code==BN_CLICKED)refresh(false);};refresh(true);
    f.submit=[&](){n=network;auto kind=kinds.at(f.selected("kind"));auto phase=phaseOptions.at(std::max(0,f.selected("phase")));auto keys=keysFor(kind,phase);auto out=d;
        out["name"]=f.string("name");out["bus"]=f.selected("bus");out["kind"]=kind;out["phases"]=phase;out["enabled"]=f.checked("on");out["neutral"]=kind=="Y"&&f.selected("neutral")==1?"floating":"bus";
        out["model"]=f.selected("model")<2?"Z":"PQ";out["z"]=Json::object();out["pq"]=Json::object();out["branch_multipliers"]=Json::object();out["v_nom"]=f.number("vnom");out["multiplier"]=f.number("mult");
        for(std::size_t i=0;i<keys.size();++i){auto id=std::to_string(f.checked("unbal")?i:0);double p=f.number("p"+id),q=f.number("q"+id);int model=f.selected("model");
            if(model==0)out["z"][keys[i]]={p,q};else if(model==1){auto z=radial::polarDegrees(p,q);out["z"][keys[i]]={z.real(),z.imag()};}
            else if(model==2)out["pq"][keys[i]]={p,q};else out["pq"][keys[i]]=radial::editing::apparentPower(p,q,f.checked("cap"+id));
            out["branch_multipliers"][keys[i]]=f.number("m"+id);
        }
        if(fresh)n["loads"].push_back(out);else n["loads"][index]=out;n=checkedNetwork(n);
    };if(f.run())return n;return {};
}

std::optional<Json> lineDialog(HWND owner,const Json& network,int index) {
    auto n=network;Form f(owner,L"Alimentador · editar impedancias de cada tramo",800,620);f.create();
    std::vector<std::wstring> names;for(auto& s:n["segments"])names.push_back(wide(s.at("id").get<std::string>())+L" · "+format(s.at("length_km"),3)+L" km");
    f.combo("segment",L"Tramo a editar",18,18,450,names,std::clamp(index,0,static_cast<int>(names.size())-1));
    f.combo("unit",L"Unidad",490,18,275,{L"Ω totales del tramo",L"Ω por kilómetro"});
    f.numeric("length",L"Longitud [km]",18,93,235,.1);f.input("name",L"Nombre del tramo",278,93,487,L"");
    for(int i=0;i<3;++i){auto p=std::string(1,"abc"[i]);int x=18+i*260;f.numeric("r"+p,L"R "+wide(p),x,180,110,.1);f.numeric("x"+p,L"X "+wide(p),x+120,180,110,.1);}
    f.combo("neutral",L"Neutro del tramo",18,270,235,{L"Impedancia finita",L"Ideal: ZN = 0",L"Abierto / desconectado"});
    f.numeric("rn",L"RN [unidad elegida]",278,270,230,0);f.numeric("xn",L"XN [unidad elegida]",538,270,230,0);
    f.note(L"En Ω se fija la impedancia total: la longitud sólo determina la distancia del perfil. En Ω/km se multiplica la impedancia por la longitud. Las reactancias se declaran a la frecuencia de estudio; no se infiere una inductancia oculta.",18,355,745,80);
    f.check("append",L"Agregar un tramo al final (máximo 5)",18,450,420,false);
    f.check("remove",L"Quitar tramo final y sus dispositivos",18,482,480,false);
    auto refresh=[&](){auto s=n["segments"].at(f.selected("segment"));SetWindowTextW(f.fields.at("name").input,wide(s.value("name",s.at("id").get<std::string>())).c_str());f.set("length",s.at("length_km"));
        SendMessageW(f.fields.at("unit").input,CB_SETCURSEL,s.value("impedance_unit",std::string("ohm"))=="ohm"?0:1,0);
        for(char c:std::string("abc")){std::string p(1,c);auto z=radial::pairComplex(s["z"][p]);f.set("r"+p,z.real());f.set("x"+p,z.imag());}
        auto zn=radial::pairComplex(s.value("neutral_z",Json::array({0.,0.})));f.set("rn",zn.real());f.set("xn",zn.imag());auto m=s.value("neutral_mode",std::string("finite"));SendMessageW(f.fields.at("neutral").input,CB_SETCURSEL,m=="ideal"?1:m=="open"?2:0,0);
    };f.change=[&](const std::string& k,int code){if(k=="segment"&&code==CBN_SELCHANGE)refresh();};refresh();
    f.submit=[&](){n=network;if(f.checked("append")&&f.checked("remove"))throw radial::NetworkError("Elige agregar o quitar, no ambas acciones.");
        auto& s=n["segments"].at(f.selected("segment"));s["name"]=f.string("name");s["length_km"]=f.number("length");s["impedance_unit"]=f.selected("unit")==0?"ohm":"ohm/km";
        for(char c:std::string("abc")){std::string p(1,c);s["z"][p]={f.number("r"+p),f.number("x"+p)};}s["neutral_z"]={f.number("rn"),f.number("xn")};s["neutral_mode"]=f.selected("neutral")==1?"ideal":f.selected("neutral")==2?"open":"finite";
        if(f.checked("append")){int count=static_cast<int>(n["segments"].size());if(count>=5)throw radial::NetworkError("El máximo es cinco tramos.");n["segments"].push_back(radial::editing::newSegment(count+1));}
        if(f.checked("remove")){int last=static_cast<int>(n["segments"].size());if(last<=1)throw radial::NetworkError("Conserva al menos un tramo.");n["segments"].erase(last-1);for(auto category:{"loads","banks","faults"}){auto& a=n[category];a.erase(std::remove_if(a.begin(),a.end(),[&](const Json& d){return d.at("bus")==last;}),a.end());}}
        n=checkedNetwork(n);};if(f.run())return n;return {};
}

std::optional<Json> bankDialog(HWND owner,const Json& network,int index) {
    auto n=network;bool fresh=index<0;auto d=fresh?radial::editing::newBank(n):n["banks"].at(index);Form f(owner,L"Banco capacitivo · conexión y capacidad por rama",760,475);f.create();
    f.input("name",L"Nombre",18,18,440,wide(d.value("name",d.at("id").get<std::string>())));f.combo("bus",L"Barra",480,18,235,busNames(n),d.at("bus"));
    f.combo("conn",L"Conexión",18,91,210,{L"Estrella Y",L"Triángulo Δ"},d["connection"]=="Y"?0:1);
    f.combo("neutral",L"Neutro de Y",248,91,230,{L"Neutro físico de barra",L"Estrella flotante"},d.value("neutral",std::string("bus"))=="bus"?0:1);
    f.combo("mode",L"Forma de ingreso",498,91,215,{L"µF por rama",L"kvar nominales totales"},d.value("mode",std::string("uf"))=="uf"?0:1);
    f.numeric("value",L"Capacidad / kvar nominales",18,170,210,d.at("value"));f.numeric("vnom",L"Tensión nominal VLL [V]",248,170,230,d.at("v_nom_ll"));f.numeric("mult",L"Capacidad de este banco ×",498,170,215,d.value("multiplier",1.));
    f.check("on",L"Banco conectado",18,245,300,d.value("enabled",true));
    f.note(L"Q real = −ωC|Vrama|². En Y se usa fase–centro estrella; en Δ, fase–fase. Los kvar nominales se convierten a C al VLL declarado y a la frecuencia actual. Usa µF para conservar el mismo capacitor al variar f.",18,290,695,76);
    f.submit=[&](){n=network;auto out=d;out["name"]=f.string("name");out["bus"]=f.selected("bus");out["connection"]=f.selected("conn")==0?"Y":"D";out["neutral"]=f.selected("neutral")==0?"bus":"floating";out["mode"]=f.selected("mode")==0?"uf":"kvar";out["value"]=f.number("value");out["v_nom_ll"]=f.number("vnom");out["multiplier"]=f.number("mult");out["enabled"]=f.checked("on");if(fresh)n["banks"].push_back(out);else n["banks"][index]=out;n=checkedNetwork(n);};
    if(f.run())return n;return {};
}

std::optional<Json> faultDialog(HWND owner,const Json& network,int index) {
    auto n=network;bool fresh=index<0;auto d=fresh?radial::editing::newFault(n):n["faults"].at(index);Form f(owner,L"Falla · fases afectadas, ubicación y tierra",800,565);f.create();
    f.input("name",L"Nombre",18,18,440,wide(d.value("name",d.at("id").get<std::string>())));f.combo("bus",L"Barra de la falla",480,18,280,busNames(n),d.at("bus"));
    std::vector<std::string> types={"LG","LL","LLG","3LG"};auto found=std::find(types.begin(),types.end(),d.value("kind",std::string("LG")));
    f.combo("kind",L"Conexión física de la falla",18,96,440,{L"Monofásica a tierra (LG)",L"Bifásica entre fases (LL)",L"Bifásica común a tierra (LLG)",L"Tres fases comunes a tierra (3LG)"},static_cast<int>(found-types.begin()));
    f.combo("phases",L"Fase(s) afectada(s)",480,96,280,{L"a",L"b",L"c"});
    auto z=radial::pairComplex(d.at("z"));f.check("bolted",L"Franca: Z de falla exactamente 0 Ω",18,169,500,std::abs(z)==0.);
    f.numeric("r",L"R de falla [Ω]",18,212,220,z.real());f.numeric("x",L"X de falla [Ω]",260,212,220,z.imag());f.check("on",L"Falla activa",515,238,230,d.value("enabled",true));
    auto earth=radial::pairComplex(n.value("earth_return_z",Json::array({0.,0.})));
    f.numeric("rg",L"Retorno tierra global R [Ω]",18,292,340,earth.real());f.numeric("xg",L"Retorno tierra global X [Ω]",380,292,380,earth.imag());
    f.note(L"LG: fase→tierra. LL: fase→fase. LLG/3LG: las fases se unen en un punto común y luego pasan a tierra por Zf. El retorno tierra→n₀ es otra rama. Las impedancias de fuente, línea y retorno limitan la corriente; un corto incompatible con la fuente ideal produce un error.",18,375,742,95);
    std::vector<std::string> phases;
    auto refresh=[&](){int kind=f.selected("kind");phases=kind==0?std::vector<std::string>{"a","b","c"}:kind==3?std::vector<std::string>{"abc"}:std::vector<std::string>{"ab","bc","ca"};std::vector<std::wstring> labels;for(auto p:phases)labels.push_back(wide(p));auto old=d.value("phases",phases[0]);auto it=std::find(phases.begin(),phases.end(),old);f.items("phases",labels,it==phases.end()?0:static_cast<int>(it-phases.begin()));f.enabled("r",!f.checked("bolted"));f.enabled("x",!f.checked("bolted"));};
    f.change=[&](const std::string& k,int code){if(k=="kind"&&code==CBN_SELCHANGE)refresh();if(k=="bolted"&&code==BN_CLICKED){f.enabled("r",!f.checked("bolted"));f.enabled("x",!f.checked("bolted"));}};refresh();
    f.submit=[&](){n=network;auto out=d;out["name"]=f.string("name");out["bus"]=f.selected("bus");out["kind"]=types.at(f.selected("kind"));out["phases"]=phases.at(f.selected("phases"));out["enabled"]=f.checked("on");out["z"]=f.checked("bolted")?Json::array({0.,0.}):Json::array({f.number("r"),f.number("x")});n["earth_return_z"]={f.number("rg"),f.number("xg")};if(fresh)n["faults"].push_back(out);else n["faults"][index]=out;n=checkedNetwork(n);};
    if(f.run())return n;return {};
}

std::optional<radial::Suggestion> compensationDialog(HWND owner,const Json& n) {
    Form f(owner,L"Compensación · calcular y verificar antes de instalar",760,465);f.acceptCaption=L"Instalar banco";f.create();std::optional<radial::Suggestion> proposal;
    f.combo("bus",L"Barra del banco",18,18,220,busNames(n),static_cast<int>(n["segments"].size()));
    f.combo("conn",L"Conexión",258,18,215,{L"Estrella Y",L"Triángulo Δ"});
    f.combo("neutral",L"Punto estrella",493,18,220,{L"Neutro físico",L"Flotante"},n.value("conductors",4)==4?0:1);
    f.numeric("target",L"FP objetivo en atraso (0 a 1]",18,104,330,.95);
    HWND output=f.raw(L"STATIC",L"Pulsa Calcular. Se resolverá de nuevo la red con el banco propuesto.",18,210,695,140,0);
    f.button(L"Calcular propuesta",385,127,260,410);
    f.change=[&](const std::string& key,int code){if(key=="bus"||key=="conn"||key=="neutral"||key=="target"){if(code==CBN_SELCHANGE||code==EN_CHANGE)proposal.reset();}};
    // Dedicated button hook uses an ordinary control registered in the same event map.
    f.fields["calculate"]={GetDlgItem(f.window,410),nullptr,410};auto prior=f.change;
    f.change=[&](const std::string& key,int code){if(key!="calculate"){prior(key,code);return;}if(code!=BN_CLICKED)return;
        try{proposal=radial::suggestBank(n,f.selected("bus"),f.selected("conn")==0?"Y":"D",f.number("target"),f.selected("neutral")==0?"bus":"floating");
            auto t=L"C por rama: "+format(proposal->capacitanceUf,5)+L" µF\r\nFP antes: "+format(radial::powerFactor(proposal->before.sourcePower),6)+L"     FP alcanzado: "+format(proposal->achievedPf,6)+L"\r\n"+wide(proposal->note);SetWindowTextW(output,t.c_str());
        }catch(const std::exception& e){MessageBoxW(f.window,wide(e.what()).c_str(),L"No se pudo dimensionar",MB_ICONINFORMATION);}
    };
    f.submit=[&](){if(!proposal){if(automaticDialogAccept)proposal=radial::suggestBank(n,f.selected("bus"),"Y",.95,n.value("conductors",4)==4?"bus":"floating");else throw radial::NetworkError("Calcula la propuesta con estos parámetros antes de instalarla.");}};
    if(f.run()&&proposal)return proposal;return {};
}
}
