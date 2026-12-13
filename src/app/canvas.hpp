#pragma once
#include "editor_common.hpp"
struct Palette : QListWidget {
    void startDrag(Qt::DropActions) override {
        auto drag = new QDrag(this);
        auto mime = new QMimeData;
        mime->setData("application/x-grid-component", currentItem()->data(Qt::UserRole).toByteArray());
        drag->setMimeData(mime);
        drag->exec(Qt::CopyAction);
    }
};
static QColor navy("#143452"), teal("#00796f"), blue("#245fa5"), amber("#b86113"), red("#b8353f");
struct Symbol : QGraphicsItem {
    int direction = 0;
    bool alert=false;
    bool outgoing = false, bounded = false;
    Symbol *left = nullptr, *right = nullptr;
    double track = 0;
    QRectF corridor;
    QPointF limit(QPointF p) const {
        double a = corridor.left(), b = corridor.right();
        if (left)
            a = std::max(a, left->x() + left->boundingRect().right() - boundingRect().left() + 16);
        if (right)
            b = std::min(b, right->x() + right->boundingRect().left() - boundingRect().right() - 16);
        auto snap = [](double v) { return std::round(v / 4.) * 4.; };
        return {std::clamp(snap(p.x()), a, b), std::clamp(snap(p.y()), corridor.top(), corridor.bottom())};
    }
    Key kind;
    S key, title, detail;
    QColor color;
    std::function<void()> reroute;
    Symbol(Key c, S k, S t, S d, QColor ink) : kind(c), key(k), title(t), detail(d), color(ink) {
        setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
        setCursor(Qt::OpenHandCursor);
        setToolTip(title + "\n" + detail + "\nDoble clic para editar");
    }
    QRectF boundingRect() const override {
        return kind == "buses" ? QRectF(-161, -25, 322, 60) : QRectF(-109, -26, 218, 74);
    }
    QVariant itemChange(GraphicsItemChange c, const QVariant &v) override {
        if (c == ItemPositionChange && bounded)
            return limit(v.toPointF());
        if (c == ItemPositionHasChanged && reroute)
            reroute();
        return QGraphicsItem::itemChange(c, v);
    }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override {
        p->setRenderHint(QPainter::Antialiasing);
        p->setPen(Qt::NoPen);
        p->setBrush(isSelected() ? QColor("#d8eeff") : QColor("#f8fafc"));
        p->drawRoundedRect(boundingRect().adjusted(1, 1, -1, -1), 9, 9);
        if (isSelected()) {
            p->setPen(QPen(blue, 1.6));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(boundingRect().adjusted(1, 1, -1, -1), 9, 9);
        }
        if (alert) {
            p->setPen(QPen(QColor("#be263a"),2.5));
            p->setBrush(Qt::NoBrush);
            p->drawRoundedRect(boundingRect().adjusted(2,2,-2,-2),8,8);
        }
        bool bus = kind == "buses";
        p->setPen(QPen(color, 2.3, Qt::SolidLine, Qt::RoundCap));
        p->setBrush(Qt::NoBrush);
        if (bus) {
            p->drawLine(-142, -4, 142, -4);
            p->drawLine(-142, -1, 142, -1);
            p->setPen(QPen(QColor("#7893a9"), 2.2));
            if (key != "buses/B0")
                p->drawLine(0, -25, 0, -4);
            if (outgoing)
                p->drawLine(0, -2, 0, 35);
        } else {
            p->drawLine(0, -26, 0, -14);
            if (kind == "transformers") {
                p->drawEllipse(QPointF(0, -5), 9, 9);
                p->drawEllipse(QPointF(0, 6), 9, 9);
                p->drawLine(0, 15, 0, 48);
            }
            if (kind == "segments") {
                p->drawLine(0, -14, 0, -6);
                p->drawRect(-5, -6, 10, 16);
                p->drawLine(0, 10, 0, 48);
            }
            if (kind == "loads") {
                p->setBrush(color);
                p->drawPolygon(QPolygonF{{-11, -12}, {11, -12}, {0, 5}});
            }
            if (kind == "banks") {
                p->drawLine(0, -14, 0, -10);
                p->drawLine(-11, -10, 11, -10);
                p->drawLine(-11, -4, 11, -4);
                p->drawLine(0, -4, 0, 4);
            }
            if (kind == "faults") {
                p->drawPolyline(QPolygonF{{0, -14}, {-8, -2}, {5, -2}, {-2, 7}});
            }
        }
        if (direction) {
            p->setPen(Qt::NoPen);
            p->setBrush(teal);
            p->drawPolygon(
                QPolygonF{{-7., 29. - direction * 5}, {7., 29. - direction * 5}, {0., 29. + direction * 7}});
        }
        p->setBrush(Qt::white);
        p->setPen(QPen(color, 2));
        p->drawEllipse(QPointF(0, bus ? -3 : -22), 5, 5);
        auto line = [&](S t, QRect r, int size, bool bold, QColor col) {
            QFont f("Segoe UI");
            f.setPixelSize(size);
            f.setBold(bold);
            p->setFont(f);
            p->setPen(col);
            p->drawText(r, Qt::AlignCenter, QFontMetrics(f).elidedText(t, Qt::ElideRight, r.width()));
        };
        if (bus) {
            line(title, {-158, 3, 151, 27}, 16, true, navy);
            line(detail, {7, 3, 151, 27}, 14, true, color);
        } else if (edge(kind)) {
            line(title, {-108, -13, 94, 25}, 14, true, navy);
            auto parts = detail.split('|');
            line(parts.first(), {13, -17, 94, 22}, 13, true, color);
            line(parts.value(1), {13, 3, 94, 23}, 12, false, navy);
        } else {
            line(title, {-106, 4, 212, 22}, 14, true, navy);
            line(detail, {-106, 24, 212, 21}, 13, false, color);
        }
    }
};
struct Canvas : QGraphicsView {
    QGraphicsScene sheet;
    Symbol *picked = nullptr;
    QGraphicsPathItem *wire = nullptr;
    QPointF origin;
    std::function<void(S)> select, edit;
    std::function<void(S, QPointF)> moved;
    std::function<void(Key, int, QPointF)> add;
    std::function<void(S, int)> attach;
    std::function<S(S, int)> warning;
    std::function<void(S)> message;
    S destination(Symbol *a, Symbol *b, S &key, int &bus) {
        if (!a || !b || a == b)
            return "Suelta el terminal sobre otra barra.";
        if (a->kind == "buses" && b->kind != "buses")
            std::swap(a, b);
        if (b->kind != "buses")
            return "Conecta un terminal a una barra.";
        key = a->key;
        bus = b->key.mid(7).toInt();
        return warning(key, bus);
    }
    void keyPressEvent(QKeyEvent *e) override {
        if (wire && e->key() == Qt::Key_Escape) {
            delete wire;
            wire = nullptr;
            picked = nullptr;
            message("Conexión cancelada");
            return;
        }
        QGraphicsView::keyPressEvent(e);
    }
    Canvas() {
        setScene(&sheet);
        setAcceptDrops(true);
        setDragMode(ScrollHandDrag);
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        setTransformationAnchor(AnchorUnderMouse);
        setBackgroundBrush(QColor("#f8fafc"));
    }
    void drawBackground(QPainter *p, const QRectF &r) override {
        QGraphicsView::drawBackground(p, r);
        if (transform().m11() < .55)
            return;
        p->setPen(QPen(QColor("#d6e1ea"), 1.6));
        for (double x = std::floor(r.left() / 22) * 22; x < r.right(); x += 22)
            for (double y = std::floor(r.top() / 22) * 22; y < r.bottom(); y += 22)
                p->drawPoint(QPointF(x, y));
    }
    Symbol *at(QPoint p) {
        for (auto *a : items(p))
            if (auto *i = dynamic_cast<Symbol *>(a))
                return i;
        return nullptr;
    }
    void fit() {
        auto r = sheet.itemsBoundingRect().adjusted(-22, -24, 22, 24);
        sheet.setSceneRect(r.adjusted(-550, -550, 550, 550));
        fitInView(r, Qt::KeepAspectRatio);
        if (transform().m11() > 1.45)
            resetTransform(), scale(1.45, 1.45);
        centerOn(r.center());
    }
    void wheelEvent(QWheelEvent *e) override {
        double k = e->angleDelta().y() > 0 ? 1.15 : 1. / 1.15;
        if (transform().m11() * k < 5 && transform().m11() * k > .008)
            scale(k, k);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasFormat("application/x-grid-component"))
            e->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent *e) override { e->acceptProposedAction(); }
    void dropEvent(QDropEvent *e) override {
        auto p = e->position().toPoint();
        auto *item = at(p);
        int b = item && item->kind == "buses" ? item->key.mid(7).toInt() : -1;
        auto type = e->mimeData()->data("application/x-grid-component").toStdString();
        if (type.empty())
            return;
        e->acceptProposedAction();
        add(type, b, b < 0 ? mapToScene(p) : QPointF());
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) {
            QGraphicsView::mousePressEvent(e);
            return;
        }
        auto pos = e->pos();
        picked = at(pos);
        if (picked) {
            select(picked->key);
            origin = picked->pos();
            auto port = origin + QPointF(0, picked->kind == "buses" ? -3 : -22);
            if (QLineF(port, mapToScene(pos)).length() < 10 && e->button() == Qt::LeftButton) {
                wire = sheet.addPath({}, QPen(teal, 2, Qt::DashLine));
                wire->setZValue(10);
                return;
            }
        }
        QGraphicsView::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (wire) {
            S k;
            int b = 0;
            S why = destination(picked, at(e->pos()), k, b);
            wire->setPen(QPen(why.isEmpty() ? teal : red, 2.5, Qt::DashLine));
            message(why.isEmpty() ? "Conectar a " + id(b) : why);
            QPainterPath p(origin + QPointF(0, picked->kind == "buses" ? -3 : -22));
            p.lineTo(mapToScene(e->pos()));
            wire->setPath(p);
            return;
        }
        QGraphicsView::mouseMoveEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (auto *a = at(e->pos())) {
            picked = nullptr;
            S k = a->key;
            QTimer::singleShot(0, this, [=, this] { edit(k); });
            return;
        }
        QGraphicsView::mouseDoubleClickEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        auto a = picked;
        picked = nullptr;
        if (wire) {
            delete wire;
            wire = nullptr;
            auto b = at(e->pos());
            S k;
            int bus = 0;
            S why = destination(a, b, k, bus);
            if (why.isEmpty()) {
                message("");
                attach(k, bus);
            } else
                message(why);
            return;
        }
        QGraphicsView::mouseReleaseEvent(e);
        if (a && origin != a->pos()) {
            moved(a->key, a->pos());
            message("Posición ajustada al espacio libre de su alimentador.");
        }
    }
};
