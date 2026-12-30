#include "emlab.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QTableWidget>
#include <QTabWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace em {

// =================================================================== formules
static bool hasArabic(const QString &s)
{
    for (const QChar c : s) if (c.unicode() >= 0x600 && c.unicode() <= 0x6FF) return true;
    return false;
}
static QString isolate(const QString &s) { return QChar(0x2066) + s + QChar(0x2069); }
QString bidi(const QString &s)
{
    if (!hasArabic(s)) return s;
    static const QRegularExpression re(QString::fromUtf8(
        "<[^>]*>|[%±A-Za-z0-9\\x{370}-\\x{3FF}µ√|½−+×](?:[^\\x{600}-\\x{6FF}<>:]*[A-Za-z0-9\\x{370}-\\x{3FF}Ω°²%|)])?(?:(?<=V)[+−])?"));
    QString out; qsizetype at = 0;
    for (auto it = re.globalMatch(s); it.hasNext();) {
        const auto m = it.next(); QString t = m.captured(); qsizetype from = m.capturedStart();
        if (t.count(')') > t.count('(') && from > at && s[from - 1] == '(') { t.prepend('('); --from; }
        while (t.endsWith(')') && t.count(')') > t.count('(')) t.chop(1);
        out += s.mid(at, from - at) + (t.startsWith('<') ? t : isolate(t)); at = from + t.size();
    }
    return out + s.mid(at);
}
QString si(double v, const QString &unit, int dec)
{
    const double a = std::abs(v);
    if (a < 1e-12) return num(0, dec) + ' ' + unit;
    static const struct { double k; const char *p; } pre[] = {
        {1e6, "M"}, {1e3, "k"}, {1, ""}, {1e-3, "m"}, {1e-6, "µ"}, {1e-9, "n"}};
    for (const auto &e : pre)
        if (a >= e.k * 0.99995) return num(v / e.k, dec) + ' ' + QString::fromUtf8(e.p) + unit;
    return num(v / 1e-9, dec) + " n" + unit;
}

double axialMagnet(double z, double Br, double a, double len)
{
    return Br / 2 * ((z + len) / std::hypot(z + len, a) - z / std::hypot(z, a));
}
double pt100(double T) { return 100 * (1 + 3.9083e-3 * T - 5.775e-7 * T * T); }
double wheatstone(double U, double R1, double R2, double Rc) { return U * (Rc / (R1 + Rc) - R2 / (R1 + R2)); }
double wireField(double I, double r) { return MU0 * I / (2 * PI * r); }
double solenoidField(double x, double n, double len, double R, double I)
{
    const double a = x + len / 2, b = x - len / 2;
    return MU0 * n * I / 2 * (a / std::hypot(a, R) - b / std::hypot(b, R));
}
double coilFlux(double x, double m, double R, double coilLen, double magLen, int N)
{
    // aimant = file de petits dipôles, bobine = spires réparties : flux d'un dipôle dans une spire coaxiale
    double s = 0;
    const int nc = 15, nm = 7;
    for (int i = 0; i < nc; ++i)
        for (int j = 0; j < nm; ++j) {
            const double d = x + magLen * ((j + 0.5) / nm - 0.5) - coilLen * ((i + 0.5) / nc - 0.5);
            s += R * R / (2 * std::pow(R * R + d * d, 1.5));
        }
    return N * MU0 * m * s / (nc * nm);
}
QPointF loopField(double z, double rho, double R, double I)
{
    const double sg = rho < 0 ? -1 : 1; rho = std::abs(rho);
    if (rho < 1e-7 * R) return {MU0 * I * R * R / (2 * std::pow(R * R + z * z, 1.5)), 0};
    const double p2 = (R + rho) * (R + rho) + z * z, q2 = qMax((R - rho) * (R - rho) + z * z, 1e-10 * R * R);
    // intégrales elliptiques K et E par la moyenne arithmético-géométrique
    double a = 1, b = std::sqrt(q2 / p2), c2 = 1 - q2 / p2, s = c2 / 2, w = 0.5;
    for (int i = 0; i < 12 && c2 > 1e-16; ++i) { const double c = (a - b) / 2, n = (a + b) / 2; b = std::sqrt(a * b); a = n; c2 = c * c; w *= 2; s += w * c2; }
    const double K = PI / (2 * a), E = K * (1 - s), k = MU0 * I / (2 * PI * std::sqrt(p2));
    return {k * (K + (R * R - rho * rho - z * z) / q2 * E), sg * k * z / rho * (-K + (R * R + rho * rho + z * z) / q2 * E)};
}
double tubeBrake(double m, double sigma, double w, double a)
{
    return 45.0 / 1024.0 * MU0 * MU0 * m * m * sigma * w / std::pow(a, 4);
}
double asyncTorque(double g, double gm, double Tmax)
{
    return std::abs(g) < 1e-9 ? 0 : 2 * Tmax / (g / gm + gm / g);
}

