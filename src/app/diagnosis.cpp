#include "diagnosis.hpp"
#include <cmath>

namespace diagnosis {
using namespace radial;
QString channel(int i) {
    static const QStringList tags{"AN","BN","CN","AB","BC","CA"};
    return tags.at(i);
}
QString phase(int i) { return QString("ABCN").mid(i,1); }
static QString num(double x,int d=2) { return QString::number(x,'f',d); }
QStringList Point::warnings(const Limits &l) const {
    QStringList out;
    if (fault) return {"Falla conectada"};
    if (bus) {
        if (*v[low] < l.low-1e-9) out << "Tensión baja · "+channel(low);
        if (*v[high] > l.high+1e-9) out << "Tensión alta · "+channel(high);
    } else {
        if (usage > 100+1e-7) out << "Sobrecarga · "+phase(limiting);
        if (spread > l.spread+1e-7) out << "Desbalance de I";
        if (neutralPct > l.neutral+1e-7) out << "Neutro alto";
    }
    return out;
}
QString Point::detail() const {
    if (fault) return "Falla conectada";
    if (bus) {
        auto text="Mín. "+channel(low)+"  "+num(*v[low],3)+" pu\nMáx. "+channel(high)+"  "+num(*v[high],3)+" pu";
        return text+(neutral ? "\nNeutro vs. B0  "+num(*neutral)+" V" : "\nSin neutro local");
    }
    auto text="I máx. "+phase(high)+"  "+num(*v[high])+" A\nDesbalance I  "+num(spread,1)+" %";
    if (neutral) text+="\nIN  "+num(*neutral)+" A";
    if (limiting>=0) text+="\nUso "+phase(limiting)+"  "+num(usage,1)+" % de "+num(rating,1)+" A";
    if (missing) text+="\nLímites incompletos";
    return text;
}
QString Point::label(int mode, bool compact) const {
    if (mode==4) {
        if (!neutral) return "Sin N";
        return "N "+num(*neutral,1)+(bus?" V":" A");
    }
    int i=mode==0 ? (bus?low:high) : mode<4 ? mode-1 : mode-(bus?2:5);
    if (bus) {
        if (!v[i]) return channel(i)+" —";
        return channel(i)+" "+num(*v[i],3)+(compact?"":" pu");
    }
    auto a=*v[i];
    auto value=a>=1000 ? QString::number(a/1000.,'g',3)+" kA"
               : a>1e-8 && a<.05 ? QString::number(a,'g',2)+" A" : num(a,1)+" A";
    return phase(i)+" "+value;
}
static void extrema(Point &p) {
    for (int i=0;i<6;++i) if (p.v[i]) {
        if (p.low<0 || *p.v[i]<*p.v[p.low]-1e-10) p.low=i;
        if (p.high<0 || *p.v[i]>*p.v[p.high]+1e-10) p.high=i;
    }
}
Index inspect(const Solution &s) {
    Index idx;
    const auto &n=s.topology.network;
    std::map<int,double> bases;
    double minimum=INFINITY,maximum=-1,peak=-1,maxN=-1;
    for (const auto &b:n.at("buses")) {
        int id=b.at("id");
        double base=b.at("v_ll");
        bases[id]=base;
        auto key="buses/B"+QString::number(id);
        Point p;
        p.key=key;
        p.name=QString::fromStdString(b.at("name").get<std::string>());
        p.bus=true;
        auto prefix=std::to_string(id)+":";
        auto neu=s.voltages.find(prefix+"n");
        if (neu!=s.voltages.end()) p.neutral=std::abs(neu->second);
        for(int i=0;i<3;++i) {
            auto v=s.voltages.at(prefix+"abc"[i]);
            p.v[i+3]=std::abs(v-s.voltages.at(prefix+"bca"[i]))/base;
            if(p.neutral) p.v[i]=std::abs(v-neu->second)*std::sqrt(3.)/base;
        }
        extrema(p);
        if(*p.v[p.low]<minimum) { minimum=*p.v[p.low]; idx.lowest=key; }
        if(*p.v[p.high]>maximum) { maximum=*p.v[p.high]; idx.highest=key; }
        idx.points.insert(key,p);
    }
    for (std::string group:{"segments","transformers","faults"}) {
        for (const auto &e:n.at(group)) {
            Point p;
            p.fault=group=="faults";
            if (p.fault && !e.at("enabled").get<bool>()) continue;
            auto id=e.at("id").get<std::string>();
            p.key=QString::fromStdString(group+"/"+id);
            p.name=QString::fromStdString(e.at("name").get<std::string>());
            if (p.fault) { idx.points.insert(p.key,p); continue; }
            p.transformer=group=="transformers";
            std::string prefix=p.transformer ? "tx:"+id+":l:" : "line:"+id+":";
            double avg=0;
            for(int i=0;i<4;++i) {
                std::string code(1,"abcn"[i]);
                auto it=s.branchCurrents.find(prefix+code);
                if (i==3 && it==s.branchCurrents.end()) break;
                double a=std::abs(s.branchCurrents.at(prefix+code));
                if(i==3) p.neutral=a;
                else { p.v[i]=a; avg+=a/3.; }
                double limit=0;
                if(p.transformer)
                    limit=e.at("kva").get<double>()*1000./(std::sqrt(3.)*bases.at(e.at("to_bus").get<int>()));
                else if(e.contains("ampacity_a") && e.at("ampacity_a").contains(code))
                    limit=e.at("ampacity_a").at(code);
                if(limit<=0) p.missing=true;
                else if(p.limiting<0 || a/limit*100>p.usage) {
                    p.usage=a/limit*100; p.limiting=i; p.rating=limit;
                }
            }
            extrema(p);
            if(p.missing) ++idx.missing;
            if(avg>1e-6) for(int i=0;i<3;++i)
                p.spread=std::max(p.spread,100.*std::abs(*p.v[i]-avg)/avg);
            if (p.neutral) {
                if (*p.v[p.high]>1e-6) p.neutralPct=100.* *p.neutral/ *p.v[p.high];
                if(*p.neutral>maxN) { maxN=*p.neutral; idx.maxNeutral=p.key; }
            }
            if(*p.v[p.high]>peak) { peak=*p.v[p.high]; idx.peak=p.key; }
            idx.points.insert(p.key,p);
        }
    }
    return idx;
}
}
