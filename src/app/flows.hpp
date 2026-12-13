#pragma once
#include <optional>
#include "background.hpp"
#include "radial/io.hpp"
#include <QtWidgets/QtWidgets>
#include <numbers>

namespace study {
using namespace radial;
using Text = QString;
inline Text q(const std::string &s) { return Text::fromStdString(s); }
inline Text number(double v, int digits = 2) {
    if (std::abs(v) < 1e-10)
        v = 0;
    if (v != 0 && (std::abs(v) < std::pow(.1, digits) || std::abs(v) > 99999))
        return Text::number(v, 'g', 4);
    return Text::number(v, 'f', digits);
}
inline Text angle(Complex v) {
    return std::abs(v) < 1e-8 ? Text("—") : number(std::arg(v) * 180 / std::numbers::pi, 2) + "°";
}
inline Text pf(Complex v) {
    double x = powerFactor(v);
    return std::isfinite(x) ? number(x, 4) : Text("—");
}
inline Text polar(Complex z, Text u) { return number(std::abs(z)) + " " + u + "  ∠ " + angle(z); }
const QColor ink("#133750"), sea("#008478"), orange("#b5570c"), cobalt("#215fc0"), soft("#526979");
struct Arrow {
    Text name;
    Complex z;
    QColor color;
};
class Plot : public QWidget {
  public:
    Text title, xUnit, yUnit;
    std::vector<Arrow> arrows;
    bool phasors = false;
    Plot() {
        setMinimumSize(342, 250);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        auto write = [&](QRectF r, Text s, QColor c, int size, int flags = Qt::AlignLeft | Qt::AlignVCenter,
                         bool bold = false) {
            QFont font("Segoe UI");
            font.setPixelSize(size);
            font.setBold(bold);
            p.setFont(font);
            p.setPen(c);
            p.drawText(r, flags, s);
        };
        write({16, 5, width() - 32., 26}, title, ink, 16, Qt::AlignLeft | Qt::AlignVCenter, true);
        int rowH = 19;
        QRectF bounds(65, 49, width() - 104., height() - 85. - rowH * arrows.size());
        if (arrows.empty() || bounds.height() < 30)
            return;
        double xmin = 0, xmax = 0, ymin = 0, ymax = 0;
        for (auto &a : arrows) {
            xmin = std::min(xmin, a.z.real());
            xmax = std::max(xmax, a.z.real());
            ymin = std::min(ymin, a.z.imag());
            ymax = std::max(ymax, a.z.imag());
        }
        double extent = std::max(xmax - xmin, ymax - ymin);
        if (extent < 1e-10) {
            xmax = 1;
            ymax = 1;
            extent = 1;
        }
        double margin = extent * .08;
        if (phasors) {
            double r = std::max({xmax, -xmin, ymax, -ymin});
            xmin = ymin = -r;
            xmax = ymax = r;
        }
        double scale = std::min(bounds.width() / (xmax - xmin + margin * 2),
                                bounds.height() / (ymax - ymin + margin * 2));
        QPointF center = bounds.center() + QPointF(-(xmin + xmax) * scale * .5, (ymin + ymax) * scale * .5);
        auto point = [&](Complex z) { return center + QPointF(z.real() * scale, -z.imag() * scale); };
        p.fillRect(bounds, QColor("#f7fafc"));
        double raw = std::max(44., bounds.width() / 8) / scale;
        double base = std::pow(10., std::floor(std::log10(raw)));
        double step = base * (raw / base <= 1 ? 1 : raw / base <= 2 ? 2 : raw / base <= 5 ? 5 : 10);
        const int precision = std::clamp(int(-std::floor(std::log10(step))), 0, 6);
        for (int j = -32; j <= 32; ++j) {
            double x = point(j * step).x(), y = point(Complex(0, j * step)).y();
            auto pen = QPen(j ? QColor("#dae5ef") : QColor("#839baa"), j ? 1 : 1.45);
            Text tick = number(j * step, precision);
            if (x >= bounds.left() && x <= bounds.right()) {
                p.setPen(pen);
                p.drawLine(QPointF(x, bounds.top()), QPointF(x, bounds.bottom()));
                write({x - 36, bounds.bottom() + 2, 72, 19}, tick, soft, 11, Qt::AlignCenter);
            }
            if (y >= bounds.top() && y <= bounds.bottom()) {
                p.setPen(pen);
                p.drawLine(QPointF(bounds.left(), y), QPointF(bounds.right(), y));
                write({0, y - 10, 58, 20}, tick, soft, 11, Qt::AlignRight | Qt::AlignVCenter);
            }
        }
        write({6, 28, 138, 19}, yUnit, soft, 12);
        write({width() - 147., 28, 135, 19}, xUnit, soft, 12, Qt::AlignRight | Qt::AlignVCenter);
        int i = 0;
        for (auto &a : arrows) {
            auto end = point(a.z);
            if (!phasors) {
                p.setPen(QPen(a.color, 1.2, Qt::DashLine));
                p.drawLine(end, QPointF(end.x(), center.y()));
                p.drawLine(end, QPointF(center.x(), end.y()));
            }
            auto mag = QLineF(center, end).length();
            if (mag > 1) {
                auto d = (end - center) / mag;
                auto v = QPointF(-d.y(), d.x());
                bool outline = !phasors && arrows.size() > 1 && i == 0;
                p.setPen(QPen(a.color, outline ? 5 : 2.4, Qt::SolidLine, Qt::RoundCap));
                p.drawLine(center, end);
                double l = std::min(mag * .45, outline ? 15. : 10.);
                p.setBrush(a.color);
                p.setPen(Qt::NoPen);
                p.drawPolygon(QPolygonF{end, end - d * l + v * (l * .52), end - d * l - v * (l * .52)});
            }
            double y = height() - rowH * (arrows.size() - i) - 7.;
            write({16, y, 115, 19}, a.name, a.color, 13, Qt::AlignLeft | Qt::AlignVCenter, true);
            Text value =
                phasors ? polar(a.z, xUnit.contains("(V)") ? "V" : "A")
                        : number(a.z.real(), 3) + "  /  " + number(a.z.imag(), 3) + "    ∠ " + angle(a.z);
            write({110, y, width() - 122., 19}, value, ink, 13, Qt::AlignRight | Qt::AlignVCenter);
            ++i;
        }
        p.setBrush(ink);
        p.setPen(Qt::NoPen);
        p.drawEllipse(center, 3., 3.);
    }
};
class FlowDialog : public QDialog {
    const Solution &base;
    std::optional<Solution> preview;
    std::string chosen;
    QLabel *summary = new QLabel, *caption = new QLabel;
    QComboBox *line = new QComboBox, *phase = new QComboBox, *mode = new QComboBox;
    QSpinBox *demand = new QSpinBox;
    QPushButton *csv = new QPushButton("Exportar CSV");
    QTableWidget *table = new QTableWidget;
    Plot *first = new Plot, *second = new Plot;
    const Solution &active() const { return preview ? *preview : base; }
    const Transfer &sample() const {
        const auto &f = active().lineFlows.at(chosen);
        return phase->currentIndex() ? f.conductors.at(phase->currentData().toString().toStdString())
                                     : f.total;
    }
    void refresh() {
        auto &s = active();
        auto &f = s.lineFlows.at(chosen);
        auto &v = sample();
        Text prefix = "B" + Text::number(f.from) + "  →  B" + Text::number(f.to);
        summary->setText("    " + prefix + "      •      Envío  " + number(std::abs(v.sending) / 1e3, 3) +
                         " kVA      •      Recepción  " + number(std::abs(v.receiving) / 1e3, 3) +
                         " kVA      •      FP envío  " + pf(v.sending) + "      •      " +
                         Text::number(s.iterations) + " iter.");
        int tab = mode->currentIndex();
        first->phasors = second->phasors = tab != 0;
        first->arrows.clear();
        second->arrows.clear();
        if (!tab) {
            first->title = "Potencia compleja";
            first->xUnit = "P  (kW)";
            first->yUnit = "Q  (kvar)";
            first->arrows = {{"Envío", v.sending / 1e3, cobalt}, {"Recepción", v.receiving / 1e3, sea}};
            second->title = "Diferencia de potencia";
            second->xUnit = "ΔP  (W)";
            second->yUnit = "ΔQ  (var)";
            second->arrows = {{"Línea", v.loss, orange}};
            caption->setText("   S envío = S recepción + ΔS     ·     P / Q y ángulo de S     ·     ΔS se "
                             "muestra con escala propia     ·     Referencia al neutro de origen.");
        } else {
            int b = tab == 1 ? f.from : f.to;
            first->title = "Tensión en B" + Text::number(b);
            second->title = "Corriente de la línea";
            first->xUnit = "Re (V)";
            first->yUnit = "Im (V)";
            second->xUnit = "Re (A)";
            second->yUnit = "Im (A)";
            for (auto &[k, t] : f.conductors) {
                if (phase->currentIndex() && k != phase->currentData().toString().toStdString())
                    continue;
                auto col = k == "a" ? cobalt : k == "b" ? sea : k == "c" ? orange : soft;
                auto name = k == "n" ? Text("Neutro") : "Fase " + q(k).toUpper();
                first->arrows.push_back({name, s.voltages.at(std::to_string(b) + ":" + k), col});
                second->arrows.push_back({name, s.branchCurrents.at("line:" + chosen + ":" + k), col});
            }
            caption->setText(
                "   Fasores RMS referidos al neutro de origen     ·     I positiva de origen a destino     · "
                "    S por conductor = V · conj(I)     ·     Ángulo indefinido si la magnitud es cero.");
        }
        first->update();
        second->update();
    }
    void choose(int index) {
        if (index < 0)
            return;
        chosen = line->itemData(index).toString().toStdString();
        QSignalBlocker lock(phase);
        auto old = phase->currentData();
        phase->clear();
        phase->addItem("Total de línea", "");
        for (auto &[k, t] : active().lineFlows.at(chosen).conductors)
            phase->addItem(k == "n" ? "Neutro" : "Fase " + q(k).toUpper(), q(k));
        phase->setCurrentIndex(std::max(0, phase->findData(old)));
        QSignalBlocker block(table);
        for (int i = 0; i < table->rowCount(); ++i)
            if (table->item(i, 0)->text() == q(chosen)) {
                table->selectRow(i);
                break;
            }
        refresh();
    }
    void populate() {
        QSignalBlocker block(table);
        auto &s = active();
        table->setSortingEnabled(false);
        table->setRowCount(int(s.lineFlows.size()));
        int i = 0;
        for (auto &[name, link] : s.lineFlows) {
            auto &t = link.total;
            table->setItem(i, 0, new QTableWidgetItem(q(name)));
            table->setItem(
                i, 1, new QTableWidgetItem("B" + Text::number(link.from) + " → B" + Text::number(link.to)));
            int j = 2;
            for (auto val :
                 {t.sending.real() / 1000, t.sending.imag() / 1000, t.receiving.real() / 1000,
                  t.receiving.imag() / 1000, t.loss.real(), t.loss.imag(), powerFactor(t.receiving)}) {
                auto cell = new QTableWidgetItem();
                if (std::isfinite(val))
                    cell->setData(Qt::DisplayRole, std::round(val * 1e4) / 1e4);
                else
                    cell->setText("—");
                cell->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
                table->setItem(i, j++, cell);
            }
            ++i;
        }
        table->setSortingEnabled(true);
        choose(line->currentIndex());
    }
    void save() {
        auto path = QFileDialog::getSaveFileName(this, "Exportar flujos", "Flujos.csv", "CSV (*.csv)");
        if (path.isEmpty())
            return;
        QSaveFile out(path);
        if (!out.open(QIODevice::WriteOnly)) {
            QMessageBox::warning(this, "Exportar", out.errorString());
            return;
        }
        QTextStream stream(&out);
        stream.setRealNumberPrecision(14);
        stream << "linea,desde,hasta,demanda_pct,conductor,P_env_W,Q_env_var,P_rec_W,Q_rec_var,dP_W,dQ_var\n";
        for (auto &[name, f] : active().lineFlows) {
            auto emitRow = [&](Text c, const Transfer &t) {
                auto tag = q(name);
                if (!tag.isEmpty() && Text("=+-@").contains(tag.front()))
                    tag.prepend("'");
                stream << '"' << tag.replace("\"", "\"\"") << "\"," << f.from << ',' << f.to << ','
                       << demand->value() << ',' << c << ',' << t.sending.real() << ',' << t.sending.imag()
                       << ',' << t.receiving.real() << ',' << t.receiving.imag() << ',' << t.loss.real()
                       << ',' << t.loss.imag() << '\n';
            };
            emitRow("total", f.total);
            for (auto &[k, t] : f.conductors)
                emitRow(q(k), t);
        }
        stream.flush();
        if (!out.commit())
            QMessageBox::warning(this, "Exportar", out.errorString());
    }
    void simulate(int x) {
        try {
            if (x == 100)
                preview.reset();
            else {
                auto n = base.topology.network;
                n["demand_multiplier"] = n["demand_multiplier"].get<double>() * x / 100.;
                preview = background::calculate(this,[net=std::move(n)] { return solveNetwork(net); });
            }
            populate();
        } catch (const std::exception &e) {
            preview.reset();
            QSignalBlocker block(demand);
            demand->setValue(100);
            populate();
            QMessageBox::warning(this, "Se restauró el caso original", Text::fromUtf8(e.what()));
        }
    }

