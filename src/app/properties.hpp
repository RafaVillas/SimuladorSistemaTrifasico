#pragma once
#include "editor_common.hpp"
struct Form : QDialog {
    QFormLayout *form = new QFormLayout;
    QMap<S, QWidget *> fields;
    Form(QWidget *owner, S title) : QDialog(owner) {
        setWindowTitle(title);
        resize(510, 610);
        auto l = new QVBoxLayout(this);
        auto a = new QScrollArea;
        auto w = new QWidget;
        w->setLayout(form);
        a->setWidget(w);
        a->setWidgetResizable(true);
        l->addWidget(a);
        auto bb = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
        bb->button(QDialogButtonBox::Save)->setText("Aplicar y calcular");
        bb->button(QDialogButtonBox::Cancel)->setText("Cancelar");
        l->addWidget(bb);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    }
    void hint(S s) {
        auto h = new QLabel(s);
        h->setWordWrap(true);
        h->setStyleSheet("color:#16655e;font-weight:600;padding:6px");
        form->addRow(h);
    }
    QLineEdit *field(S k, S name, S value) {
        auto w = new QLineEdit(value);
        form->addRow(name, w);
        fields[k] = w;
        return w;
    }
    void num(S k, S name, double x) { field(k, name, S::number(x, 'g', 14)); }
    QComboBox *combo(S k, S name, QStringList list, S active) {
        auto w = new QComboBox;
        if (k == "kind" || k == "connection" || k == "neutral" || k == "neutral_mode") {
            for (auto value : list)
                w->addItem(connectionName(value), value);
            w->setCurrentIndex(std::max(0, w->findData(active)));
        } else {
            w->addItems(list);
            w->setCurrentText(active);
        }
        form->addRow(name, w);
        fields[k] = w;
        return w;
    }
    S get(S k) {
        if (auto w = qobject_cast<QComboBox *>(fields.value(k)))
            return w->currentData().isValid() ? w->currentData().toString() : w->currentText();
        return static_cast<QLineEdit *>(fields[k])->text().trimmed();
    }
    double value(S k) {
        bool ok = false;
        double x = get(k).replace(',', '.').toDouble(&ok);
        if (!ok || !std::isfinite(x))
            throw NetworkError("Número inválido en " + k.toStdString());
        return x;
    }
    void visible(S k, bool b) { form->setRowVisible(fields[k], b); }
};
static bool settings(QWidget *owner, Json &n, Key c, Json &o, bool fresh) {
    Form f(owner, (fresh ? "Añadir " : "Editar ") + label(c));
    bool link = edge(c), bus = c == "buses";
    int b = bus ? o["id"].get<int>() : o[link ? "from_bus" : "bus"].get<int>();
    auto numeric = [&](Key k, S name, double fallback = 0) { f.num(str(k), name, o.value(k, fallback)); };
    f.hint(bus ? id(b) : txt(o, "id"));
    f.field("name", "Nombre", txt(o, "name"));
    if (!bus) {
        QStringList values;
        S current, target;
        const double initialLevel = volts(n, b);
        for (auto &a : n["buses"]) {
            if (a["id"] == b)
                current = busText(a);
            if (!fresh && a["v_ll"] != initialLevel && (!link || a["id"] != o["to_bus"]))
                continue;
            if (link && a["id"] == o["to_bus"])
                target = busText(a);
            else
                values << busText(a);
        }
        auto box = f.combo("bus", link ? "Origen" : "Barra de conexión", values, current);
        box->setEditable(true);
        box->setInsertPolicy(QComboBox::NoInsert);
        box->setMinimumWidth(255);
        box->view()->setMinimumWidth(360);
        box->completer()->setFilterMode(Qt::MatchContains);
        box->completer()->setCaseSensitivity(Qt::CaseInsensitive);
        box->lineEdit()->setPlaceholderText("N.º, B10 o nombre de barra");
        if (link) {
            if (fresh)
                f.num("to", "Nueva barra N.º", o["to_bus"]);
            else
                f.hint("Destino  ·  " + target);
        } else
            f.combo("state", "Estado", {"Conectado", "Desconectado"},
                    o.value("enabled", true) ? "Conectado" : "Desconectado");
    }
    if (bus) {
        numeric("v_ll", "Nivel nominal LL (V)");
        if (!b) {
            auto &src = n["source"];
            f.num("source", "Fuente LL (V)", src["v_ll"]);
            auto preset = f.combo("preset", "Niveles sugeridos",
                                  {"Manual", "380", "400", "12000", "13200", "23000"}, "Manual");
            QObject::connect(preset, &QComboBox::activated, &f, [&f](int i) {
                if (i)
                    for (auto k : {"source", "v_ll"})
                        static_cast<QLineEdit *>(f.fields[k])->setText(f.get("preset"));
            });
            f.hint(
                "Si cambias el nivel de una red existente, ajusta las barras del mismo nivel en Red JSON.");
            f.num("hz", "Frecuencia (Hz)", src["frequency_hz"]);
            f.combo("seq", "Secuencia", {"abc", "acb"}, txt(src, "sequence"));
            f.hint("Para una fuente desbalanceada, edita cada fasor en Red JSON.");
            for (auto p : {"a", "b", "c"}) {
                auto z = pairComplex(src["z"][p]);
                f.num(S("r") + p, S("R fuente ") + p + " (Ω)", z.real());
                f.num(S("x") + p, S("X fuente ") + p + " (Ω)", z.imag());
            }
        }
    } else if (c == "segments") {
        numeric("length_km", "Longitud (km)");
        f.hint("Corrientes admisibles opcionales en A. Deja en blanco si no tienes el dato.");
        for (auto p : {"a","b","c","n"}) {
            S value;
            if (o.contains("ampacity_a") && o.at("ampacity_a").contains(p))
                value=S::number(o.at("ampacity_a").at(p).get<double>(),'g',14);
            f.field("limit"+S(p),"Límite "+S(p).toUpper()+" (A)",value);
        }
        f.combo("unit", "Unidad", {"ohm/km", "ohm"}, txt(o, "impedance_unit"));
        f.combo("neutral_mode", "Neutro", {"finite", "open", "ideal"}, txt(o, "neutral_mode"));
        for (auto p : {"a", "b", "c", "n"}) {
            auto z = pairComplex(S(p) == "n" ? o["neutral_z"] : o["z"][p]);
            f.num(S("r") + p, S("R · ") + p, z.real());
            f.num(S("x") + p, S("X · ") + p, z.imag());
        }
    } else if (c == "transformers") {
        f.combo("group", "Conexión", {"Dyn11", "Dyn1", "YNyn0"}, txt(o, "group"));
        if (fresh)
            f.num("lv", "Secundario LL (V)", 400);
        numeric("kva", "Potencia (kVA)");
        numeric("tap_pct", "Tap primario (%)");
        numeric("ground_ohm", "Tierra BT (Ω)");
        f.hint("Ensayo de cortocircuito a corriente nominal");
        numeric("uk_pct", "Tensión uk (%)");
        numeric("pcu_w", "Pérdidas Pcc (W)");
        f.hint("Ensayo en vacío a tensión nominal");
        numeric("i0_pct", "Corriente I₀ (%)");
        numeric("p0_w", "Pérdidas P₀ (W)");
        f.hint("Para el modelo ideal, deja en cero los cuatro valores de ensayo.");
    } else if (c == "loads") {
        auto m = f.combo("model", "Modelo", {"CP", "I", "ZIP", "Z", "PQ"}, txt(o, "model"));
        f.hint("CP = potencia constante · I = corriente de magnitud constante · PQ = potencia nominal "
               "equivalente a Z (legado).");
        auto k = f.combo("kind", "Conexión", {"Y", "D", "LN", "LL"}, txt(o, "kind"));
        auto phases = f.combo("phases", "Fase o par", {}, {});
        auto original = txt(o, "phases");
        f.combo("neutral", "Neutro", {"bus", "floating"}, txt(o, "neutral"));
        numeric("multiplier", "Factor de demanda", 1);
        f.combo("base", "Tensión nominal", {"Local", "Manual"}, fresh ? "Local" : "Manual");
        numeric("v_nom", "V por rama", editing::nominalVoltage(volts(n, b), o["kind"]));
        f.combo("entry", "Datos de potencia", {"Por rama", "Total equilibrado"}, "Por rama");
        auto keys = branchKeys(o);
        for (int i = 0; i < 3; ++i) {
            auto key = keys[i % keys.size()];
            auto j = S::number(i);
            auto z = o["z"].contains(key) ? pairComplex(o["z"][key]) : Complex(12, 8);
            auto pq = o["pq"].contains(key) ? pairComplex(o["pq"][key]) : Complex(2000, 500);
            f.num("r" + j, "R" + j + " (Ω)", z.real());
            f.num("x" + j, "X" + j + " (Ω)", z.imag());
            f.num("p" + j, "P" + j + " (kW)", pq.real() / 1000);
            f.num("q" + j, "Q" + j + " (kvar)", pq.imag() / 1000);
            f.num("a" + j, "Factor " + j,
                  o.contains("branch_multipliers") ? o.at("branch_multipliers").value(key, 1.) : 1.);
        }
        for (auto k : {"zip_p", "zip_q"})
            for (int i = 0; i < 3; ++i) {
                auto value = o.contains(k) ? o.at(k)[i].get<double>() : (i == 2 ? .5 : .25);
                f.num(str(k) + S::number(i),
                      S("Peso ") + (S(k) == "zip_p" ? "P" : "Q") + " · " + QStringList{"Z", "I", "P"}[i],
                      value);
            }
        auto update = [&] {
            bool z = f.get("model") == "Z", many = f.get("kind") == "Y" || f.get("kind") == "D";
            bool total = f.get("entry") == "Total equilibrado" && !z && many;
            f.visible("phases", !many);
            f.visible("neutral", f.get("kind") == "Y");
            f.visible("entry", many && !z);
            f.visible("v_nom", !z && f.get("base") == "Manual");
            f.visible("base", !z);
            QStringList list = f.get("kind") == "LN" ? QStringList{"a", "b", "c"}
                                                     : QStringList{"ab", "bc", "ca", "ba", "cb", "ac"};
            if (phases->count() != list.size()) {
                phases->clear();
                phases->addItems(list);
                phases->setCurrentText(original);
            }
            for (int i = 0; i < 3; ++i) {
                S j = S::number(i);
                for (auto h : {"p", "q", "r", "x", "a"}) {
                    S key = S(h) + j;
                    bool factor = S(h) == "a";
                    f.visible(key, (i == 0 || many) && (!total || i == 0) &&
                                       (factor ? !total : z == (S(h) == "r" || S(h) == "x")));
                    S phase = total                  ? "total"
                              : !many                ? "rama"
                              : f.get("kind") == "Y" ? QStringList{"A", "B", "C"}[i]
                                                     : QStringList{"AB", "BC", "CA"}[i];
                    auto l = qobject_cast<QLabel *>(f.form->labelForField(f.fields[key]));
                    l->setText((factor ? "Factor" : S(h).toUpper()) + " · " + phase +
                               (factor        ? ""
                                : z           ? " (Ω)"
                                : S(h) == "p" ? " (kW)"
                                              : " (kvar)"));
                }
                for (auto tag : {"zip_p", "zip_q"})
                    f.visible(S(tag) + j, f.get("model") == "ZIP");
            }
        };
        update();
        for (auto w : {m, k, qobject_cast<QComboBox *>(f.fields["base"]),
                       qobject_cast<QComboBox *>(f.fields["entry"])})
            QObject::connect(w, &QComboBox::currentTextChanged, &f, [&, update] { update(); });
        if (f.exec() != QDialog::Accepted)
            return false;
    } else if (c == "banks") {
        f.combo("mode", "Unidad", {"uf", "kvar"}, txt(o, "mode"));
        numeric("value", "µF por rama o kvar totales");
        f.combo("connection", "Conexión", {"Y", "D"}, txt(o, "connection"));
        f.combo("neutral", "Neutro", {"bus", "floating"}, txt(o, "neutral"));
        numeric("v_nom_ll", "Tensión nominal LL (V)");
    } else {
        f.combo("kind", "Tipo", {"LG", "LL", "LLG", "3LG"}, txt(o, "kind"));
        f.combo("phases", "Fases", {"a", "b", "c", "ab", "bc", "ca", "ac", "ba", "cb", "abc"},
                txt(o, "phases"));
        auto z = pairComplex(o["z"]);
        f.num("r", "R (Ω)", z.real());
        f.num("x", "X (Ω)", z.imag());
    }
    if (c != "loads" && f.exec() != QDialog::Accepted)
        return false;
    o["name"] = f.get("name").toStdString();
    auto number = [&](S k) {
        bool ok = false;
        auto entered = f.get(k).trimmed();
        if (k == "bus") {
            for (auto &item : n["buses"])
                if (busText(item) == entered)
                    return item["id"].get<int>();
            if (entered.startsWith("B", Qt::CaseInsensitive))
                entered = entered.mid(1);
        }
        int v = entered.toInt(&ok);
        if (!ok || v < 0)
            throw NetworkError("Número de barra inválido.");
        return v;
    };
    if (!bus) {
        int oldBus = b;
        b = number("bus");
        volts(n, b);
        if (!fresh && volts(n, b) != volts(n, oldBus))
            throw NetworkError(
                "Para cambiar el equipo de nivel de tensión, revisa primero su placa en Red JSON.");
        o[link ? "from_bus" : "bus"] = b;
        if (c == "banks" && fresh && b != oldBus && f.value("v_nom_ll") == volts(n, oldBus))
            static_cast<QLineEdit *>(f.fields["v_nom_ll"])->setText(S::number(volts(n, b)));
        if (!link)
            o["enabled"] = f.get("state") == "Conectado";
        if (link && fresh) {
            int dest = number("to");
            o["to_bus"] = dest;
            n["buses"].push_back({{"id", dest},
                                  {"name", "Barra " + std::to_string(dest)},
                                  {"v_ll", c == "segments" ? volts(n, b) : f.value("lv")}});
        }
    }
    for (auto key : {"group", "neutral_mode", "kind", "phases", "neutral", "model", "mode", "connection"})
        if (f.fields.contains(key))
            o[key] = f.get(key).toStdString();
    for (auto key : {"length_km", "kva", "tap_pct", "ground_ohm", "uk_pct", "pcu_w", "i0_pct", "p0_w",
                     "multiplier", "value", "v_nom_ll", "v_ll"})
        if (f.fields.contains(key))
            o[key] = f.value(key);
    auto impedance = [&](S p) { return Json::array({f.value("r" + p), f.value("x" + p)}); };
    if (bus && !b) {
        auto &src = n["source"];
        src["v_ll"] = f.value("source");
        src["sequence"] = f.get("seq").toStdString();
        src["frequency_hz"] = f.value("hz");
        for (auto p : {"a", "b", "c"})
            src["z"][p] = impedance(p);
    } else if (c == "segments") {
        o.erase("ampacity_a");
        for (auto p : {"a","b","c","n"})
            if (!f.get("limit"+S(p)).isEmpty()) o["ampacity_a"][p]=f.value("limit"+S(p));
        o["impedance_unit"] = f.get("unit").toStdString();
        for (auto p : {"a", "b", "c"})
            o["z"][p] = impedance(p);
        o["neutral_z"] = impedance("n");
    } else if (c == "faults")
        o["z"] = impedance("");
    else if (c == "loads") {
        auto keys = branchKeys(o);
        bool total = keys.size() == 3 && f.get("entry") == "Total equilibrado" && o["model"] != "Z";
        o["v_nom"] = f.get("base") == "Local" || o["model"] == "Z"
                         ? editing::nominalVoltage(volts(n, b), o["kind"])
                         : f.value("v_nom");
        for (int i = 0; i < (int)keys.size(); i++) {
            S j = S::number(total ? 0 : i);
            auto k = keys[i];
            o["branch_multipliers"][k] = total ? 1. : f.value("a" + j);
            if (o["model"] == "Z")
                o["z"][k] = impedance(j);
            else {
                double scale = 1000. / (total ? 3. : 1.);
                o["pq"][k] = {scale * f.value("p" + j), scale * f.value("q" + j)};
            }
        }
        if (o["model"] == "ZIP")
            for (auto k : {"zip_p", "zip_q"})
                o[k] = {f.value(S(k) + "0"), f.value(S(k) + "1"), f.value(S(k) + "2")};
    }
    return true;
}
