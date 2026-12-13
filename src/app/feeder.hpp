#pragma once
#include <QtWidgets/QtWidgets>
#include <functional>
#include <cmath>
#include <algorithm>

namespace feeder {
using Text = QString;
inline QColor color(int i) {
    static const QColor colors[] = {"#2a53b4", "#d97911", "#008478", "#ad4280",
                                    "#7250bc", "#138ab3", "#b74b39", "#607828"};
    return i < 0 ? QColor("#193952") : colors[i % 8];
}
struct Mark : QGraphicsItem {
    Text key, tag, detail;
    QColor ink;
    bool live, alert=false;
    int typeIndex;
    Mark(Text id, Text text, Text value, QColor col, int t, bool connected)
        : key(id), tag(text), detail(value), ink(col), live(connected), typeIndex(t) {
        setFlag(ItemIsSelectable);
        setCursor(Qt::PointingHandCursor);
        setZValue(3);
    }
    QRectF boundingRect() const override {
        if (typeIndex == 0)
            return {-78, -13, 156, 26};
        if (typeIndex <= 2)
            return {-78, -14, 156, 28};
        return {-34, -10, 68, 43};
    }
    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override {
        double lod = QStyleOptionGraphicsItem::levelOfDetailFromTransform(p->worldTransform());
        QColor c = live ? ink : QColor("#9aa9b5");
        p->setRenderHint(QPainter::Antialiasing);
        if (isSelected()) {
            QColor bg = c;
            bg.setAlpha(25);
            p->setPen(QPen(c, 1.4));
            p->setBrush(bg);
            p->drawRoundedRect(boundingRect().adjusted(1, 1, -1, -1), 6, 6);
        }
        auto text = [&](QRectF box, Text s, int sz, bool bold, int align, QColor col) {
            if (lod < .43 && !isSelected())
                return;
            QFont font("Segoe UI");
            font.setPixelSize(std::clamp(int(sz / std::min(lod, 1.)), sz, sz + 5));
            font.setBold(bold);
            if (s==detail && typeIndex<=2)
                while (font.pixelSize()>9 && QFontMetricsF(font).horizontalAdvance(s)>box.width())
                    font.setPixelSize(font.pixelSize()-1);
            p->setFont(font);
            p->setPen(col);
            p->drawText(box, align | Qt::AlignVCenter,
                        QFontMetrics(font).elidedText(s, Qt::ElideRight, int(box.width())));
        };
        QPen pen(c, 2.1);
        pen.setJoinStyle(Qt::RoundJoin);
        p->setPen(pen);
        p->setBrush(Qt::white);
        QColor dark(alert?"#ae2834":"#243e55");
        auto badge=[&] {
            if (!alert) return;
            p->save();
            p->setPen(Qt::NoPen);
            p->setBrush(QColor("#c52e39")); // Redundancia de forma y color al cambiar el zoom.
            double radius=std::clamp(5./std::max(lod,.01),5.,10.);
            p->drawEllipse(QPointF(-12,0),radius,radius);
            p->setPen(Qt::white);
            QFont f("Segoe UI"); f.setBold(true); f.setPixelSize(int(radius*1.6)); p->setFont(f);
            p->drawText(QRectF(-12-radius,-radius,2*radius,2*radius),Qt::AlignCenter,"!");
            p->restore();
        };
        if (typeIndex == 0) {
            p->drawRect(QRectF(-15, -3.7, 30, 7.4));
            text({-77, -12, 54, 24}, tag, 14, true, Qt::AlignRight, c);
            text({17, -12, 61, 24}, detail, 12, false, Qt::AlignLeft, dark);
        } else if (typeIndex <= 2) {
            if (typeIndex == 1) {
                p->drawRect(QRectF(-4.4, -6, 8.8, 12));
                p->drawLine(QPointF(-3, 4), QPointF(3, -4));
            } else {
                p->drawEllipse(QPointF(0, -4), 7, 7);
                p->setBrush(Qt::NoBrush);
                p->drawEllipse(QPointF(0, 4), 7, 7);
            }
            text({-77, -12, 54, 24}, tag, 13, true, Qt::AlignRight, c);
            text({10, -12, 68, 24}, detail, 12, false, Qt::AlignLeft, dark);
        } else {
            if (typeIndex == 3) {
                p->drawRect(QRectF(-5, -6, 10, 10));
                if (live) {
                    p->setBrush(c);
                    p->drawRect(QRectF(-2, -3, 4, 4));
                }
            } else if (typeIndex == 4) {
                p->drawLine(-7, -3, 7, -3);
                p->drawLine(-7, 2, 7, 2);
                p->drawLine(0, 2, 0, 6);
            } else {
                p->drawPolyline(QPolygonF{{2, -7}, {-5, 0}, {4, 0}, {-2, 7}});
            }
            text({-34, 5, 68, 17}, tag, 12, true, Qt::AlignCenter, c);
            if (lod > .8)
                text({-34, 21, 68, 12}, detail, 10, false, Qt::AlignCenter, dark);
        }
        badge();
    }
};
class View : public QGraphicsView {
  public:
    QGraphicsScene sceneData;
    QMap<Text, Mark *> nodes;
    QMap<Text, QGraphicsPathItem *> conductors;
    QMap<Text, Text> membership;
    QMap<Text, QColor> colors;
    QStringList roots;
    QSet<Text> hidden;
    Text active;
    std::function<void(Text)> select, edit;
    std::function<void(std::string, int)> add;
    std::function<void()> updated;
    View() {
        setScene(&sceneData);
        setBackgroundBrush(Qt::white);
        setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        setFrameShape(QFrame::NoFrame);
        setDragMode(ScrollHandDrag);
        setTransformationAnchor(AnchorUnderMouse);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setAcceptDrops(true);
    }
    void clear() {
        nodes.clear();
        conductors.clear();
        membership.clear();
        colors.clear();
        roots.clear();
        sceneData.clear();
        active.clear();
    }
    Mark *at(QPoint pos) const {
        for (auto *obj : items(pos))
            if (auto m = dynamic_cast<Mark *>(obj))
                return m;
        return nullptr;
    }
    void fit() {
        QRectF rect = sceneData.itemsBoundingRect().adjusted(-20, -26, 20, 26);
        sceneData.setSceneRect(rect.adjusted(-360, -350, 360, 350));
        fitInView(rect, Qt::KeepAspectRatio);
        if (transform().m11() > 1.65) {
            resetTransform();
            scale(1.65, 1.65);
        }
        centerOn(rect.center());
        if (updated)
            updated();
    }
    void zoom(double factor) {
        double t = transform().m11();
        factor = std::clamp(factor * t, .00005, 6.) / t;
        scale(factor, factor);
        if (updated)
            updated();
    }
    void focusKey(const Text &key) {
        if (!nodes.contains(key))
            return;
        resetTransform();
        scale(1.35, 1.35);
        centerOn(nodes[key]);
        if (updated)
            updated();
    }
    void highlight(const Text &key) {
        for (auto &k : {active, key})
            if (auto w = conductors.value(k)) {
                QPen pen = w->pen();
                pen.setWidthF(k == key ? 3.55 : 2.05);
                w->setPen(pen);
            }
        active = key;
        sceneData.clearSelection();
        if (nodes.contains(key))
            nodes[key]->setSelected(true);
    }
    void wheelEvent(QWheelEvent *e) override { zoom(e->angleDelta().y() > 0 ? 1.18 : 1. / 1.18); }
    void mousePressEvent(QMouseEvent *e) override {
        if (auto *item = at(e->pos())) {
            select(item->key);
            setFocus();
            return;
        }
        for (auto *shape : items(e->pos()))
            if (!shape->data(0).toString().isEmpty()) {
                select(shape->data(0).toString());
                setFocus();
                return;
            }
        QGraphicsView::mousePressEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent *e) override {
        QGraphicsView::mouseReleaseEvent(e);
        if (nodes.contains(active))
            nodes[active]->setSelected(true);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) override {
        if (auto *item = at(e->pos())) {
            auto k = item->key;
            QTimer::singleShot(0, this, [this, k] { edit(k); });
            return;
        }
        QGraphicsView::mouseDoubleClickEvent(e);
    }
    void dragEnterEvent(QDragEnterEvent *e) override {
        if (e->mimeData()->hasFormat("application/x-grid-component"))
            e->acceptProposedAction();
    }
    void dragMoveEvent(QDragMoveEvent *e) override {
        auto m = at(e->position().toPoint());
        if (m && m->typeIndex == 0)
            e->acceptProposedAction();
        else
            e->ignore();
    }
    void dropEvent(QDropEvent *e) override {
        auto m = at(e->position().toPoint());
        if (!m || m->typeIndex != 0)
            return;
        auto b = m->key.mid(7).toInt();
        auto c = e->mimeData()->data("application/x-grid-component").toStdString();
        e->acceptProposedAction();
        add(c, b);
    }
    void path(Text k, QPainterPath p, QColor c, bool live = true) {
        QPen pen(c, 2.05, live ? Qt::SolidLine : Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
        auto wire = sceneData.addPath(p, pen);
        if (!k.isEmpty()) {
            wire->setData(0, k);
            wire->setCursor(Qt::PointingHandCursor);
            conductors[k] = wire;
        }
    }
    void place(Text k, Text tag, Text note, QColor color, int type, bool live, QPointF pos, Text tooltip) {
        auto mark = new Mark(k, tag, note, color, type, live);
        mark->setPos(pos);
        mark->setToolTip(tooltip);
        sceneData.addItem(mark);
        nodes[k] = mark;
    }
};
// A second viewport shares the same scene. Dragging here pans the main view.
struct Overview : QGraphicsView {
    View *owner;
    Overview(View *v) : QGraphicsView(&v->sceneData), owner(v) {
        setFrameShape(QFrame::NoFrame);
        setFixedHeight(104);
        setInteractive(false);
        setCursor(Qt::CrossCursor);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setBackgroundBrush(QColor("#f4f8fb"));
        setRenderHint(QPainter::Antialiasing);
        for (auto s : {v->horizontalScrollBar(), v->verticalScrollBar()})
            connect(s, &QScrollBar::valueChanged, this, [this] { viewport()->update(); });
    }
    void reset() {
        auto r = owner->sceneData.itemsBoundingRect().adjusted(-20, -20, 20, 20);
        setSceneRect(r);
        fitInView(r, Qt::KeepAspectRatio);
        viewport()->update();
    }
    void resizeEvent(QResizeEvent *e) override {
        QGraphicsView::resizeEvent(e);
        reset();
    }
    void drawForeground(QPainter *p, const QRectF &) override {
        auto r = owner->mapToScene(owner->viewport()->rect()).boundingRect().intersected(sceneRect());
        p->setPen(QPen(QColor("#45668e"), 0));
        p->setBrush(QColor(53, 103, 149, 18));
        p->drawRect(r);
    }
    void mousePressEvent(QMouseEvent *e) override { owner->centerOn(mapToScene(e->pos())); }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (e->buttons() & Qt::LeftButton)
            mousePressEvent(e);
    }
    void wheelEvent(QWheelEvent *e) override { e->ignore(); }
};
} // namespace feeder