  public:
    FlowDialog(QWidget *owner, const Solution &s, const std::string &key, QString selectedPhase={}) : QDialog(owner), base(s) {
        setWindowTitle("Flujos de potencia  /  Estudio de líneas");
        resize(1150, 775);
        auto root = new QVBoxLayout(this);
        root->setContentsMargins(14, 12, 14, 14);
        root->setSpacing(8);
        auto top = new QHBoxLayout;
        root->addLayout(top);
        std::map<int, Text> labels;
        for (auto &b : s.topology.network.at("buses"))
            labels[b["id"]] = "B" + Text::number(b["id"].get<int>()) + " " + q(b.at("name"));
        for (auto &[k, f] : s.lineFlows)
            line->addItem(q(k) + "  ·  " + labels[f.from] + " → " + labels[f.to], q(k));
        line->view()->setMinimumWidth(420);
        line->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        line->setMinimumContentsLength(18);
        line->setCurrentIndex(std::max(0, line->findData(q(key))));
        mode->addItems({"Potencia P–Q", "Fasores de envío", "Fasores de recepción"});
        demand->setRange(0, 250);
        demand->setValue(100);
        demand->setSingleStep(10);
        demand->setSuffix(" %");
        demand->setKeyboardTracking(false);
        top->addWidget(new QLabel("Línea"));
        top->addWidget(line, 2);
        top->addWidget(phase, 1);
        top->addWidget(mode, 2);
        top->addSpacing(10);
        top->addWidget(new QLabel("Demanda de prueba"));
        top->addWidget(demand);
        auto reset = new QPushButton("Restablecer");
        top->addWidget(reset);
        top->addWidget(csv);
        summary->setStyleSheet("background:#12344f;color:white;font-weight:600;border-radius:5px;");
        summary->setMinimumHeight(40);
        root->addWidget(summary);
        auto row = new QHBoxLayout;
        row->addWidget(first, 6);
        row->addWidget(second, 5);
        root->addLayout(row, 5);
        caption->setStyleSheet("color:#3d5c6e;background:#e9f3f6;padding:7px;font-size:13px;");
        caption->setWordWrap(true);
        root->addWidget(caption);
        auto title = new QLabel("Totales por línea     /     Selecciona una fila para ver sus diagramas. La "
                                "demanda de prueba solo afecta esta ventana.");
        title->setWordWrap(true);
        title->setStyleSheet("color:#345267;font-size:13px;font-weight:600;");
        root->addWidget(title);
        table->setColumnCount(9);
        table->setHorizontalHeaderLabels({"Línea", "Tramo", "P env. (kW)", "Q env. (kvar)", "P rec. (kW)",
                                          "Q rec. (kvar)", "ΔP (W)", "ΔQ (var)", "FP rec."});
        table->verticalHeader()->hide();
        table->setEditTriggers(QAbstractItemView::NoEditTriggers);
        table->setSelectionBehavior(QAbstractItemView::SelectRows);
        table->setSelectionMode(QAbstractItemView::SingleSelection);
        table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        table->horizontalHeader()->setMinimumSectionSize(91);
        table->setMinimumHeight(110);
        table->setAlternatingRowColors(true);
        table->setStyleSheet("QTableWidget{gridline-color:#dbe5ed;border:0;font-size:13px;selection-"
                             "background-color:#d2f3ea;selection-color:#125c54;} "
                             "QHeaderView::section{background:#edf2f7;border:none;padding:7px;font-size:12px;"
                             "font-weight:600;}");
        root->addWidget(table, 2);
        table->horizontalHeader()->setSortIndicator(0, Qt::AscendingOrder);
        connect(line, &QComboBox::currentIndexChanged, this, &FlowDialog::choose);
        connect(table, &QTableWidget::currentCellChanged, this, [this](int i) {
            if (i >= 0)
                line->setCurrentIndex(line->findData(table->item(i, 0)->text()));
        });
        connect(mode, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        connect(phase, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        connect(demand, &QSpinBox::valueChanged, this, &FlowDialog::simulate);
        connect(reset, &QPushButton::clicked, this, [this] { demand->setValue(100); });
        connect(csv, &QPushButton::clicked, this, &FlowDialog::save);
        populate();
        if (!selectedPhase.isEmpty()) phase->setCurrentIndex(std::max(0,phase->findData(selectedPhase)));
    }
    bool check() {
        show();
        QApplication::processEvents();
        if (!grab().save("flujos.png"))
            return false;
        auto prior = sample().sending;
        demand->setValue(75);
        if (std::abs(sample().sending - prior) < .01)
            return false;
        demand->setValue(100);
        if (sample().sending != prior)
            return false;
        mode->setCurrentIndex(1);
        QApplication::processEvents();
        if (!grab().save("fasores.png") || first->arrows.size() != 4)
            return false;
        phase->setCurrentIndex(1);
        mode->setCurrentIndex(2);
        if (first->arrows.size() != 1 || second->arrows.size() != 1)
            return false;
        table->sortItems(6, Qt::DescendingOrder);
        table->setCurrentCell(0, 0);
        return chosen == table->item(0, 0)->text().toStdString();
    }
};
} // namespace study
