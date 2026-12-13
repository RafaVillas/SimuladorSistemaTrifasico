#include "templates.hpp"
#include "feeder.hpp"
#include "flows.hpp"
#include "radial/editing.hpp"
#include "radial/io.hpp"
#include <QtWidgets/QtWidgets>

#include <QtTest/QTest>
#include <cmath>
#include <functional>
#include "canvas.hpp"
#include "properties.hpp"
#include "diagnosis.hpp"
static Json example() {
    return loadNetwork(std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString()) /
                       "subestacion.json");
}
static Json phaseExample() {
    return loadNetwork(std::filesystem::path(QCoreApplication::applicationDirPath().toStdWString()) /
                       "desbalance_C.json");
}
struct Window : QMainWindow {
    Json n;
    Solution sol;
    Canvas *canvas = new Canvas;
    Palette *palette = new Palette;
    QPushButton *analyze = nullptr;
    QPushButton *toggle = nullptr, *duplicate = nullptr, *derive = nullptr, *removeButton = nullptr;
    QComboBox *search = new QComboBox;
    QLabel *metrics = new QLabel, *title = new QLabel, *details = new QLabel, *summary = new QLabel;
    QMap<S, Symbol *> items;
    QMap<S, S> parents;
    QMap<S, QGraphicsPathItem *> wires;
    QMap<S, QStringList> children;
    QMap<S, Json *> data;
    std::vector<Json> undo, redo;
    S selected = "transformers/T1", path;
    bool dirty = false;
    int layer = 0;
    diagnosis::Index index;
    diagnosis::Limits limits;
    QComboBox *phaseBox=new QComboBox;
    QPushButton *diagnose=new QPushButton, *worst=new QPushButton, *heaviest=new QPushButton, *neutralPeak=new QPushButton;
    bool busy=false;
    int phaseMode() const { return phaseBox->currentIndex(); }
    void refreshIndicators() {
        if (index.points.isEmpty()) return;
        int total=0, hidden=0;
        for (auto it=index.points.cbegin();it!=index.points.cend();++it) {
            const auto &p=it.value();
            auto item=items.value(p.key);
            if (!item) continue;
            auto mark=map->nodes.value(p.key);
            auto warnings=p.warnings(limits);
            item->alert=!warnings.isEmpty();
            if (item->alert) {
                ++total;
                if (!mark && networkView()) ++hidden;
            }
            if (!layer && !p.fault) {
                item->detail=p.label(phaseMode(),false);
                if (!p.bus) {
                    auto &e=*data.value(p.key);
                    item->detail+="|"+(p.transformer ? txt(e,"group") : fmt(e.at("length_km"),3)+" km");
                }
                if (mark) mark->detail=p.label(phaseMode(),true);
            }
            auto hint=p.key.section('/',1)+"  ·  "+p.name+"\n"+p.detail();
            if (!warnings.empty()) hint+="\n"+warnings.join("\n");
            if (layer && !p.fault) hint+="\n"+S(item->detail).replace("|"," · ");
            item->setToolTip(hint);
            item->update();
            if (mark) {
                mark->alert=item->alert;
                mark->setToolTip(hint);
                mark->update();
            }
        }
        const auto &lo=index.points.constFind(index.lowest).value();
        const auto &hi=index.points.constFind(index.highest).value();
        worst->setText("V mín.  "+lo.key.section('/',1)+"  "+lo.label(0,true)+" pu");
        worst->setToolTip("Ir a la menor tensión de toda la red\nMáxima  "+hi.key.section('/',1)+"  "+
                          diagnosis::channel(hi.high)+" "+fmt(*hi.v[hi.high],3)+" pu");
        heaviest->setVisible(!index.peak.isEmpty());
        if (!index.peak.isEmpty()) {
            const auto &i=index.points.constFind(index.peak).value();
            heaviest->setText("I máx.  "+i.key.section('/',1)+"  "+i.label(0,true));
            heaviest->setToolTip("Mayor corriente de fase de líneas y secundarios, en A. No equivale a mayor utilización.");
        }
        neutralPeak->setVisible(!index.maxNeutral.isEmpty());
        if (!index.maxNeutral.isEmpty()) {
            const auto &point=index.points.constFind(index.maxNeutral).value();
            neutralPeak->setText("IN máx.  "+point.key.section('/',1)+"  "+fmt(*point.neutral,1)+" A");
            neutralPeak->setToolTip("Centrar la línea con mayor corriente de neutro.");
        }
        diagnose->setText("Diagnóstico   "+S::number(total)+(total==1?" alerta":" alertas")+
            (hidden ? " · "+S::number(hidden)+(hidden==1?" oculta":" ocultas") : S{})+
            (index.missing ? " · "+S::number(index.missing)+" sin límite" : S{}));
        diagnose->setToolTip(S::number(index.missing)+" líneas sin todos los límites de corriente.\n"
                             "Toda la red · Ctrl+K para buscar, ordenar y ajustar umbrales.");
        diagnose->setStyleSheet(total ? "background:#ffe3d8;color:#922e17;font-weight:bold;"
                                      : index.missing ? "background:#fff1cd;color:#714907;font-weight:bold;"
                                                      : "background:#006f67;color:white;font-weight:bold;");
    }
    void openIssues() {
        auto key=diagnosis::browse(this,index,limits,map->membership,map->hidden);
        refreshIndicators();
        if (!key.isEmpty()) locate(key);
        else choose(selected);
    }
    feeder::View *map = new feeder::View;
    feeder::Overview *mini = new feeder::Overview(map);
    QStackedWidget *stack = new QStackedWidget;
    QComboBox *viewMode = new QComboBox;
    QToolButton *filters = new QToolButton;
    QMenu *menu = new QMenu(filters);
    QLabel *mapScale = new QLabel;
    QWidget *legend = new QWidget;
    QHBoxLayout *legendRow = new QHBoxLayout(legend);
    Palette *recent = new Palette;
    std::vector<editing::Template> historyTools;
    std::optional<editing::Template> clip;
    QSettings preferences{QSettings::IniFormat, QSettings::UserScope, "RafaVillas", "Trifasico"};
    bool testing = QCoreApplication::arguments().contains("--check");
    bool networkView() const { return stack->currentWidget() == map; }
    void fitActive() {
        if (networkView())
            map->fit();
        else
            canvas->fit();
    }
    editing::Template templateFor(S k) {
        auto c = k.section('/', 0, 0).toStdString();
        if (!data.contains(k) || c == "buses")
            throw NetworkError("Selecciona una línea, un transformador o un dispositivo.");
        auto d = *data[k];
        int b = d.at(edge(c) ? "from_bus" : "bus");
        return {c, d, volts(n, b), edge(c) ? volts(n, d.at("to_bus")) : 0.};
    }
    void renderRecent() {
        recent->clear();
        for (size_t i = 0; i < historyTools.size(); i++) {
            auto &r = historyTools[i];
            auto &d = r.equipment;
            auto name = txt(d, "name");
            auto item = new QListWidgetItem(" " + S::number(i + 1) + "   " + name, recent);
            item->setSizeHint({140, 29});
            item->setForeground(blue);
            item->setData(Qt::UserRole, "recent/" + QByteArray::number(int(i)));
            item->setToolTip(label(r.kind) + " · " + name + " · " + unit(r.primary) +
                             "\nClic para repetir o arrastra a una barra. Alt+" + S::number(i + 1));
        }
        if (historyTools.empty()) {
            auto row = new QListWidgetItem("Añade o copia un equipo", recent);
            row->setFlags(Qt::NoItemFlags);
        }
        recent->setFixedHeight(std::max(1, int(historyTools.size())) * 30 + 5);
    }
    void remember(editing::Template t) {
        auto fingerprint = [](const editing::Template &r) {
            auto spec = r.encode();
            for (auto k : {"id", "name", "bus", "from_bus", "to_bus"})
                spec["equipment"].erase(k);
            return spec;
        };
        auto f = fingerprint(t);
        std::erase_if(historyTools, [&](auto &u) { return fingerprint(u) == f; });
        historyTools.insert(historyTools.begin(), t);
        if (historyTools.size() > 5)
            historyTools.resize(5);
        renderRecent();
        if (!testing) {
            Json arr = Json::array();
            for (auto &u : historyTools)
                arr.push_back(u.encode());
            preferences.setValue("recent/v1", QByteArray::fromStdString(arr.dump()));
        }
    }
    void returnTo(S k) {
        if (map->hidden.contains(map->membership.value(k)))
            applyFilter({});
        choose(k);
        if (networkView() && map->nodes.contains(k))
            map->ensureVisible(map->nodes.value(k), 50, 50);
        else
            canvas->ensureVisible(items[k], 50, 50);
    }
    void insertTool(editing::Template t, int b) {
        Json a = n;
        auto newKey = str(t.append(a, b, volts(n, b)));
        load(a);
        remember(t);
        returnTo(newKey);
        statusBar()->showMessage(
            "Añadido " + newKey.section('/', 1) + " en " + id(b) + "   ·   Ctrl+Z para deshacer", 3800);
    }
    void repeat(int index, int b = -1) {
        if (index < 0 || index >= int(historyTools.size())) {
            statusBar()->showMessage("Esta posición aún no tiene un equipo reciente.", 3000);
            return;
        }
        auto t = historyTools.at(index);
        int target = b >= 0 ? b : current();
        insertTool(t, target);
    }
    void duplicateNow() {
        auto t = templateFor(selected);
        auto source = t.equipment.at(edge(t.kind) ? "from_bus" : "bus").get<int>();
        insertTool(t, source);
    }
    void copyTool() {
        clip = templateFor(selected);
        remember(*clip);
        statusBar()->showMessage("Parámetros copiados. Selecciona una barra y pulsa Ctrl+V.", 4500);
    }
    void pasteTool() {
        if (!clip) {
            statusBar()->showMessage("Copia primero un equipo con Ctrl+C.", 3000);
            return;
        }
        insertTool(*clip, current());
    }
    void dispatch(Key c, int b, QPointF pos) {
        if (c.starts_with("recent/"))
            attempt([&] { repeat(str(c).section('/', 1).toInt(), b); });
        else
            create(c, b, pos);
    }
    void keyPressEvent(QKeyEvent *e) override {
        auto w = QApplication::focusWidget();
        if (w && (qobject_cast<QLineEdit *>(w) || qobject_cast<QComboBox *>(w) ||
                  qobject_cast<QAbstractSpinBox *>(w))) {
            QMainWindow::keyPressEvent(e);
            return;
        }
        auto mods = e->modifiers();
        auto code = e->key();
        if (mods == Qt::AltModifier && code >= Qt::Key_1 && code <= Qt::Key_5) {
            if (!e->isAutoRepeat())
                attempt([&] { repeat(code - Qt::Key_1); });
            return;
        }
        std::function<void()> fn;
        if (mods == Qt::ControlModifier) {
            if (code == Qt::Key_D)
                fn = [this] { duplicateNow(); };
            if (code == Qt::Key_C)
                fn = [this] { copyTool(); };
            if (code == Qt::Key_V)
                fn = [this] { pasteTool(); };
        } else if (mods == Qt::NoModifier) {
            if (code == Qt::Key_Delete)
                fn = [this] { remove(); };
            if (code == Qt::Key_F2 || code == Qt::Key_Return)
                fn = [this] { edit(selected); };
            if (code == Qt::Key_R)
                fn = [this] { repeat(0); };
            if (code == Qt::Key_F)
                fn = [this] { locate(selected); };
            if (code == Qt::Key_Space)
                fn = [this] {
                    if (toggle->isVisible())
                        toggle->click();
                };
            const QMap<int, Key> types = {{Qt::Key_L, "segments"},
                                          {Qt::Key_T, "transformers"},
                                          {Qt::Key_C, "loads"},
                                          {Qt::Key_B, "banks"},
                                          {Qt::Key_A, "faults"}};
            if (types.contains(code))
                fn = [this, c = types.value(code)] { create(c, -1); };
        }
        if (!fn) {
            QMainWindow::keyPressEvent(e);
            return;
        }
        if (!e->isAutoRepeat())
            attempt(fn);
        e->accept();
    }
    bool removable(const S &k) const {
        if (k == "buses/B0" || !items.contains(k))
            return false;
        if (k.startsWith("buses/"))
            return children.value(k).empty();
        if (!edge(items.value(k)->kind))
            return true;
        const auto targets = children.value(k);
        return targets.size() == 1 && children.value(targets.front()).empty();
    }
    void contextMenuFor(S k, QPoint pos) {
        choose(k);
        QMenu popup(this);
        popup.addAction("Editar propiedades\tF2", [this] { edit(selected); });
        popup.addAction("Centrar\tF", [this] { locate(selected); });
        if (k.startsWith("segments/"))
            popup.addAction("Flujos y fasores", [this] { flows(); });
        if (!k.startsWith("buses/")) {
            popup.addAction("Duplicar equipo\tCtrl+D", [this] { attempt([this] { duplicateNow(); }); });
            popup.addAction("Copiar equipo\tCtrl+C", [this] { attempt([this] { copyTool(); }); });
        }
        if (clip)
            popup.addAction("Pegar en " + id(current()) + "\tCtrl+V",
                            [this] { attempt([this] { pasteTool(); }); });
        auto group = popup.addMenu("Añadir en " + id(current()));
        for (auto &c : groups)
            if (c != "buses")
                group->addAction(label(c), [this, c] { create(c, -1); });
        if (!historyTools.empty())
            popup.addAction("Repetir último\tR", [this] { attempt([this] { repeat(0); }); });
        if (toggle->isVisible())
            popup.addAction(toggle->text() + "\tEspacio", [this] { toggle->click(); });
        if (removable(k))
            popup.addAction("Eliminar\tSupr", [this] { remove(); });
        popup.exec(pos);
    }
    void makeMap() {
        auto root = [](int b) { return "buses/" + id(b); };
        map->clear();
        if (!data.contains("buses/B0"))
            return;
        QMap<S, QStringList> exits, devices;
        for (auto it = children.cbegin(); it != children.cend(); ++it)
            if (it.key().startsWith("buses/"))
                for (auto &k : it.value())
                    (edge(items[k]->kind) ? exits : devices)[it.key()] << k;
        auto target = [&](const S &k) { return root(data[k]->at("to_bus")); };
        S origin = root(0), joint = origin;
        while (exits.value(joint).size() == 1)
            joint = target(exits[joint].first());
        if (exits.value(joint).isEmpty())
            joint = origin;
        map->roots = exits.value(joint);
        map->hidden.intersect(QSet<S>(map->roots.begin(), map->roots.end()));
        if (map->hidden.size() == map->roots.size())
            map->hidden.clear();
        for (int i = 0; i < map->roots.size(); ++i)
            map->colors[map->roots[i]] = feeder::color(i);
        // Identify all downstream components, including those hidden by the filter.
        QStringList visit{origin}, visible;
        QMap<S, int> depth;
        QMap<int, int> rows;
        while (!visit.empty()) {
            S k = visit.takeLast(), owner = map->membership.value(k);
            for (auto &d : devices.value(k))
                map->membership[d] = owner;
            if (!map->hidden.contains(owner)) {
                visible << k;
                rows[depth[k]] = std::max(rows.value(depth[k]), int((devices.value(k).size() + 1) / 2));
            }
            const auto outgoing = exits.value(k);
            for (auto edgeIt = outgoing.crbegin(); edgeIt != outgoing.crend(); ++edgeIt) {
                auto link = *edgeIt;
                S child = target(link);
                map->membership[link] = map->membership[child] = k == joint ? link : owner;
                depth[child] = depth[k] + 1;
                visit << child;
            }
        }
        QMap<int, double> heights;
        for (int level = 1; level <= rows.size(); ++level)
            heights[level] = heights[level - 1] + 113 + rows.value(level - 1) * 48;
        QMap<S, double> x;
        QMap<S, QStringList> show;
        double next = 0;
        // Allocate a separate interval per subtree and a horizontal corridor per depth.
        for (auto it = visible.crbegin(); it != visible.crend(); ++it) {
            auto k = *it;
            for (auto link : exits.value(k))
                if (!map->hidden.contains(link))
                    show[k] << target(link);
            if (show.value(k).empty()) {
                x[k] = next;
                next -= 171.;
            } else
                x[k] = (x[show[k].first()] + x[show[k].last()]) / 2;
        }
        auto tint = [&](S k) { return map->colors.value(map->membership.value(k), feeder::color(-1)); };
        auto tip = [&](S k) { return items[k]->toolTip(); };
        for (auto k : visible) {
            auto &bus = *data[k];
            double bx = x[k], y = heights[depth[k]];
            int b = bus["id"];
            auto c = tint(k);
            S value = layer == 1 ? unit(bus["v_ll"]) : index.points.constFind(k)->label(phaseMode(),true);
            if (layer == 2 || layer == 3)
                value = "AB "+unit(std::abs(ll(b)));
            map->place(k, id(b), value, c, 0, true, {bx, y}, tip(k));
            auto loads = devices.value(k);
            double splitY = heights[depth[k] + 1] - 78;
            if (!loads.empty() || !show.value(k).empty()) {
                auto bottom = show.value(k).empty() ? y + 23 + 48 * ((loads.size() - 1) / 2) : splitY;
                QPainterPath stem({bx, y});
                stem.lineTo(bx, bottom);
                map->path(k, stem, c);
            }
            for (int a = 0; a < loads.size(); ++a) {
                auto dev = loads[a];
                auto &d = *data[dev];
                bool live = d.at("enabled");
                double px = bx + ((a % 2) ? -42 : 42), py = y + 23 + 48 * (a / 2);
                QPainterPath tap({bx, py});
                tap.lineTo(px, py);
                tap.lineTo(px, py + 10);
                map->path(dev, tap, live ? c : QColor("#9dabb7"), live);
                auto type = items[dev]->kind;
                Key key = d.at("id");
                S note = type == "banks"   ? fmt(sol.bankPowers.at(key).imag() / 1000, 1) + " kvar"
                         : type == "loads" ? fmt(sol.loadPowers.at(key).real() / 1000, 1) + " kW"
                                           : txt(d, "kind");
                map->place(dev, str(key), live ? note : "Abierto", c,
                           type == "banks"   ? 4
                           : type == "loads" ? 3
                                             : 5,
                           live, {px, py + 14}, tip(dev));
            }
            auto kids = show.value(k);
            if (kids.isEmpty())
                continue;
            if (kids.size() > 1) {
                QPainterPath cross({x[kids.first()], splitY});
                cross.lineTo(x[kids.last()], splitY);
                map->path(k, cross, c);
                if (k == joint)
                    map->sceneData.addRect(
                        QRectF(x[kids.first()] - 5, splitY - 3, x[kids.last()] - x[kids.first()] + 10, 6),
                        QPen(c, 1.8), QBrush(Qt::white));
            }
            for (auto child : kids) {
                auto link = parents[child];
                auto &d = *data[link];
                auto col = tint(link);
                double px = x[child];
                auto h = heights[depth[child]];
                QPainterPath line({px, splitY});
                line.lineTo(px, h);
                map->path(link, line, col);
                map->sceneData.addEllipse(px - 3, splitY - 3, 6, 6, QPen(Qt::NoPen), QBrush(col));
                bool tx = items[link]->kind == "transformers";
                Key code = d.at("id");
                S note = tx ? txt(d, "group") : fmt(d.at("length_km"), 2) + " km";
                if (layer == 2) {
                    auto z = tx ? sol.transformerOutput.at(code) : sol.lineFlows.at(code).total.sending;
                    note = fmt(z.real() / 1000, 1) + " kW";
                    if (std::abs(z.real()) > 1e-7) {
                        int sign = z.real() > 0 ? 1 : -1;
                        double center = h - 19;
                        map->sceneData.addPolygon(QPolygonF{{px - 5, center - sign * 4},
                                                            {px + 5, center - sign * 4},
                                                            {px, center + sign * 4}},
                                                  Qt::NoPen, QBrush(col));
                    }
                } else if (layer == 3) {
                    auto z = tx ? sol.transformerLosses.at(code) : sol.segmentPowers.at(code);
                    note = fmt(z.real(), 0) + " W";
                } else if (!layer && !tx)
                    note = index.points.constFind(link)->label(phaseMode(),true);
                map->place(link, str(code), note, col, tx ? 2 : 1, true, {px, h - 39}, tip(link));
            }
        }
        map->sceneData.setSceneRect(map->sceneData.itemsBoundingRect().adjusted(-380, -380, 380, 380));
        map->highlight(selected);
        mini->reset();
        fillLegend();
        refreshIndicators();
    }
    void fillLegend() {
        while (auto item = legendRow->takeAt(0)) {
            if (auto w = item->widget()) {
                w->hide();
                w->deleteLater();
            }
            delete item;
        }
        menu->clear();
        auto all = menu->addAction("Mostrar toda la red");
        connect(all, &QAction::triggered, this,
                [this] { QTimer::singleShot(0, this, [this] { applyFilter({}); }); });
        if (!map->roots.isEmpty())
            menu->addSeparator();
        int num = 0;
        for (auto k : map->roots) {
            auto text = txt(*data[k], "name");
            if (text == txt(*data[k], "id"))
                text = txt(*data["buses/" + id(data[k]->at("to_bus"))], "name");
            auto col = map->colors.value(k);
            QPixmap pix(12, 12);
            pix.fill(col);
            auto a = menu->addAction(QIcon(pix), txt(*data[k], "id") + "   " + text);
            a->setCheckable(true);
            a->setChecked(!map->hidden.contains(k));
            connect(a, &QAction::triggered, this, [this, k](bool on) {
                auto hide = map->hidden;
                if (on)
                    hide.remove(k);
                else
                    hide.insert(k);
                if (hide.size() == map->roots.size())
                    hide.clear();
                QTimer::singleShot(0, this, [this, hide] { applyFilter(hide); });
            });
            if (map->hidden.contains(k) || ++num > 6)
                continue;
            auto chip = new QPushButton(QFontMetrics(font()).elidedText(text, Qt::ElideRight, 94));
            chip->setToolTip("Aislar " + text + " · Vuelve a pulsar para mostrar la red completa");
            chip->setStyleSheet(
                "QPushButton{border:none;border-radius:0;border-bottom:3px solid " + col.name() +
                ";color:" + col.name() +
                ";font-size:12px;font-weight:600;padding:5px 8px;} QPushButton:hover{background:#eef3fa;}");
            legendRow->addWidget(chip);
            connect(chip, &QPushButton::clicked, this, [this, k] {
                QSet<S> hide;
                if (map->roots.size() - map->hidden.size() > 1) {
                    for (auto r : map->roots)
                        if (k != r)
                            hide.insert(r);
                }
                applyFilter(hide);
            });
        }
        if (num > 6)
            legendRow->addWidget(new QLabel(" +" + S::number(num - 6)));
        legendRow->addStretch();
        filters->setText(map->hidden.isEmpty()
                             ? "Filtrar salidas  ▾"
                             : S::number(num) + " de " + S::number(map->roots.size()) + " visibles  ▾");
    }
    void applyFilter(QSet<S> hide) {
        map->hidden = hide;
        makeMap();
        if (!items.isEmpty() && !map->nodes.contains(selected))
            choose("buses/B0");
        map->fit();
    }