QPointF fieldAt(const QVector<Charge> &c, const QPointF &p)
{
    QPointF b;
    for (const Charge &q : c) {
        const QPointF d = p - q.p;
        const double r2 = d.x() * d.x() + d.y() * d.y() + 1e-6;
        b += d * (q.q / (r2 * std::sqrt(r2)));
    }
    return b;
}
static QPointF unit(const QPointF &v)
{
    const double n = std::hypot(v.x(), v.y());
    return n > 0 ? v / n : QPointF();
}
QPainterPath fieldLine(const QVector<Charge> &c, QPointF s, const std::function<bool(QPointF)> &inside,
                       QVector<QPair<QPointF, QPointF>> *arrows)
{
    QPainterPath path(s);
    const double h = 4;
    for (int i = 0; i < 2500; ++i) {
        const QPointF mid = s + unit(fieldAt(c, s)) * (h / 2);
        const QPointF u = unit(fieldAt(c, mid));
        s += u * h;
        path.lineTo(s);
        if (arrows && i % 60 == 22) arrows->append({s, u});
        if (i > 2 && inside(s)) break;
        if (s.x() < -1500 || s.x() > 2500 || s.y() < -1500 || s.y() > 2100) break;
    }
    return path;
}

// =================================================================== courbes
Plot::Plot(QWidget *parent) : QWidget(parent) { setMinimumHeight(130); }
void Plot::begin(const QString &x, const QString &y)
{
    m_xl = x; m_yl = y; m_s.clear(); m_m.clear(); m_v.clear(); m_msg.clear();
    m_fx = m_fy = m_log = false; m_minSpan = 0;
}
static double niceStep(double span, int n)
{
    const double raw = span / n, e = std::pow(10, std::floor(std::log10(raw))), f = raw / e;
    return e * (f < 1.5 ? 1 : f < 3.5 ? 2 : f < 7.5 ? 5 : 10);
}
void Plot::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setLayoutDirection(Qt::LeftToRight);                     // les dessins ne se retournent pas en arabe
    p.fillRect(rect(), Qt::white);
    if (!m_msg.isEmpty() || m_s.isEmpty()) {
        text(p, rect(), m_msg, 14, cGrey);
        return;
    }
    double x0 = m_x0, x1 = m_x1, y0 = m_y0, y1 = m_y1;
    if (!m_fx || !m_fy) {
        double a = 1e300, b = -1e300, lo = 1e300, hi = -1e300;
        for (const Series &s : std::as_const(m_s))
            for (const QPointF &q : s.pts) { a = qMin(a, q.x()); b = qMax(b, q.x()); lo = qMin(lo, q.y()); hi = qMax(hi, q.y()); }
        if (a > b) { a = 0; b = 1; lo = 0; hi = 1; }
        if (!m_fx) { x0 = a; x1 = b; }
        if (!m_fy) {
            const double pad = 0.08 * (hi - lo);
            y0 = lo - pad; y1 = hi + pad;
            const double want = qMax(m_minSpan, 1e-9);
            if (y1 - y0 < want) { const double c = (y0 + y1) / 2; y0 = c - want / 2; y1 = c + want / 2; }
        }
    }
    if (x1 - x0 < 1e-12) x1 = x0 + 1;
    const QRectF r(76, 24, width() - 94, height() - 62);
    auto X = [&](double v) { return r.left() + (v - x0) / (x1 - x0) * r.width(); };
    auto Y = [&](double v) { return r.bottom() - (v - y0) / (y1 - y0) * r.height(); };
    const double sx = niceStep(x1 - x0, 8), sy = niceStep(y1 - y0, qMax(2, int(r.height() / 32)));
    auto decs = [](double s) { return qBound(0, int(std::ceil(-std::log10(s) - 1e-9)), 6); };
    if (m_log)                                                 // x = log10(valeur) : une graduation par décade
        for (int d = int(std::floor(x0)); d <= int(std::ceil(x1)); ++d)
            for (int k = 1; k < 10; ++k) {
                const double v = d + std::log10(double(k)); if (v < x0 - 1e-9 || v > x1 + 1e-9) continue;
                p.setPen(k == 1 ? QColor(200, 205, 213) : QColor(236, 238, 242)); p.drawLine(QPointF(X(v), r.top()), QPointF(X(v), r.bottom()));
                if (k == 1) text(p, QRectF(X(v) - 40, r.bottom() + 2, 80, 16), si(std::pow(10, d), "", 0).trimmed(), 11, cGrey);
            }
    else for (double v = std::ceil(x0 / sx) * sx; v <= x1 + 1e-9 * sx; v += sx) {
        p.setPen(QColor(228, 231, 236)); p.drawLine(QPointF(X(v), r.top()), QPointF(X(v), r.bottom()));
        text(p, QRectF(X(v) - 40, r.bottom() + 2, 80, 16), num(v, decs(sx)), 11, cGrey);
    }
    for (double v = std::ceil(y0 / sy) * sy; v <= y1 + 1e-9 * sy; v += sy) {
        p.setPen(std::abs(v) < sy * 1e-6 ? QPen(QColor(150, 156, 166), 1.4) : QPen(QColor(228, 231, 236)));
        p.drawLine(QPointF(r.left(), Y(v)), QPointF(r.right(), Y(v)));
        text(p, QRectF(0, Y(v) - 8, r.left() - 5, 16), num(v, decs(sy)), 11, cGrey, false, Qt::AlignRight | Qt::AlignVCenter);
    }
    p.setPen(QPen(cGrey, 1)); p.setBrush(Qt::NoBrush); p.drawRect(r);
    text(p, QRectF(r.left(), r.bottom() + 18, r.width(), 18), m_xl, 12, cInk);
    text(p, QRectF(4, 2, 300, 18), m_yl, 12, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
    double lx = r.right();
    for (int i = int(m_s.size()) - 1; i >= 0; --i) {
        if (m_s[i].name.isEmpty()) continue;
        QFont f = p.font(); f.setPixelSize(12); f.setBold(true);
        const double w = QFontMetricsF(f).horizontalAdvance(m_s[i].name) + 26;
        lx -= w;
        p.setPen(QPen(m_s[i].color, 3)); p.drawLine(QPointF(lx, 12), QPointF(lx + 16, 12));
        text(p, QRectF(lx + 20, 3, w, 18), m_s[i].name, 12, cInk, true, Qt::AlignLeft | Qt::AlignVCenter);
    }
    p.save();
    p.setClipRect(r.adjusted(-1, -1, 1, 1));
    for (const auto &v : std::as_const(m_v)) {
        p.setPen(QPen(cGrey, 1.4, Qt::DashLine)); p.drawLine(QPointF(X(v.first), r.top()), QPointF(X(v.first), r.bottom()));
        text(p, QRectF(X(v.first) + 5, m_log ? r.bottom() - 18 : r.top() + 2, 220, 16), v.second, 11, cGrey, false, Qt::AlignLeft | Qt::AlignVCenter);
    }
    for (const Series &s : std::as_const(m_s)) {
        QPolygonF poly;
        for (const QPointF &q : s.pts) poly << QPointF(X(q.x()), Y(q.y()));
        p.setPen(QPen(s.color, 2.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.drawPolyline(poly);
    }
    for (const Mark &m : std::as_const(m_m)) {
        p.setPen(QPen(Qt::white, 2)); p.setBrush(m.color); p.drawEllipse(QPointF(X(m.p.x()), Y(m.p.y())), 6, 6);
    }
    p.restore();
}

// =================================================================== réglages
void Controls::slider(const QString &name, double *v, double lo, double hi, double step, const QString &unit, int dec,
                      std::function<void()> changed)
{
    auto *lab = new QLabel; auto *s = new QSlider(Qt::Horizontal);
    lab->setWordWrap(true);
    s->setRange(0, int(std::lround((hi - lo) / step)));
    const QString sep = QLocale().language() == QLocale::French ? " : <b>" : ": <b>";
    auto show = [=] {
        const QString val = num(*v, dec) + (unit.isEmpty() ? "" : " " + unit);
        lab->setText(name + sep + (hasArabic(name) && !hasArabic(unit) ? isolate(val) : val) + "</b>");
    };
    auto pos = [=] { return int(std::lround((*v - lo) / step)); };
    s->setValue(pos()); show();
    QObject::connect(s, &QSlider::valueChanged, s, [=](int k) { *v = lo + k * step; show(); if (changed) changed(); });
    m_l->addWidget(lab); m_l->addWidget(s);
    auto last = std::make_shared<double>(*v);
    m_sync.append([=] {
        if (*last == *v) return;
        *last = *v;
        if (s->value() != pos()) { QSignalBlocker b(s); s->setValue(pos()); }
        show();
    });
}
void Controls::logSlider(const QString &name, double *v, double lo, double hi, const QString &unit, std::function<void()> changed)
{
    auto *lab = new QLabel; auto *s = new QSlider(Qt::Horizontal); lab->setWordWrap(true);
    const int n = int(std::lround(std::log10(hi / lo) * 60));  // 60 crans par décade
    s->setRange(0, n); s->setValue(int(std::lround(std::log10(*v / lo) * 60)));
    const QString sep = QLocale().language() == QLocale::French ? " : <b>" : ": <b>";
    auto show = [=] { const QString val = si(*v, unit); lab->setText(name + sep + (hasArabic(name) ? isolate(val) : val) + "</b>"); };
    show();
    QObject::connect(s, &QSlider::valueChanged, s, [=](int k) {
        const double raw = lo * std::pow(10, k / 60.0), e = std::pow(10, std::floor(std::log10(raw)) - 1);
        *v = std::round(raw / e) * e; show(); if (changed) changed();      // deux chiffres significatifs
    });
    m_l->addWidget(lab); m_l->addWidget(s);
    auto last = std::make_shared<double>(*v);
    m_sync.append([=] {
        if (*last == *v) return;
        *last = *v; QSignalBlocker b(s); s->setValue(int(std::lround(std::log10(*v / lo) * 60))); show();
    });
}
void Controls::check(const QString &name, bool *v, std::function<void()> changed)
{
    auto *c = new QCheckBox(name); c->setChecked(*v);
    QObject::connect(c, &QCheckBox::toggled, c, [=](bool on) { *v = on; if (changed) changed(); });
    m_l->addWidget(c);
    m_sync.append([=] { if (c->isChecked() != *v) { QSignalBlocker b(c); c->setChecked(*v); } });
}
void Controls::combo(const QString &name, int *v, const QStringList &items, std::function<void()> changed)
{
    auto *c = new QComboBox; c->addItems(items); c->setCurrentIndex(*v);
    c->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon); c->setMinimumContentsLength(12);
    QObject::connect(c, &QComboBox::currentIndexChanged, c, [=](int i) { *v = i; if (changed) changed(); });
    m_l->addWidget(new QLabel(name)); m_l->addWidget(c);
    m_sync.append([=] { if (c->currentIndex() != *v) { QSignalBlocker b(c); c->setCurrentIndex(*v); } });
}
void Controls::button(const QString &name, std::function<void()> f)
{
    auto *b = new QPushButton(name);
    QObject::connect(b, &QPushButton::clicked, b, [f] { f(); });
    m_l->addWidget(b);
}

// =================================================================== dessin
void text(QPainter &p, const QRectF &r, const QString &t, int px, const QColor &c, bool bold, int flags)
{
    QFont f = p.font(); f.setPixelSize(px); f.setBold(bold); p.setFont(f);
    p.setPen(c); p.setLayoutDirection(hasArabic(t) ? Qt::RightToLeft : Qt::LeftToRight);
    p.drawText(r, flags | Qt::AlignAbsolute | Qt::TextDontClip, t);
}
void arrow(QPainter &p, const QPointF &a, const QPointF &b, const QColor &c, double w, const QString &label)
{
    const QPointF d = b - a; const double n = std::hypot(d.x(), d.y());
    if (n < 3) return;
    const QPointF u = d / n, v(-u.y(), u.x()); const double h = qMin(n * 0.6, 4 + 3.2 * w);
    p.setPen(QPen(c, w, Qt::SolidLine, Qt::FlatCap)); p.drawLine(a, b - u * h * 0.8);
    p.setPen(Qt::NoPen); p.setBrush(c); p.drawPolygon(QPolygonF({b, b - u * h + v * h * 0.5, b - u * h - v * h * 0.5}));
    if (!label.isEmpty()) text(p, QRectF(b + u * 16 - QPointF(30, 11), QSizeF(60, 22)), label, 17, c, true);
}
static void halves(QPainter &p, const QRectF &a, const QRectF &b, bool aNorth, Qt::Orientation)
{
    for (int k = 0; k < 2; ++k) {
        const QRectF &r = k ? b : a; const bool north = k ? !aNorth : aNorth; const QColor c = north ? cN : cS;
        QLinearGradient g(r.topLeft(), r.bottomLeft()); g.setColorAt(0, c.lighter(135)); g.setColorAt(0.35, c); g.setColorAt(1, c.darker(135));
        p.setPen(QPen(c.darker(170), 1.5)); p.setBrush(g); p.drawRect(r);
        text(p, r, north ? "N" : "S", int(qBound(11.0, qMin(r.width(), r.height()) * 0.55, 34.0)), Qt::white, true);
    }
}
void magnet(QPainter &p, const QRectF &r, bool northRight)
{
    const double w = r.width() / 2;
    halves(p, QRectF(r.left(), r.top(), w, r.height()), QRectF(r.left() + w, r.top(), w, r.height()), !northRight, Qt::Horizontal);
}
void magnetV(QPainter &p, const QRectF &r, bool northTop)
{
    const double h = r.height() / 2;
    halves(p, QRectF(r.left(), r.top(), r.width(), h), QRectF(r.left(), r.top() + h, r.width(), h), northTop, Qt::Vertical);
}
void meter(QPainter &p, const QRectF &r, const QString &name, const QString &value)
{
    p.setPen(QPen(QColor(70, 76, 88), 2)); p.setBrush(QColor(236, 200, 70)); p.drawRoundedRect(r, 9, 9);
    const QRectF d = r.adjusted(9, 9, -9, -27);
    p.setPen(QPen(QColor(60, 70, 60), 1.5)); p.setBrush(QColor(206, 222, 200)); p.drawRoundedRect(d, 4, 4);
    text(p, d, value, int(qMin(d.height() * 0.58, d.width() / qMax(5, int(value.size())) * 1.65)), QColor(20, 40, 25), true);
    text(p, QRectF(r.left(), r.bottom() - 25, r.width(), 22), name, 13, QColor(60, 45, 0), true);
}
void compass(QPainter &p, const QPointF &c, double r, const QPointF &dir)
{
    p.setPen(QPen(QColor(90, 98, 112), 2.5)); p.setBrush(QColor(250, 251, 253)); p.drawEllipse(c, r, r);
    p.setPen(QPen(cGrey, 1));
    for (int i = 0; i < 12; ++i) {
        const QPointF u(std::cos(i * PI / 6), std::sin(i * PI / 6)); p.drawLine(c + u * r * 0.88, c + u * r * 0.98);
    }
    const double n = std::hypot(dir.x(), dir.y()); if (n < 1e-15) return;
    const QPointF u = dir / n, v(-u.y(), u.x());
    p.setPen(QPen(cInk, 0.8));
    p.setBrush(cN); p.drawPolygon(QPolygonF({c + u * r * 0.82, c + v * r * 0.17, c - v * r * 0.17}));
    p.setBrush(QColor(235, 238, 243)); p.drawPolygon(QPolygonF({c - u * r * 0.82, c + v * r * 0.17, c - v * r * 0.17}));
    p.setBrush(cInk); p.drawEllipse(c, r * 0.07, r * 0.07);
}
static QRectF turnRect(const QRectF &r, int i, int n)
{
    const double e = qMin(34.0, r.height() * 0.2), dx = (r.width() - e) / qMax(1, n - 1);
    return QRectF(r.left() + (n > 1 ? i * dx : (r.width() - e) / 2), r.top(), e, r.height());
}
void coilBack(QPainter &p, const QRectF &r, int n, const QColor &c)
{
    p.setBrush(Qt::NoBrush); p.setPen(QPen(c.darker(165), 5));
    for (int i = 0; i < n; ++i) p.drawArc(turnRect(r, i, n), 90 * 16, 180 * 16);
}
void coilFront(QPainter &p, const QRectF &r, int n, const QColor &c, int dir)
{
    p.setBrush(Qt::NoBrush);
    for (int i = 0; i < n; ++i) {
        const QRectF t = turnRect(r, i, n);
        p.setPen(QPen(c.darker(150), 6)); p.drawArc(t, -90 * 16, 180 * 16);
        p.setPen(QPen(c.lighter(118), 3)); p.drawArc(t, -90 * 16, 180 * 16);
    }
    if (dir)                                                   // courant sur la face avant des spires
        for (int i = 0; i < n; i += qMax(1, n / 6)) {
            const QPointF m(turnRect(r, i, n).right(), r.center().y());
            arrow(p, m + QPointF(0, dir * 15), m - QPointF(0, dir * 15), cN, 3);
        }
}
void wire(QPainter &p, const QPolygonF &pts, const QColor &c, double w)
{
    p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin)); p.setBrush(Qt::NoBrush); p.drawPolyline(pts);
}
void flow(QPainter &p, const QPolygonF &pts, double phase, const QColor &c)
{
    double tot = 0; for (int i = 1; i < pts.size(); ++i) tot += QLineF(pts[i - 1], pts[i]).length();
    const double gap = 34; double s = std::fmod(phase, gap); if (s < 0) s += gap;
    p.setPen(Qt::NoPen); p.setBrush(c);
    for (; s < tot; s += gap) {
        double k = s;
        for (int i = 1; i < pts.size(); ++i) {
            const QLineF l(pts[i - 1], pts[i]);
            if (k <= l.length()) { p.drawEllipse(l.pointAt(l.length() > 0 ? k / l.length() : 0), 4.2, 4.2); break; }
            k -= l.length();
        }
    }
}
void resistor(QPainter &p, const QRectF &r, const QString &label, bool right)
{
    p.setPen(QPen(cInk, 2.5)); p.setBrush(QColor(247, 240, 222)); p.drawRect(r);
    if (r.height() > r.width())
        text(p, right ? QRectF(r.right() + 8, r.top(), 130, r.height()) : QRectF(r.left() - 138, r.top(), 130, r.height()), label, 15, cInk,
             false, (right ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter);
    else
        text(p, QRectF(r.left() - 40, r.top() - 24, r.width() + 80, 20), label, 15);
}
void led(QPainter &p, const QPointF &c, const QColor &col, double light, bool up)
{
    light = qBound(0.0, light, 1.0);
    if (light > 0.02) {
        QRadialGradient g(c, 70); QColor a = col; a.setAlphaF(0.75 * light); g.setColorAt(0, a); a.setAlpha(0); g.setColorAt(1, a);
        p.setPen(Qt::NoPen); p.setBrush(g); p.drawEllipse(c, 70, 70);
    }
    const double s = up ? -1 : 1;
    p.setPen(QPen(cInk, 2.5)); p.setBrush(light > 0.02 ? col.lighter(int(100 + 50 * light)) : col.darker(190));
    p.drawPolygon(QPolygonF({c + QPointF(-15, -12 * s), c + QPointF(15, -12 * s), c + QPointF(0, 13 * s)}));
    p.drawLine(c + QPointF(-15, 13 * s), c + QPointF(15, 13 * s));
}
void inOut(QPainter &p, const QPointF &c, double r, bool towards, const QColor &col)
{
    p.setPen(QPen(col, 2.2)); p.setBrush(Qt::white); p.drawEllipse(c, r, r);
    if (towards) { p.setBrush(col); p.drawEllipse(c, r * 0.3, r * 0.3); }
    else { const double k = r * 0.68; p.drawLine(c + QPointF(-k, -k), c + QPointF(k, k)); p.drawLine(c + QPointF(-k, k), c + QPointF(k, -k)); }
}

} // namespace em

