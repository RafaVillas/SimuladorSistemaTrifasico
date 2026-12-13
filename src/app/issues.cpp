#include "diagnosis.hpp"
#include <QtWidgets/QtWidgets>
namespace diagnosis {
namespace {
QString fold(const QString &s) {
    static const QRegularExpression accents(R"(\p{Mn})");
    return s.toCaseFolded().normalized(QString::NormalizationForm_D).remove(accents);
}
struct Row {
    const Point *p;
    QString status, location, search;
    bool hidden, alert;
};
class Model final : public QAbstractTableModel {
public:
    QList<Row> rows;
    const QStringList headers{"Equipo","Salida","Estado","Mín. pu","Máx. pu","I máx. A","IN A","Desb. %","Uso %"};
    int rowCount(const QModelIndex &parent={}) const override {return parent.isValid()?0:rows.size();}
    int columnCount(const QModelIndex &parent={}) const override {return parent.isValid()?0:headers.size();}
    QVariant headerData(int i,Qt::Orientation o,int role) const override {
        if(o==Qt::Horizontal && role==Qt::DisplayRole) return headers.at(i);
        return {};
    }
    int populate(const Index &index,const Limits &limits,const QMap<QString,QString> &feeders,const QSet<QString> &hidden) {
        beginResetModel();
        rows.clear();
        int count=0;
        for(auto &p:index.points) {
            auto feeder=feeders.value(p.key);
            bool off=hidden.contains(feeder);
            QString location=feeder.isEmpty() ? "Común" : feeder.section('/',1);
            if(off) location+=" · oculta";
            auto labels=p.warnings(limits);
            bool alert=!labels.isEmpty();
            if(alert) ++count;
            if(p.missing) labels << "Sin límite";
            auto status=labels.isEmpty()?QString("Sin avisos"):labels.join(" · ");
            auto search=fold(p.key+" "+p.name+" "+location+" "+status+" "+p.detail());
            rows.push_back({&p,status,location,search,off,alert});
        }
        endResetModel();
        return count;
    }
    QVariant data(const QModelIndex &idx,int role) const override {
        if(!idx.isValid()) return {};
        auto &r=rows.at(idx.row());
        const auto &p=*r.p;
        int j=idx.column();
        if(role==Qt::ToolTipRole) return p.name+"\n"+p.detail()+"\n"+r.status;
        if(role==Qt::ForegroundRole && j==2 && r.alert) return QColor("#ad3032");
        if(role==Qt::TextAlignmentRole && j>=3) return int(Qt::AlignRight|Qt::AlignVCenter);
        if(role!=Qt::DisplayRole && role!=Qt::UserRole) return {};
        if(j==0) {
            auto id=p.key.section('/',1);
            return id==p.name?id:id+"  "+p.name;
        }
        if(j==1) return r.location;
        if(j==2) {
            if(role==Qt::UserRole) return r.alert?2:p.missing?1:0;
            return r.status;
        }
        std::optional<double> value;
        QString tag;
        if(p.bus) {
            if(j==3) {value=p.v[p.low]; tag=channel(p.low);}
            if(j==4) {value=p.v[p.high]; tag=channel(p.high);}
        } else if(!p.fault) {
            if(j==5) {value=p.v[p.high]; tag=phase(p.high);}
            if(j==6) value=p.neutral;
            if(j==7) value=p.spread;
            if(j==8 && p.limiting>=0) {value=p.usage; tag=phase(p.limiting);}
        }
        if(role==Qt::UserRole) return value?QVariant(*value):QVariant();
        if(!value) return QString("—");
        return (tag.isEmpty()?QString():tag+" ")+QString::number(*value,'f',j<=4?3:2);
    }
};
class Filter final : public QSortFilterProxyModel {
public:
    int group=0;
    QStringList terms;
    void refresh(int i, QString q) {
        group=i;
        terms=fold(q).split(' ',Qt::SkipEmptyParts);
        invalidate();
    }
    bool filterAcceptsRow(int row,const QModelIndex &) const override {
        auto &r=static_cast<Model*>(sourceModel())->rows.at(row);
        if(group==1 && !r.alert) return false;
        if(group==2 && !r.p->bus) return false;
        if(group==3 && !r.p->key.startsWith("segments/")) return false;
        if(group==4 && !r.p->transformer) return false;
        if(group==5 && !r.p->missing) return false;
        if(group==6 && !r.hidden) return false;
        for(auto &q:terms) if(!r.search.contains(q)) return false;
        return true;
    }
    bool lessThan(const QModelIndex &a,const QModelIndex &b) const override {
        auto x=a.data(Qt::UserRole), y=b.data(Qt::UserRole);
        if(x.isValid()!=y.isValid()) return x.isValid()==(sortOrder()==Qt::AscendingOrder);
        return QSortFilterProxyModel::lessThan(a,b);
    }
};
}
QString browse(QWidget *owner,const Index &info,Limits &limits,const QMap<QString,QString> &feeders,const QSet<QString> &hidden) {
    QDialog d(owner);
    d.setWindowTitle("Diagnóstico por fase · Toda la red");
    d.resize(1140,640);
    QVBoxLayout layout(&d);
    layout.setContentsMargins(18,16,18,16);
    auto header=new QLabel;
    header->setStyleSheet("font-size:16px;font-weight:bold;color:#12374c;padding:7px;");
    layout.addWidget(header);
    auto row=new QHBoxLayout;
    auto query=new QLineEdit;
    query->setObjectName("issueQuery");
    query->setPlaceholderText("Buscar por equipo, nombre, salida o aviso…");
    query->setClearButtonEnabled(true);
    auto group=new QComboBox;
    group->addItems({"Toda la red","Con avisos","Barras","Líneas","Transformadores","Límites incompletos","Ocultos en el mapa"});
    row->addWidget(query,1);
    row->addWidget(group);
    layout.addLayout(row);
    auto config=new QHBoxLayout;
    layout.addLayout(config);
    auto spin=[&](QString label,double value,double low,double high,double step) {
        auto s=new QDoubleSpinBox;
        s->setRange(low,high);
        s->setSingleStep(step);
        s->setValue(value);
        s->setKeyboardTracking(false);
        config->addWidget(new QLabel(label));
        config->addWidget(s);
        return s;
    };
    auto low=spin("V mín. pu",limits.low,0,1,.01);
    auto high=spin("V máx. pu",limits.high,1,10,.01);
    auto spread=spin("Desbalance I %",limits.spread,0,200,1);
    auto neutral=spin("IN / I máx. %",limits.neutral,0,300,1);
    auto reset=new QPushButton("Restablecer");
    reset->setAutoDefault(false);
    config->addWidget(reset);
    Model model;
    Filter proxy;
    proxy.setSourceModel(&model);
    proxy.setSortRole(Qt::UserRole);
    auto table=new QTableView;
    table->setObjectName("issueTable");
    table->setModel(&proxy);
    table->setAlternatingRowColors(true);
    table->setSortingEnabled(true);
    table->sortByColumn(2,Qt::DescendingOrder);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(45);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setStyleSheet("QTableView{border:1px solid #d6e0e8;gridline-color:#e2eaf0;alternate-background-color:#f3f7fb;selection-background-color:#d5ebff;selection-color:#112f46;} QHeaderView::section{background:#183951;color:white;padding:7px;border:0;}");
    int widths[]={154,104,250,88,88,90,72,86,90};
    for(int i=0;i<9;i++) table->setColumnWidth(i,widths[i]);
    layout.addWidget(table,1);
    auto help = new QLabel("Umbrales orientativos de sesión. Extremos de tensión entre fases y fase-neutro local, con sus respectivas bases. "
                         "Desbalance I = máxima desviación de las tres magnitudes respecto de su media, en %. "
                         "Uso = mayor relación corriente/límite disponible, incluido N en líneas. En transformadores se evalúa el secundario. "
                         "«Sin límite» indica datos incompletos. Doble clic para revelar y centrar.");
    help->setWordWrap(true);
    help->setStyleSheet("color:#456278;font-size:12px;padding:5px;");
    layout.addWidget(help);
    auto buttons=new QDialogButtonBox;
    auto go=buttons->addButton("Localizar equipo",QDialogButtonBox::AcceptRole);
    auto close=buttons->addButton("Cerrar",QDialogButtonBox::RejectRole);
    go->setDefault(true);
    layout.addWidget(buttons);
    int warnings=0;
    auto filter=[&] {
        proxy.refresh(group->currentIndex(),query->text());
        header->setText(QString("Diagnóstico   /   %1 con avisos   ·   %2 líneas sin todos los límites   ·   %3 de %4 resultados")
            .arg(warnings).arg(info.missing).arg(proxy.rowCount()).arg(model.rowCount()));
        if (proxy.rowCount()) table->selectRow(0);
        go->setEnabled(proxy.rowCount()!=0);
    };
    auto update=[&] {
        limits={low->value(),high->value(),spread->value(),neutral->value()};
        warnings=model.populate(info,limits,feeders,hidden);
        filter();
    };
    update();
    for(auto s:{low,high,spread,neutral})
        QObject::connect(s,&QDoubleSpinBox::valueChanged,&d,update);
    QObject::connect(reset,&QPushButton::clicked,&d,[&]{
        Limits defaults;
        low->setValue(defaults.low); high->setValue(defaults.high);
        spread->setValue(defaults.spread); neutral->setValue(defaults.neutral);
    });
    QObject::connect(query,&QLineEdit::textChanged,&d,filter);
    QObject::connect(group,&QComboBox::currentIndexChanged,&d,filter);
    QObject::connect(table,&QTableView::doubleClicked,&d,&QDialog::accept);
    QObject::connect(go,&QPushButton::clicked,&d,&QDialog::accept);
    QObject::connect(close,&QPushButton::clicked,&d,&QDialog::reject);
    if(d.exec()!=QDialog::Accepted || !table->currentIndex().isValid()) return {};
    return model.rows.at(proxy.mapToSource(table->currentIndex()).row()).p->key;
}
}