    void report(const std::exception &e) {
        if (QCoreApplication::arguments().contains("--check"))
            throw NetworkError(e.what());
        QMessageBox::warning(this, "Revisa los datos", S::fromUtf8(e.what()));
    }
    template <class F> void attempt(F run) {
        try {
            run();
        } catch (const std::exception &e) {
            report(e);
        }
    }
    void snapshot() {
        if (undo.size() > 39)
            undo.erase(undo.begin());
        undo.push_back(n);
        redo.clear();
        dirty = true;
    }
    void load(Json next, bool record = true, bool fit = false) {
        if (busy) throw NetworkError("Ya hay un cálculo en curso.");
        QScopedValueRollback<bool> guard(busy,true);
        auto result=background::calculate(this,[net=std::move(next)]() mutable {
            auto solution=solveNetwork(upgrade(std::move(net)));
            auto info=diagnosis::inspect(solution);
            return std::make_pair(std::move(solution),std::move(info));
        });
        if (record) snapshot();
        sol=std::move(result.first);
        index=std::move(result.second);
        n=sol.topology.network;
        draw();
        if (fit) {
            canvas->fit();
            map->fit();
        } else
            canvas->sheet.setSceneRect(canvas->sheet.itemsBoundingRect().adjusted(-550, -550, 550, 550));
    }
    void history(bool back) {
        auto &a = back ? undo : redo;
        auto &b = back ? redo : undo;
        if (a.empty())
            return;
        auto previous=n;
        load(a.back(), false);
        b.push_back(std::move(previous));
        a.pop_back();
        dirty = true;
    }
    int current() {
        if (!data.contains(selected))
            return 0;
        auto &d = *data[selected];
        return selected.startsWith("buses/") ? d["id"].get<int>()
               : d.contains("bus")           ? d["bus"].get<int>()
                                             : d["to_bus"].get<int>();
    }
    void create(Key c, int b, QPointF pos = {}) {
        attempt([&] {
            if (b < 0)
                b = current();
            Json a = n, d;
            int k = 0;
            for (auto &bus : a["buses"])
                k = std::max(k, bus["id"].get<int>() + 1);
            if (c == "segments") {
                d = editing::newSegment(k);
                d["id"] = editing::uniqueId(a[c], "L");
                d["name"] = d["id"];
            } else if (c == "transformers") {
                d = {{"id", editing::uniqueId(a[c], "T")},
                     {"name", "Transformador"},
                     {"group", "Dyn11"},
                     {"kva", 250},
                     {"uk_pct", 5},
                     {"pcu_w", 3150},
                     {"p0_w", 520},
                     {"i0_pct", 1.2}};
            } else if (c == "loads") {
                d = editing::newLoad(a);
                d["model"] = "CP";
            } else if (c == "banks") {
                d = editing::newBank(a);
                d["v_nom_ll"] = volts(n, b);
            } else if (c == "faults")
                d = editing::newFault(a);
            else
                return;
            if (edge(c)) {
                d["from_bus"] = b;
                d["to_bus"] = k;
            } else
                d["bus"] = b;
            if (!settings(this, a, c, d, true))
                return;
            a[c].push_back(d);
            S key = uid(c, d);
            if (!pos.isNull())
                a["layout"][key.toStdString()] = {pos.x(), pos.y()};
            load(a, true, true);
            returnTo(key);
            remember(templateFor(key));
        });
    }
    void edit(S key) {
        attempt([&] {
            auto a = n;
            auto *d = findItem(a, key);
            if (!d)
                return;
            if (settings(this, a, key.section('/', 0, 0).toStdString(), *d, false)) {
                load(a);
                if (!key.startsWith("buses/"))
                    remember(templateFor(key));
            }
        });
    }
    S warning(S key, int b) {
        if (!data.contains(key))
            return "Elige un equipo.";
        S dest = "buses/" + id(b);
        if (!data.contains(dest))
            return "Elige una barra existente.";
        if (key == "buses/B0")
            return "La barra de origen B0 no se puede realimentar.";
        S link = key.startsWith("buses/") ? parents.value(key) : key;
        if (!data.contains(link))
            return "Falta el enlace de entrada.";
        if (parents.value(link) == dest)
            return "El equipo ya pertenece a esa barra.";
        for (S k = dest; !k.isEmpty(); k = parents.value(k))
            if (k == link)
                return "Esa conexión cerraría un ciclo.";
        auto &d = *data[link];
        int old = d.contains("bus") ? d["bus"].get<int>() : d["from_bus"].get<int>();
        if (volts(n, old) != volts(n, b))
            return "Niveles de tensión distintos. Usa un transformador o revisa los datos de placa.";
        if (items[link]->kind == "loads" && d["kind"] == "LN" &&
            !sol.voltages.contains(std::to_string(b) + ":n"))
            return "La barra de destino no dispone de neutro.";
        return {};
    }
    void attach(S key, int bus) {
        auto why = warning(key, bus);
        if (!why.isEmpty()) {
            statusBar()->showMessage(why, 4000);
            return;
        }
        attempt([&] {
            Json a = n;
            auto *o = findItem(a, key);
            if (!o)
                return;
            if (key.startsWith("buses/")) {
                if (o->at("id") == 0)
                    throw NetworkError("La fuente se mantiene en B0.");
                for (auto c : {"segments", "transformers"})
                    for (auto &e : a[c])
                        if (e["to_bus"] == o->at("id"))
                            e["from_bus"] = bus;
            } else
                (*o)[o->contains("bus") ? "bus" : "from_bus"] = bus;
            load(a, true, true);
        });
    }
    void remove() {
        attempt([&] {
            if (!data.contains(selected))
                return;
            auto c = selected.section('/', 0, 0).toStdString();
            auto a = n;
            if (c == "buses") {
                if (selected == "buses/B0" || !children.value(selected).empty()) {
                    statusBar()->showMessage("Solo se puede eliminar una barra terminal vacía y su enlace.",
                                             4400);
                    return;
                }
                choose(parents.value(selected));
                c = items[selected]->kind;
            }
            auto parent = parents.value(selected);
            if (edge(c)) {
                int b = current();
                if (!children.value("buses/" + id(b)).isEmpty())
                    throw NetworkError("Primero reasigna o quita los equipos aguas abajo.");
                auto &list = a["buses"];
                list.erase(std::remove_if(list.begin(), list.end(), [&](auto &o) { return o["id"] == b; }),
                           list.end());
                if (a.contains("layout"))
                    a["layout"].erase(("buses/" + id(b)).toStdString());
            }
            auto &list = a[c];
            list.erase(
                std::remove_if(list.begin(), list.end(), [&](auto &o) { return uid(c, o) == selected; }),
                list.end());
            if (a.contains("layout"))
                a["layout"].erase(selected.toStdString());
            load(a);
            if (items.contains(parent))
                returnTo(parent);
        });
    }
    void split() {
        attempt([&] {
            if (!selected.startsWith("segments/"))
                throw NetworkError("Selecciona una línea para crear una derivación en su recorrido.");
            bool ok;
            auto percent = QInputDialog::getDouble(this, "Derivación", "Posición desde el origen (%)", 50,
                                                   0.1, 99.9, 1, &ok) /
                           100.;
            if (!ok)
                return;
            Json a = n;
            auto &e = *findItem(a, selected);
            Json tail = e;
            int k = 0;
            for (auto &bus : a["buses"])
                k = std::max(k, bus["id"].get<int>() + 1);
            a["buses"].push_back({{"id", k}, {"name", "Derivación"}, {"v_ll", volts(n, e["from_bus"])}});
            tail["from_bus"] = k;
            e["to_bus"] = k;
            tail["id"] = editing::uniqueId(a["segments"], "L");
            tail["name"] = tail["id"];
            auto scale = [](Json &line, double r) {
                line["length_km"] = line["length_km"].get<double>() * r;
                if (line["impedance_unit"] == "ohm") {
                    for (auto &z : line["z"])
                        for (auto &part : z)
                            part = part.get<double>() * r;
                    for (auto &v : line["neutral_z"])
                        v = v.get<double>() * r;
                }
            };
            scale(e, percent);
            scale(tail, 1 - percent);
            a["segments"].push_back(tail);
            load(a, true, true);
            returnTo("buses/" + id(k));
        });
    }
    void route(S k) {
        if (!wires.contains(k))
            return;
        auto from = items[parents[k]], to = items[k];
        auto p = from->pos() + QPointF(0, from->kind == "buses" ? 34 : 47);
        auto end = to->pos() + QPointF(0, -25);
        QPainterPath path(p);
        if (std::abs(p.x() - end.x()) > 1) {
            double y = from->track + 67.;
            path.lineTo(p.x(), y);
            path.lineTo(end.x(), y);
        }
        path.lineTo(end);
        wires[k]->setPath(path);
    }
    Complex ll(int b, Key pair = "ab") {
        auto k = std::to_string(b) + ":";
        return sol.voltages.at(k + pair[0]) - sol.voltages.at(k + pair[1]);
    }
    S busLabel(int b) const { return busText(*data.value("buses/" + id(b))); }
    void locate(S k) {
        if (!items.contains(k))
            return;
        if (!map->nodes.contains(k)) {
            auto hidden=map->hidden;
            hidden.remove(map->membership.value(k));
            applyFilter(hidden);
        }
        choose(k);
        if (networkView()) {
            map->focusKey(k);
            map->setFocus();
            return;
        }
        canvas->setFocus();
        canvas->resetTransform();
        canvas->centerOn(items[k]);
    }
    static S fold(S value) {
        return value.toCaseFolded()
            .normalized(QString::NormalizationForm_D)
            .remove(QRegularExpression(R"(\p{Mn})"));
    }
    void connections(bool check = false) {
        QDialog dialog(this);
        dialog.resize(1080, 625);
        dialog.setWindowTitle("Buscar conexiones");
        auto main = new QVBoxLayout(&dialog);
        main->setContentsMargins(18, 16, 18, 16);
        auto query = new QLineEdit;
        query->setPlaceholderText("Buscar por nombre, barra, línea, tensión o equipo conectado…");
        query->setClearButtonEnabled(true);
        auto category = new QComboBox;
        category->addItem("Todos los equipos", "");
        for (auto &c : groups)
            category->addItem(label(c), str(c));
        auto bar = new QHBoxLayout;
        bar->addWidget(query, 1);
        bar->addWidget(category);
        main->addLayout(bar);
        auto table = new QTableWidget(items.size(), 5);
        table->setHorizontalHeaderLabels({"Equipo", "Nombre", "Origen o conexión", "Destino", "Detalle"});
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->verticalHeader()->hide();
        table->setAlternatingRowColors(true);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
        table->setStyleSheet("QTableWidget "
                             "{border:none;gridline-color:#dce6ee;selection-background-color:#d7f2ee;"
                             "selection-color:#16433d;}QHeaderView::section{background:#e9f0f6;padding:8px;"
                             "border:none;font-weight:600;font-size:13px;}");
        main->addWidget(table, 1);
        auto footer = new QHBoxLayout;
        auto count = new QLabel;
        auto ok = new QPushButton("Centrar en el unifilar");
        ok->setDefault(true);
        ok->setStyleSheet("background:#00796f;color:white;font-weight:bold;padding:9px;");
        footer->addWidget(count, 1);
        footer->addWidget(ok);
        main->addLayout(footer);
        QMap<int, QStringList> attached;
        for (auto &c : {"loads", "banks", "faults"})
            for (auto &o : n[c])
                attached[o["bus"]] << txt(o, "id") + " " + txt(o, "name");
        int i = 0;
        for (auto &c : groups)
            for (auto &o : n[c]) {
                S k = uid(c, o), origin, finish, note, related;
                auto add = [&](int b) { related += " " + attached.value(b).join(" ") + " " + busLabel(b); };
                if (c == "buses") {
                    int b = o["id"];
                    add(b);
                    origin = b ? parents[k].section('/', 1) : "Fuente";
                    finish = children.value(k).isEmpty()
                                 ? "Terminal"
                                 : S::number(children[k].size()) +
                                       (children[k].size() == 1 ? " salida" : " salidas");
                    note = unit(o["v_ll"]);
                } else if (edge(c)) {
                    int a = o["from_bus"], b = o["to_bus"];
                    origin = busLabel(a);
                    finish = busLabel(b);
                    add(a);
                    add(b);
                    note = c == "segments" ? fmt(o["length_km"], 3) + " km"
                                           : txt(o, "group") + " · " + fmt(o["kva"], 0) + " kVA";
                } else {
                    int b = o["bus"];
                    origin = busLabel(b);
                    related = parents["buses/" + id(b)].section('/', 1);
                    finish = o["enabled"].get<bool>() ? "Conectado" : "Desconectado";
                    note = connectionName(txt(o, c == "banks" ? "connection" : "kind"));
                    if (c == "loads")
                        note += " · " + txt(o, "model");
                }
                QStringList cols{label(c) + "  " + k.section('/', 1), txt(o, "name"), origin, finish, note};
                for (int j = 0; j < cols.size(); ++j) {
                    auto cell = new QTableWidgetItem(cols.at(j));
                    cell->setToolTip(cols.at(j));
                    table->setItem(i, j, cell);
                }
                table->item(i, 0)->setData(Qt::UserRole, k);
                table->item(i, 0)->setData(Qt::UserRole + 1, fold(cols.join(" ") + " " + related));
                ++i;
            }
        table->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
        table->setSortingEnabled(true);
        auto filter = [&] {
            auto words = fold(query->text()).simplified().split(' ', Qt::SkipEmptyParts);
            int visible = 0, first = -1;
            for (int row = 0; row < table->rowCount(); ++row) {
                auto it = table->item(row, 0);
                S key = it->data(Qt::UserRole).toString();
                bool show =
                    !category->currentIndex() || key.section('/', 0, 0) == category->currentData().toString();
                S terms = it->data(Qt::UserRole + 1).toString();
                for (auto &term : words)
                    show &= terms.contains(term);
                table->setRowHidden(row, !show);
                if (show) {
                    visible++;
                    if (first < 0 || key == selected)
                        first = row;
                }
            }
            if (first >= 0)
                table->setCurrentCell(first, 0);
            ok->setEnabled(visible > 0);
            count->setText(S::number(visible) + (visible == 1 ? " coincidencia" : " coincidencias") +
                           "   ·   Doble clic para localizar el equipo.");
        };
        connect(query, &QLineEdit::textChanged, &dialog, filter);
        connect(category, &QComboBox::currentIndexChanged, &dialog, filter);
        connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
        connect(table, &QTableWidget::cellDoubleClicked, &dialog, &QDialog::accept);
        filter();
        query->setFocus();
        if (check) {
            category->setCurrentIndex(category->findData("segments"));
            query->setText("oficinas linea");
            if (!ok->isEnabled() ||
                table->item(table->currentRow(), 0)->data(Qt::UserRole).toString() != "segments/L3")
                throw NetworkError("No encontró L3 por su carga.");
            query->clear();
            category->setCurrentIndex(0);
            dialog.show();
            QApplication::processEvents();
            dialog.grab().save("conexiones.png");
            return;
        }
        if (dialog.exec() == QDialog::Accepted && table->currentRow() >= 0 && ok->isEnabled())
            locate(table->item(table->currentRow(), 0)->data(Qt::UserRole).toString());
    }