// =================================================================== scène
class EmScene : public QWidget
{
public:
    em::Experiment *exp = nullptr;
    explicit EmScene(QWidget *parent = nullptr) : QWidget(parent) { setMinimumSize(460, 250); }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
        p.setLayoutDirection(Qt::LeftToRight);
        p.fillRect(rect(), QColor(244, 246, 250));
        if (!exp) return;
        p.setTransform(view());
        p.setClipRect(QRectF(0, 0, em::Experiment::W, em::Experiment::H));
        exp->draw(p);
    }
    void mousePressEvent(QMouseEvent *e) override
    {
        if (exp && e->button() == Qt::LeftButton) m_drag = exp->press(map(e));
        if (m_drag) setCursor(Qt::ClosedHandCursor);
    }
    void mouseMoveEvent(QMouseEvent *e) override { if (m_drag && exp) exp->move(map(e)); }
    void mouseReleaseEvent(QMouseEvent *) override
    {
        if (m_drag && exp) exp->release();
        m_drag = false; unsetCursor();
    }

private:
    QTransform view() const
    {
        const double k = qMin(width() / em::Experiment::W, height() / em::Experiment::H);
        QTransform t; t.translate((width() - k * em::Experiment::W) / 2, (height() - k * em::Experiment::H) / 2); t.scale(k, k);
        return t;
    }
    QPointF map(QMouseEvent *e) const { return view().inverted().map(e->position()); }
    bool m_drag = false;
};

