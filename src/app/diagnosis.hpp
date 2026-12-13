#pragma once
#include "radial/core.hpp"
#include <QtCore/QtCore>
#include <array>
#include <optional>

class QWidget;
namespace diagnosis {
struct Limits {
    double low=.95, high=1.05, spread=10, neutral=20;
};
struct Point {
    QString key, name;
    bool bus=false, transformer=false, fault=false, missing=false;
    // Barras: AN, BN, CN, AB, BC, CA en pu. Enlaces: A, B, C en A.
    std::array<std::optional<double>,6> v{};
    std::optional<double> neutral; // desplazamiento en V o corriente en A
    double spread=0, neutralPct=0, usage=0, rating=0;
    int low=-1, high=-1, limiting=-1;
    QStringList warnings(const Limits &) const;
    QString label(int mode, bool compact) const;
    QString detail() const;
};
struct Index {
    QMap<QString,Point> points;
    QString lowest, highest, peak, maxNeutral;
    int missing=0;
};
Index inspect(const radial::Solution &s);
QString channel(int i);
QString phase(int i);
QString browse(QWidget *, const Index &, Limits &, const QMap<QString,QString> &, const QSet<QString> &);
}