    void flows() {
        if (sol.lineFlows.empty()) {
            statusBar()->showMessage("Añade una línea para analizar sus flujos.", 4500);
            return;
        }
        int mode=phaseMode();
        auto phase=mode && !layer ? diagnosis::phase(mode<5?mode-1:mode-5).toLower() : S{};
        study::FlowDialog dialog(this, sol,
                                 selected.startsWith("segments/") ? data[selected]->at("id").get<Key>() : "", phase);
        dialog.exec();
    }
    void draw() {
        canvas->picked = nullptr;
        canvas->wire = nullptr;
        canvas->sheet.clear();
        items.clear();
        parents.clear();
        wires.clear();
        children.clear();
        data.clear();
        QSignalBlocker lock(search);
        search->clear();
        auto root = [](int i) { return "buses/" + id(i); };
        std::map<int, double> nominal;
        for (auto &b : n["buses"])
            nominal[b["id"]] = b["v_ll"];
        for (auto &c : groups)
            for (auto &o : n[c]) {
                S k = uid(c, o);
                data[k] = &o;
                S name = txt(o, "name"), note;
                QColor col = navy;
                auto key = c == "buses" ? Key{} : o["id"].get<Key>();
                if (c == "buses") {
                    int b = o["id"];
                    double vn = nominal.at(b);
                    name = id(b) + "  " + name;
                    note = !layer ? index.points.constFind(k)->label(phaseMode(),false) : "AB "+unit(std::abs(ll(b)));
                    if (layer == 1)
                        note = "Nominal   " + unit(vn);
                    col = vn >= 1000 ? blue : teal;
                } else if (edge(c)) {
                    int start = o["from_bus"], end = o["to_bus"];
                    parents[k] = root(start);
                    parents[root(end)] = k;
                    if (c == "segments") {
                        name = str(key);
                        note = index.points.constFind(k)->label(phaseMode(),false) + "|" + fmt(o["length_km"], 3) + " km";
                        if (layer == 1)
                            note = id(start) + " → " + id(end) + "|" + unit(nominal.at(start));
                        if (layer == 2) {
                            auto f = sol.lineFlows.at(key).total.sending;
                            note = fmt(f.real() / 1000) + " kW|" + fmt(f.imag() / 1000) + " kvar";
                        }
                        if (layer == 3)
                            note = fmt(sol.segmentPowers.at(key).real()) + " W|pérdidas";
                    } else {
                        auto out = sol.transformerOutput.at(key);
                        auto pct = std::abs(out) / o["kva"].get<double>() / 10.;
                        note = txt(o, "group") + "|" + fmt(pct) + " %";
                        col = pct > 100 ? red : amber;
                        name = str(key) + " · " + fmt(o["kva"], 0) + " kVA";
                        if (layer == 1)
                            note = unit(nominal[start]) + "|" + unit(nominal[end]);
                        if (layer == 2)
                            note = fmt(out.real() / 1000) + " kW|" + fmt(out.imag() / 1000) + " kvar";
                        if (layer == 3)
                            note = fmt(sol.transformerLosses.at(key).real()) + " W|pérdidas";
                    }
                } else {
                    parents[k] = root(o["bus"]);
                    if (c == "loads") {
                        note =
                            txt(o, "model") + "   ·   " + fmt(sol.loadPowers.at(key).real() / 1000) + " kW";
                        col = blue;
                    }
                    if (c == "banks") {
                        note = fmt(sol.bankPowers.at(key).imag() / 1000) + " kvar";
                        col = teal;
                    }
                    if (c == "faults") {
                        note = txt(o, "kind") + " · " + txt(o, "phases");
                        col = red;
                    }
                    if (layer == 1)
                        note = id(o["bus"]) + "   ·   " + str(key);
                    if (layer == 2 && c == "loads")
                        note = power(sol.loadPowers.at(key));
                    if (!o["enabled"].get<bool>()) {
                        note = "Desconectado";
                        col = Qt::gray;
                    }
                }
                auto item = new Symbol(c, k, name, note, col);
                if (layer == 2 && edge(c)) {
                    double p = c == "segments" ? sol.lineFlows.at(key).total.sending.real()
                                               : sol.transformerOutput.at(key).real();
                    item->direction = p > 1e-7 ? 1 : p < -1e-7 ? -1 : 0;
                }
                items[k] = item;
                canvas->sheet.addItem(item);
                S desc = c == "buses"
                             ? busText(o)
                             : str(key) + (str(key) == txt(o, "name") ? S{} : " · " + txt(o, "name"));
                if (edge(c))
                    desc += "  |  " + id(o["from_bus"]) + " → " + id(o["to_bus"]);
                else if (c != "buses")
                    desc += "  |  " + id(o["bus"]);
                item->setToolTip(desc + "\n" + note.replace("|", " · ") + "\nDoble clic para editar");
                search->addItem(desc, k);
            }
        for (auto it = parents.begin(); it != parents.end(); ++it)
            children[it.value()] << it.key();
        // Recorrido iterativo para que la profundidad no consuma la pila de la interfaz.
        // Cada hoja reserva una columna. Un alimentador solo puede ocupar las
        // columnas de sus descendientes. Los codos de una fila comparten una
        // cota libre entre filas y nunca atraviesan las cajas de los símbolos.
        struct Range {
            int level = 0;
            double left = 0, right = 0;
        };
        QMap<S, Range> spans;
        QStringList pending{root(0)}, order;
        QMap<int, QStringList> rows;
        double next = 0;
        while (!pending.empty()) {
            S k = pending.takeLast();
            order << k;
            auto &r = spans[k];
            rows[r.level] << k;
            const auto kids = children.value(k);
            if (kids.isEmpty()) {
                r.left = r.right = next;
                next += 352;
            }
            for (auto it = kids.crbegin(); it != kids.crend(); ++it) {
                spans[*it].level = r.level + 1;
                pending << *it;
            }
        }
        for (auto it = order.crbegin(); it != order.crend(); ++it) {
            auto kids = children.value(*it);
            if (!kids.empty()) {
                spans[*it].left = spans[kids.first()].left;
                spans[*it].right = spans[kids.last()].right;
            }
        }
        Json corrected = Json::object();
        bool adjusted = false;
        for (auto &row : rows) {
            for (int i = 0; i < row.size(); ++i) {
                auto k = row[i];
                auto obj = items[k];
                auto r = spans[k];
                obj->outgoing = children.contains(k);
                obj->track = r.level * 112.;
                obj->corridor = QRectF(r.left - 152, obj->track - 10, r.right - r.left + 304, 20);
                obj->setPos((r.left + r.right) * .5, obj->track);
            }
            for (int i = 0; i < row.size(); ++i) {
                auto k = row[i];
                auto obj = items[k];
                obj->left = i ? items[row[i - 1]] : nullptr;
                obj->right = i + 1 < row.size() ? items[row[i + 1]] : nullptr;
                obj->bounded = true;
                if (n.contains("layout") && n["layout"].contains(k.toStdString())) {
                    auto xy = pairComplex(n["layout"][k.toStdString()]);
                    QPointF requested(xy.real(), xy.imag());
                    obj->setPos(requested);
                    adjusted |= obj->pos() != requested;
                    corrected[k.toStdString()] = {obj->x(), obj->y()};
                }
            }
        }
        if (n.contains("layout"))
            n["layout"] = corrected;
        if (adjusted)
            statusBar()->showMessage("Se ajustaron las posiciones para respetar la separación entre equipos.",
                                     4200);
        for (auto it = items.begin(); it != items.end(); ++it) {
            auto k = it.key();
            if (parents.contains(k)) {
                auto w = canvas->sheet.addPath({}, QPen(QColor("#7893a9"), 2.2));
                w->setZValue(-1);
                wires[k] = w;
                route(k);
            }
            it.value()->reroute = [this, k] {
                route(k);
                for (auto child : children.value(k))
                    route(child);
            };
        }
        auto p = sol.sourcePower;
        metrics->setText("   " + txt(n, "name") + "      •      " + S::number(n["buses"].size()) +
                         " barras      •      " + power(p) + "      •      FP " +
                         (std::abs(p) < 1e-7 ? S("—") : fmt(powerFactor(p), 3)) + "      •      " +
                         S::number(sol.iterations) + " iter.");
        metrics->setToolTip(metrics->text());
        setWindowTitle("Simulador trifásico   /   " + txt(n, "name"));
        makeMap();
        choose(items.contains(selected) && (!networkView() || map->nodes.contains(selected)) ? selected
                                                                                             : root(0));
    }
    void choose(S k) {
        if (!items.contains(k))
            return;
        for (auto child : children.value(selected))
            if (wires.contains(child))
                wires[child]->setPen(QPen(QColor("#7893a9"), 2.2));
        if (wires.contains(selected))
            wires[selected]->setPen(QPen(QColor("#7893a9"), 2.2));
        selected = k;
        map->highlight(k);
        for (auto child : children.value(k))
            if (wires.contains(child))
                wires[child]->setPen(QPen(blue, 3.1));
        if (wires.contains(k))
            wires[k]->setPen(QPen(blue, 3.1));
        canvas->sheet.clearSelection();
        items[k]->setSelected(true);
        search->setCurrentIndex(search->findData(k));
        auto &o = *data[k];
        Key c = items[k]->kind;
        S line;
        title->setText(txt(o, "name"));
        summary->setText(label(c) + "  /  " + k.section('/', 1));
        if (c == "buses") {
            int b = o["id"];
            line = "Nominal  " + unit(o["v_ll"]) + "\n";
            for (auto key : {"ab", "bc", "ca"})
                line += "V" + S(key) + "    " + unit(std::abs(ll(b, key))) + "\n";
            auto prefix = std::to_string(b) + ":";
            if (sol.voltages.contains(prefix + "n"))
                for (auto p : {"a", "b", "c"})
                    line += "V" + S(p) + "n    " +
                            unit(std::abs(sol.voltages[prefix + p] - sol.voltages[prefix + "n"])) + "\n";
            if (!b)
                line +=
                    "\nFuente   " + fmt(n["source"]["frequency_hz"], 0) + " Hz\n" + power(sol.sourcePower);
        } else {
            Key key = o["id"];
            if (edge(c))
                line = "De  " + busLabel(o["from_bus"]) + "\nA    " + busLabel(o["to_bus"]) + "\n";
            else
                line = busLabel(o["bus"]) + "\n";
            if (c == "transformers") {
                auto loss = sol.transformerLosses.at(key), out = sol.transformerOutput.at(key);
                line += unit(volts(n, o["from_bus"])) + " / " + unit(volts(n, o["to_bus"])) + "\n" +
                        txt(o, "group") + "   ·   " + fmt(o["kva"], 0) + " kVA\nTap   " + fmt(o["tap_pct"]) +
                        " %\n\nSalida\n" + power(out) + "\nCarga   " +
                        fmt(std::abs(out) / o["kva"].get<double>() / 10.) + " %\nPérdidas   " +
                        fmt(loss.real()) + " W\n";
            }
            if (c == "segments") {
                const auto &f = sol.lineFlows.at(key).total;
                line += "\nEnvío\n" + power(f.sending) + "\nRecepción\n" + power(f.receiving) +
                        "\nPérdidas\nΔP   " + fmt(f.loss.real(), 2) + " W     ΔQ   " + fmt(f.loss.imag(), 2) +
                        " var\n";
            }
            if (c == "loads")
                line += connectionName(txt(o, "kind")) + "   ·   " + txt(o, "model") + "\n" +
                        power(sol.loadPowers.at(key)) + "\n";
            if (c == "banks")
                line += power(sol.bankPowers.at(key)) + "\n";
            line += "Corrientes RMS\n";
            for (auto &br : sol.topology.branches)
                if (br.owner == key &&
                    ((c == "segments" && br.kind == "line") || (c == "loads" && br.kind == "load") ||
                     (c == "banks" && br.kind == "bank") || (c == "faults" && br.kind == "fault") ||
                     (c == "transformers" && br.kind == "tx_l")))
                    line += "I" + str(br.phase) + "    " + fmt(std::abs(sol.branchCurrents.at(br.id)), 2) +
                            " A\n";
        }
        bool device = !edge(c) && c != "buses";
        toggle->setVisible(device);
        duplicate->setVisible(c != "buses");
        removeButton->setEnabled(removable(k));
        removeButton->setToolTip(removable(k)      ? "Eliminar el elemento seleccionado"
                                 : k == "buses/B0" ? "La barra de origen se conserva."
                                                   : "Reasigna o elimina los elementos aguas abajo primero.");
        derive->setVisible(c == "segments");
        analyze->setVisible(c == "segments");
        if (device)
            toggle->setText(o.value("enabled", true) ? "Desconectar" : "Conectar");
        if (auto it=index.points.constFind(k);it!=index.points.cend()) {
            auto messages=it->warnings(limits);
            line=(messages.isEmpty()?S{}:messages.join("\n")+"\n")+
                 it->detail()+"\n\n"+line;
        }
        details->setText(line);
        if (auto scroll=details->parentWidget()->parentWidget())
            if (auto area=qobject_cast<QScrollArea*>(scroll)) area->verticalScrollBar()->setValue(0);
    }
    void save() {
        auto file = QFileDialog::getSaveFileName(this, "Guardar red", path.isEmpty() ? "Red.json" : path,
                                                 "Red (*.json)");
        if (file.isEmpty())
            return;
        QSaveFile out(file);
        auto bytes = QByteArray::fromStdString(n.dump(2));
        if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
            throw NetworkError("No se pudo guardar la red.");
        dirty = false;
        path = file;
    }
    bool discard() {
        if (!dirty)
            return true;
        auto r = QMessageBox::question(this, "Cambios sin guardar", "¿Guardar antes de continuar?",
                                       QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
        if (r == QMessageBox::Save) {
            attempt([&] { save(); });
            return !dirty;
        }
        return r == QMessageBox::Discard;
    }
    void closeEvent(QCloseEvent *e) override {
        if (!busy && discard())
            e->accept();
        else
            e->ignore();
    }
    void replace(Json a, S file = {}) {
        if (!discard())
            return;
        load(a, false, true);
        if (!map->hidden.isEmpty()) applyFilter({});
        path = file;
        dirty = false;
        undo.clear();
        redo.clear();
    }
    void output() {
        S filter = "Diagrama PDF (*.pdf)";
        S f = QFileDialog::getSaveFileName(this, "Exportar estudio", "Estudio",
                                           filter + ";;Ramas CSV (*.csv);;Resultados JSON (*.json)", &filter);
        if (f.isEmpty())
            return;
        if (filter.startsWith("Diagrama")) {
            QPdfWriter writer(f);
            writer.setPageSize(QPageSize(QPageSize::A3));
            QPainter p(&writer);
            if (!p.isActive())
                throw NetworkError("No se pudo crear el PDF.");
            if (networkView()) {
                map->sceneData.clearSelection();
                map->sceneData.render(&p, {}, map->sceneData.itemsBoundingRect().adjusted(-20, -20, 20, 20));
                map->highlight(selected);
                return;
            }
            canvas->sheet.clearSelection();
            for (auto wire : wires)
                wire->setPen(QPen(QColor("#7893a9"), 2.2));
            canvas->sheet.render(&p, {}, canvas->sheet.itemsBoundingRect().adjusted(-10, -10, 10, 10));
            choose(selected);
        } else {
            QSaveFile out(f);
            auto bytes = QByteArray::fromStdString(filter.startsWith("Ramas") ? resultsCsv(sol)
                                                                              : solutionJson(sol).dump(2));
            if (!out.open(QIODevice::WriteOnly) || out.write(bytes) != bytes.size() || !out.commit())
                throw NetworkError("No se pudo exportar.");
        }
    }
    void results() {
        QDialog d(this);
        d.resize(1180, 570);
        d.setWindowTitle("Barras · tensiones RMS y fase de menor tensión");
        auto l = new QVBoxLayout(&d);
        auto table = new QTableWidget(n["buses"].size(), 13);
        table->setObjectName("busResults");
        l->addWidget(table);
        table->setHorizontalHeaderLabels(
            {"Barra", "Nombre", "Base LL (V)", "AB (V)", "BC (V)", "CA (V)", "AN (V)", "BN (V)", "CN (V)", "AB (pu)", "Mín. LL pu", "Mín. pu", "Par mín."});
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->verticalHeader()->hide();
        table->setAlternatingRowColors(true);
        int i = 0;
        for (auto &b : n["buses"]) {
            int k = b["id"];
            double v = b["v_ll"], x = std::abs(ll(k)), y = std::abs(ll(k, "bc")), z = std::abs(ll(k, "ca"));
            table->setItem(i, 0, new QTableWidgetItem(id(k)));
            table->setItem(i, 1, new QTableWidgetItem(txt(b, "name")));
            int j = 2;
            const auto &p=index.points.constFind("buses/"+id(k)).value();
            auto numeric=[&](double a) {
                auto it=new QTableWidgetItem;
                it->setData(Qt::DisplayRole,std::round(a*10000)/10000.);
                table->setItem(i,j++,it);
            };
            for (double a:{v,x,y,z}) numeric(a);
            for (int phase=0;phase<3;++phase) {
                if (p.v[phase]) numeric(*p.v[phase]*v/std::sqrt(3.));
                else table->setItem(i,j++,new QTableWidgetItem("—"));
            }
            numeric(x/v);
            numeric(std::min({x,y,z})/v);
            numeric(*p.v[p.low]);
            table->setItem(i,j,new QTableWidgetItem(diagnosis::channel(p.low)));
            if (*p.v[p.low]<limits.low-1e-9) {
                table->item(i,j-1)->setForeground(red);
                table->item(i,j)->setForeground(red);
            }
            ++i;
        }
        table->setSortingEnabled(true);
        table->sortItems(11,Qt::AscendingOrder);
        table->horizontalHeader()->setMinimumSectionSize(83);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        connect(table, &QTableWidget::cellDoubleClicked, &d, [&](int i, int) {
            locate("buses/" + table->item(i, 0)->text());
            d.accept();
        });
        l->addWidget(new QLabel("Mín. pu considera todas las tensiones disponibles. El guion indica ausencia de neutro local. Doble clic para centrar."));
        d.exec();
    }
    void raw() {
        QDialog d(this);
        d.resize(780, 660);
        d.setWindowTitle("Red completa · edición avanzada");
        auto l = new QVBoxLayout(&d);
        auto t = new QPlainTextEdit(str(n.dump(2)));
        l->addWidget(t);
        auto ok = new QPushButton("Validar y aplicar");
        l->addWidget(ok);
        connect(ok, &QPushButton::clicked, &d, [&] {
            attempt([&] {
                load(Json::parse(t->toPlainText().toStdString()), true, true);
                d.accept();
            });
        });
        d.exec();
    }
    Window() {
        resize(1440, 930);
        auto body = new QWidget;
        setCentralWidget(body);
        auto l = new QVBoxLayout(body);
        l->setSpacing(0);
        l->setContentsMargins(0, 0, 0, 0);
        auto top = new QToolBar;
        top->setMovable(false);
        l->addWidget(top);
        auto brand = new QLabel("   TRIFÁSICO    /    3.3    ");
        brand->setStyleSheet("font-weight:700; color:#94ebdc;font-size:15px");
        top->addWidget(brand);
        auto act = [&](S name, auto fn, S key = "") {
            auto a = top->addAction(name);
            if (!key.isEmpty()) {
                a->setShortcut(QKeySequence(key));
                a->setToolTip(name + "  " + key);
            }
            connect(a, &QAction::triggered, this, [this, fn] { attempt(fn); });
        };
        act(
            "Nueva",
            [this] {
                replace(Json::parse(
                    R"({"name":"Red radial","source":{"v_ll":12000},"buses":[{"id":0,"name":"Origen","v_ll":12000}]})"));
            },
            "Ctrl+N");
        act(
            "Abrir",
            [this] {
                auto f = QFileDialog::getOpenFileName(this, "Abrir red", {}, "Red (*.json)");
                if (!f.isEmpty())
                    replace(loadNetwork(std::filesystem::path(f.toStdWString())), f);
            },
            "Ctrl+O");
        act("Guardar", [this] { save(); }, "Ctrl+S");
        act("Exportar", [this] { output(); });
        top->addSeparator();
        act("Deshacer", [this] { history(true); }, "Ctrl+Z");
        act("Rehacer", [this] { history(false); }, "Ctrl+Y");
        act("Ordenar", [this] {
            auto a = n;
            a.erase("layout");
            load(a, true, true);
        });
        act("Ajustar", [this] { fitActive(); }, "Ctrl+0");
        act("Flujos", [this] { flows(); }, "Ctrl+L");
        act("Conexiones", [this] { connections(); }, "Ctrl+F");
        act("Barras", [this] { results(); });
        act("Red JSON", [this] { raw(); });
        act("Casos", [this] {
            QStringList all{"Parque industrial · 5 alimentadores", "Subestación MT / BT", "Desbalance · carga solo en C"};
            for (auto &e : exampleNetworks())
                all << str(e.first);
            auto a = QInputDialog::getItem(this, "Casos de estudio", "Escenario", all, 0, false);
            if (!a.isEmpty())
                replace(all.indexOf(a) > 2    ? exampleNetwork(all.indexOf(a) - 3)
                        : all.indexOf(a) == 2 ? phaseExample()
                        : all.indexOf(a) == 1 ? example()
                                              : editing::campus());
        });
        metrics->setMinimumHeight(40);
        metrics->setStyleSheet("background:#dff3ed;color:#14534b; font-weight:600;");
        metrics->setMinimumWidth(0);
        metrics->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        metrics->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        metrics->setTextFormat(Qt::PlainText);
        auto strip=new QWidget;
        strip->setStyleSheet("QWidget#statusStrip{background:#dff3ed;} QPushButton{font-size:12px;font-weight:600;padding:5px;}");
        strip->setObjectName("statusStrip");
        auto bar=new QHBoxLayout(strip);
        bar->setContentsMargins(6,2,10,2);
        bar->addWidget(metrics,1);
        bar->addWidget(worst);
        bar->addWidget(heaviest);
        bar->addWidget(neutralPeak);
        bar->addWidget(diagnose);
        l->addWidget(strip);
        connect(worst,&QPushButton::clicked,this,[this]{locate(index.lowest);});
        connect(heaviest,&QPushButton::clicked,this,[this]{locate(index.peak);});
        connect(neutralPeak,&QPushButton::clicked,this,[this]{locate(index.maxNeutral);});
        connect(diagnose,&QPushButton::clicked,this,[this]{openIssues();});
        auto issuesKey=new QShortcut(QKeySequence("Ctrl+K"),this);
        connect(issuesKey,&QShortcut::activated,this,[this]{openIssues();});
        auto splitPanel = new QSplitter;
        l->addWidget(splitPanel, 1);
        auto left = new QWidget;
        auto leftBox = new QVBoxLayout(left);
        left->setMinimumWidth(166);
        left->setMaximumWidth(260);
        leftBox->setContentsMargins(14, 18, 12, 16);
        auto heading = [](S t) {
            auto w = new QLabel(t);
            w->setStyleSheet("font-size:12px; font-weight:bold;color:#47657a;padding:5px 0");
            return w;
        };
        leftBox->addWidget(heading("INSERTAR"));
        QMap<S, S> keys = {
            {"segments", "L"}, {"transformers", "T"}, {"loads", "C"}, {"banks", "B"}, {"faults", "A"}};
        for (auto &c : groups)
            if (c != "buses") {
                auto w = new QListWidgetItem("  " + keys[str(c)] + "     " + label(c), palette);
                w->setToolTip("Arrastra a una barra o pulsa " + keys[str(c)]);
                w->setData(Qt::UserRole, QByteArray::fromStdString(c));
                w->setSizeHint({146, 31});
            }
        palette->setDragEnabled(true);
        palette->setFixedHeight(162);
        leftBox->addWidget(palette);
        auto button = [&](QBoxLayout *l, S name, auto fn) {
            auto w = new QPushButton(name);
            w->setMinimumHeight(32);
            l->addWidget(w);
            connect(w, &QPushButton::clicked, this, [this, fn] { attempt(fn); });
            return w;
        };
        button(leftBox, "Añadir por barra",
               [this] { create(palette->currentItem()->data(Qt::UserRole).toString().toStdString(), -1); });
        palette->setCurrentRow(0);
        connect(palette, &QListWidget::itemDoubleClicked, this,
                [this](auto *a) { create(a->data(Qt::UserRole).toString().toStdString(), -1); });
        auto rec = heading("RECIENTES   Alt+1–5");
        rec->setToolTip("Clic para repetir en la barra activa o arrastrar a otra. R repite el último.");
        leftBox->addWidget(rec);
        recent->setDragEnabled(true);
        recent->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        leftBox->addWidget(recent);
        if (!testing) {
            try {
                auto saved = Json::parse(preferences.value("recent/v1", "[]").toByteArray().toStdString());
                for (auto &entry : saved)
                    if (historyTools.size() < 5)
                        historyTools.push_back(editing::Template::decode(entry));
            } catch (const std::exception &) {
                historyTools.clear();
            }
        }
        renderRecent();
        connect(recent, &QListWidget::itemClicked, this, [this](QListWidgetItem *w) {
            int idx = recent->row(w);
            QTimer::singleShot(0, this, [this, idx] {
                attempt([&] { repeat(idx); });
                stack->currentWidget()->setFocus();
            });
        });
        leftBox->addWidget(heading("RESULTADOS"));
        auto mode = new QComboBox;
        mode->setObjectName("layer");
        mode->addItems({"Operación", "Tensión nominal", "Flujo P y Q", "Pérdidas"});
        leftBox->addWidget(mode);
        connect(mode, &QComboBox::currentIndexChanged, this, [this](int i) {
            layer = i;
            phaseBox->setEnabled(!layer);
            draw();
        });
        leftBox->addStretch();
        leftBox->addWidget(mini);
        splitPanel->addWidget(left);
        stack->addWidget(canvas);
        stack->addWidget(map);
        splitPanel->addWidget(stack);
        auto nav = new QWidget;
        auto row = new QHBoxLayout(nav);
        row->setContentsMargins(12, 5, 12, 5);
        row->setSpacing(8);
        viewMode->addItems({"Alimentadores", "Editor unifilar"});
        viewMode->setMinimumWidth(161);
        row->addWidget(viewMode);
        phaseBox->setObjectName("phaseMode");
        phaseBox->addItems({"Extremos · I máx / V mín","Fase A · IA / AN","Fase B · IB / BN","Fase C · IC / CN",
                            "Neutro · IN / VN","Par AB · IA / AB","Par BC · IB / BC","Par CA · IC / CA"});
        phaseBox->setToolTip("Operación · tensiones en pu, neutro referido a B0 en V. Sin neutro local se indica —. "
                             "Las capas de potencia y pérdidas muestran totales.");
        phaseBox->setMinimumWidth(188);
        row->addWidget(phaseBox);
        connect(phaseBox,&QComboBox::currentIndexChanged,this,[this] {
            refreshIndicators();
            stack->currentWidget()->setFocus();
        });
        filters->setMenu(menu);
        filters->setPopupMode(QToolButton::InstantPopup);
        filters->setStyleSheet(
            "QToolButton {color:#254665;background:#eff4f8;border-radius:5px;padding:8px;} "
            "QToolButton::menu-indicator{image:none;}");
        menu->setMaximumHeight(520);
        row->addWidget(filters);
        legendRow->setContentsMargins(0, 0, 0, 0);
        legendRow->setSpacing(4);
        legend->setMinimumWidth(0);
        legend->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        row->addWidget(legend, 1);
        auto zoom = [this](double amount) {
            if (networkView())
                map->zoom(amount);
            else {
                auto z = canvas->transform().m11();
                if (z * amount < 5 && z * amount > .00005)
                    canvas->scale(amount, amount);
            }
        };
        auto zoomButton = [&](S t, S tip, auto slot) {
            auto w = new QPushButton(t);
            w->setFixedWidth(t.size() > 1 ? 72 : 38);
            w->setToolTip(tip);
            row->addWidget(w);
            connect(w, &QPushButton::clicked, this, slot);
        };
        zoomButton("−", "Alejar", [zoom] { zoom(.8); });
        mapScale->setFixedWidth(54);
        mapScale->setAlignment(Qt::AlignCenter);
        row->addWidget(mapScale);
        zoomButton("+", "Acercar", [zoom] { zoom(1.25); });
        zoomButton("Ajustar", "Ajustar a la ventana  ·  Ctrl+0", [this] { fitActive(); });
        auto help = new QPushButton("Atajos   F1");
        row->addWidget(help);
        auto helpAction = new QAction(this);
        helpAction->setShortcut(Qt::Key_F1);
        addAction(helpAction);
        connect(helpAction, &QAction::triggered, this, [this] {
            QMessageBox::information(
                this, "Atajos de edición",
                "Selecciona un equipo en el esquema.\n\n"
                "Supr     Eliminar un equipo o tramo terminal\n"
                "Ctrl+D     Duplicar en el mismo origen\nCtrl+C / Ctrl+V     Copiar y pegar en otra barra\n"
                "R     Repetir el último en la barra activa\nAlt+1 a Alt+5     Usar una configuración "
                "reciente\n"
                "L / T / C / B / A     Línea, transformador, carga, banco o falla\n"
                "F2 o Intro     Editar propiedades\nEspacio     Conectar o desconectar\nF     Centrar el "
                "equipo\n"
                "Ctrl+K     Diagnóstico de toda la red\nCtrl+F     Buscar conexiones\nCtrl+L     Estudiar flujos\nCtrl+0     Ajustar vista\n"
                "Ctrl+Z / Ctrl+Y     Deshacer o rehacer\n\n"
                "En un enlace, la barra activa es la de destino. Al duplicarlo se crea una salida paralela "
                "desde la barra de origen, con barra final propia, sin copiar equipos aguas abajo.");
        });
        connect(help, &QPushButton::clicked, helpAction, &QAction::trigger);
        l->insertWidget(2, nav);
        map->updated = [this] {
            mapScale->setText(S::number(map->transform().m11() * 100, 'g', 3) + " %");
            mini->viewport()->update();
        };
        auto changeView = [this](int index) {
            stack->setCurrentWidget(index ? static_cast<QWidget *>(canvas) : static_cast<QWidget *>(map));
            filters->setVisible(!index);
            legend->setVisible(!index);
            mapScale->setVisible(!index);
            mini->setVisible(!index);
            if (!items.isEmpty() && !index && !map->nodes.contains(selected))
                applyFilter({});
            if (!items.empty()) {
                fitActive();
                refreshIndicators();
            }
            stack->currentWidget()->setFocus();
        };
        connect(viewMode, &QComboBox::currentIndexChanged, this, changeView);
        changeView(0);
        map->select = [this](S key) { choose(key); };
        map->edit = [this](S key) { edit(key); };
        map->add = [this](Key type, int b) { dispatch(type, b, {}); };
        for (auto *v : {static_cast<QGraphicsView *>(canvas), static_cast<QGraphicsView *>(map)}) {
            v->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(v, &QWidget::customContextMenuRequested, this, [this, v](QPoint pos) {
                S k = selected;
                if (v == canvas) {
                    if (auto p = canvas->at(pos))
                        k = p->key;
                } else if (auto p = map->at(pos))
                    k = p->key;
                contextMenuFor(k, v->viewport()->mapToGlobal(pos));
            });
        }
        auto right = new QWidget;
        auto rightBox = new QVBoxLayout(right);
        right->setMinimumWidth(230);
        right->setMaximumWidth(340);
        rightBox->setContentsMargins(16, 16, 16, 16);
        rightBox->addWidget(heading("BUSCAR EN LA RED"));
        search->setEditable(true);
        search->setInsertPolicy(QComboBox::NoInsert);
        search->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        search->completer()->setFilterMode(Qt::MatchContains);
        rightBox->addWidget(search);
        connect(search, &QComboBox::activated, this, [this](int i) {
            auto k = search->itemData(i).toString();
            locate(k);
        });
        search->view()->setMinimumWidth(375);
        search->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        button(rightBox, "Buscar conexiones   Ctrl+F", [this] { connections(); });
        rightBox->addSpacing(5);
        summary->setStyleSheet("color:#00796f;font-weight:600;");
        rightBox->addWidget(summary);
        title->setStyleSheet("font-size:21px;color:#143452;font-weight:bold;padding-bottom:8px");
        for (auto h : {summary, title, details}) {
            h->setWordWrap(true);
            h->setTextFormat(Qt::PlainText);
        }
        rightBox->addWidget(title);
        auto scroll = new QScrollArea;
        scroll->setWidgetResizable(true);
        scroll->setWidget(details);
        scroll->setMinimumHeight(130);
        details->setAlignment(Qt::AlignTop | Qt::AlignLeft);
        details->setMinimumWidth(158);
        rightBox->addWidget(scroll, 1);
        rightBox->addSpacing(10);
        button(rightBox, "Editar propiedades", [this] {
            edit(selected);
        })->setStyleSheet("background:#00796f;color:white;font-weight:600;");
        toggle = button(rightBox, "Desconectar", [this] {
            auto a = n;
            auto &d = *findItem(a, selected);
            d["enabled"] = !d.at("enabled").get<bool>();
            load(a);
        });
        duplicate = button(rightBox, "Duplicar     Ctrl+D", [this] { duplicateNow(); });
        analyze = button(rightBox, "Flujos y fasores", [this] { flows(); });
        derive = button(rightBox, "Derivar en línea", [this] { split(); });
        removeButton = button(rightBox, "Eliminar     Supr", [this] { remove(); });

        auto solve = new QLabel("✓   LCK y balance verificados\n      Límites en Diagnóstico");
        solve->setStyleSheet("color:#00796f;font-size:12px;");
        rightBox->addWidget(solve);
        splitPanel->addWidget(right);
        splitPanel->setStretchFactor(1, 1);
        splitPanel->setSizes({202, 944, 294});
        canvas->select = [this](S k) { choose(k); };
        canvas->edit = [this](S k) { edit(k); };
        canvas->add = [this](Key c, int b, QPointF p) { dispatch(c, b, p); };
        canvas->message = [this](S msg) { statusBar()->showMessage(msg, 3500); };
        canvas->warning = [this](S key, int bus) { return warning(key, bus); };
        canvas->attach = [this](S k, int b) { attach(k, b); };
        canvas->moved = [this](S k, QPointF p) {
            snapshot();
            n["layout"][k.toStdString()] = {p.x(), p.y()};
        };
        statusBar()->showMessage(
            "  Rueda para ampliar  ·  Arrastra el fondo para desplazarte  ·  Doble clic para editar  ·  "
            "Operación · fases en pu, neutro en V   ·   Ctrl+K Diagnóstico");
        load(editing::campus(), false);
    }
};
#include "editor_check.hpp"
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QWidget {font-family:'Segoe UI';font-size:14px;color:#173651;background:#fff;}
        QToolBar {background:#112e48;spacing:6px;padding:8px;border:none;}
        QToolBar QLabel,QToolBar QToolButton {background:transparent;color:#ffffff;padding:7px;}
        QToolBar QToolButton:hover {background:#28506c;border-radius:5px;}
        QMenu::item:selected {background:#d9f1ef;color:#143452;} QMenu::item {padding:7px 16px;} QLineEdit,QComboBox,QPushButton {border:1px solid #cad7e2;padding:6px;border-radius:5px;background:#fff;}
        QPushButton:hover {background:#e7f3fa;}
        QListWidget,QGraphicsView,QScrollArea{border:0;}
        QListWidget::item {border-bottom:1px solid #ebf0f5;padding-left:6px;}
        QListWidget::item:selected {background:#e4f2ff;color:#174a78;}
        QSplitter::handle {background:#e1e9f0;width:2px;}
        QStatusBar {border-top:1px solid #e1e9f0;padding:4px;}
        QStatusBar QLabel {font-size:12px;color:#4a677e;}
    )");
    try {
        Window w;
        if (app.arguments().contains("--check")) {
            return checkEditor(w, app);
        }
        w.showMaximized();
        QTimer::singleShot(0, w.canvas, [&] { w.fitActive(); });
        return app.exec();
    } catch (const std::exception &e) {
        if (app.arguments().contains("--check")) {
            qCritical("%s", e.what());
            QFile log("editor-error.txt");
            if (log.open(QIODevice::WriteOnly | QIODevice::Truncate))
                log.write(e.what());
        }
        if (!app.arguments().contains("--check"))
            QMessageBox::critical(nullptr, "Simulador", e.what());
        return 1;
    }
}