// =================================================================== fenêtre
EmLab::EmLab(Kind kind, QWidget *parent) : QWidget(parent), m_clock(new QElapsedTimer)
{
    using em::L;
    if (kind == Electronics) {
        em::addSignalExperiments(m_entries);
        em::addPowerExperiments(m_entries);
        em::addOpampExperiments(m_entries);
    } else {
        em::addTpExperiments(m_entries);
        em::addFieldExperiments(m_entries);
        em::addMotorExperiments(m_entries);
    }

    auto *home = new QPushButton(L("← Accueil"));
    auto *schema = new QPushButton(L("Schéma…"));
    schema->setToolTip(L("Dessiner un schéma avec les symboles du module"));
    connect(home, &QPushButton::clicked, this, [this] { if (onHome) onHome(); });
    connect(schema, &QPushButton::clicked, this, [this] { if (onSchema) onSchema(); });
    m_title = new QLabel;
    QFont tf = m_title->font(); tf.setPointSizeF(tf.pointSizeF() * 1.45); tf.setBold(true); m_title->setFont(tf);
    m_pause = new QPushButton(L("Pause"));
    m_pause->setCheckable(true);
    connect(m_pause, &QPushButton::toggled, this, [this](bool on) { m_paused = on; m_pause->setText(on ? em::L("Reprendre") : em::L("Pause")); });
    auto *again = new QPushButton(L("Recommencer"));
    connect(again, &QPushButton::clicked, this, [this] { const int i = m_index; m_index = -1; select(i); });
    auto *top = new QHBoxLayout;
    top->addWidget(home); top->addWidget(schema); top->addSpacing(12); top->addWidget(m_title, 1);
    top->addWidget(m_pause); top->addWidget(again);

    m_list = new QTreeWidget;
    m_list->setHeaderHidden(true); m_list->setMinimumWidth(190); m_list->setIndentation(12);
    QTreeWidgetItem *grp = nullptr; const char *last = "";
    for (int i = 0; i < count(); ++i) {
        if (qstrcmp(last, m_entries[i].group)) {
            last = m_entries[i].group;
            grp = new QTreeWidgetItem(m_list, {L(last)});
            grp->setFlags(Qt::ItemIsEnabled);
            QFont f = grp->font(0); f.setBold(true); grp->setFont(0, f);
        }
        auto *it = new QTreeWidgetItem(grp, {L(m_entries[i].title)});
        it->setData(0, Qt::UserRole, i); it->setToolTip(0, L(m_entries[i].title));
    }
    m_list->expandAll();
    connect(m_list, &QTreeWidget::currentItemChanged, this, [this](QTreeWidgetItem *it) {
        if (it && it->data(0, Qt::UserRole).isValid()) select(it->data(0, Qt::UserRole).toInt());
    });

    m_scene = new EmScene;
    m_plot = new em::Plot;
    auto *mid = new QSplitter(Qt::Vertical);
    mid->addWidget(m_scene); mid->addWidget(m_plot);
    mid->setStretchFactor(0, 5); mid->setStretchFactor(1, 2); mid->setChildrenCollapsible(false);

    m_ctlArea = new QScrollArea; m_ctlArea->setWidgetResizable(true); m_ctlArea->setFrameShape(QFrame::NoFrame);
    m_values = new QLabel; m_values->setTextInteractionFlags(Qt::TextSelectableByMouse); m_values->setWordWrap(true);
    auto *rec = new QPushButton(L("Relever la mesure"));
    connect(rec, &QPushButton::clicked, this, [this] { record(); });
    auto *cp = new QPushButton(L("Copier"));
    cp->setToolTip(L("Copier le tableau, à coller dans un tableur ou un compte rendu"));
    connect(cp, &QPushButton::clicked, this, [this] {
        QStringList rows, h;
        for (int c = 0; c < m_table->columnCount(); ++c) h << m_table->horizontalHeaderItem(c)->text();
        rows << h.join('\t');
        for (int r = 0; r < m_table->rowCount(); ++r) {
            QStringList l; for (int c = 0; c < m_table->columnCount(); ++c) l << m_table->item(r, c)->text();
            rows << l.join('\t');
        }
        QGuiApplication::clipboard()->setText(rows.join('\n'));
    });
    auto *clr = new QPushButton(L("Effacer"));
    connect(clr, &QPushButton::clicked, this, [this] { m_table->setRowCount(0); });
    m_table = new QTableWidget;
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers); m_table->verticalHeader()->hide();
    m_help = new QTextBrowser; m_help->setOpenExternalLinks(false);
    auto *mes = new QWidget; auto *ml = new QVBoxLayout(mes); ml->setContentsMargins(4, 4, 4, 4);
    ml->addWidget(m_table); auto *mb = new QHBoxLayout; mb->addWidget(cp); mb->addWidget(clr); ml->addLayout(mb);
    auto *tabs = new QTabWidget;
    tabs->addTab(m_help, L("À observer")); tabs->addTab(mes, L("Relevés"));
    auto *side = new QSplitter(Qt::Vertical);
    auto *box = new QWidget; auto *bl = new QVBoxLayout(box); bl->setContentsMargins(0, 0, 0, 0);
    bl->addWidget(m_ctlArea, 1); bl->addWidget(m_values); bl->addWidget(rec);
    side->addWidget(box); side->addWidget(tabs); side->setStretchFactor(0, 3); side->setStretchFactor(1, 2);
    side->setChildrenCollapsible(false); side->setMinimumWidth(270);

    auto *sp = new QSplitter;
    sp->addWidget(m_list); sp->addWidget(mid); sp->addWidget(side);
    sp->setStretchFactor(0, 0); sp->setStretchFactor(1, 1); sp->setStretchFactor(2, 0);
    sp->setSizes({275, 790, 300}); sp->setChildrenCollapsible(false);
    auto *l = new QVBoxLayout(this); l->addLayout(top); l->addWidget(sp, 1);

    m_timer = new QTimer(this); m_timer->setInterval(16);
    connect(m_timer, &QTimer::timeout, this, [this] {
        const double dt = qMin(0.05, m_clock->restart() / 1000.0);
        if (!m_paused) advance(dt); else refresh();
    });
    select(0);
}
EmLab::~EmLab() { m_scene->exp = nullptr; }

void EmLab::showEvent(QShowEvent *) { m_clock->restart(); m_timer->start(); }
void EmLab::hideEvent(QHideEvent *) { m_timer->stop(); }       // rien ne tourne quand le laboratoire est caché

void EmLab::select(int i)
{
    if (i < 0 || i >= count() || i == m_index) return;
    m_index = i;
    m_scene->exp = nullptr;
    auto *w = new QWidget; auto *l = new QVBoxLayout(w);
    auto exp = m_entries[i].make();
    auto ctl = std::make_unique<em::Controls>(l);
    exp->build(*ctl); l->addStretch(1);
    m_ctlArea->setWidget(w);                                   // détruit l'ancienne colonne avant l'ancienne expérience
    m_ctl = std::move(ctl); m_exp = std::move(exp);
    m_scene->exp = m_exp.get();
    m_title->setText(em::L(m_entries[i].title));
    m_help->setHtml(m_exp->help());
    m_plot->setVisible(m_exp->hasPlot());
    m_pause->setChecked(false);
    const auto v = m_exp->read();
    m_table->clear(); m_table->setRowCount(0); m_table->setColumnCount(int(v.size()));
    QStringList h; for (const auto &r : v) h << r.name;
    m_table->setHorizontalHeaderLabels(h); m_table->resizeColumnsToContents();
    for (int g = 0; g < m_list->topLevelItemCount(); ++g)
        for (int k = 0; k < m_list->topLevelItem(g)->childCount(); ++k) {
            auto *it = m_list->topLevelItem(g)->child(k);
            if (it->data(0, Qt::UserRole).toInt() == i) { QSignalBlocker b(m_list); m_list->setCurrentItem(it); }
        }
    refresh();
}
void EmLab::advance(double dt) { if (m_exp) { m_exp->step(dt); refresh(); } }
void EmLab::refresh()
{
    if (!m_exp) return;
    m_ctl->sync();
    if (m_exp->hasPlot()) { m_exp->plot(*m_plot); m_plot->update(); }
    QString t = "<table cellspacing='3'>";
    for (const auto &r : m_exp->read()) t += "<tr><td>" + r.name + "</td><td><b>&nbsp;" + r.value + "</b></td></tr>";
    m_values->setText(t + "</table>");
    m_scene->update();
}
void EmLab::record()
{
    const auto v = m_exp->read(); const int r = m_table->rowCount();
    m_table->insertRow(r);
    for (int c = 0; c < v.size(); ++c) m_table->setItem(r, c, new QTableWidgetItem(v[c].value));
    m_table->scrollToBottom();
}
