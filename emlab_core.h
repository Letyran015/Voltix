#pragma once
// Laboratoires : briques communes aux expériences (réglages, courbes, dessin, formules).
#include <QCoreApplication>
#include <QLocale>
#include <QPainter>
#include <QPainterPath>
#include <QPointF>
#include <QString>
#include <QStringList>
#include <QVector>
#include <QWidget>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

class QVBoxLayout;

namespace em {

constexpr double PI = 3.14159265358979323846;
constexpr double MU0 = 4e-7 * PI;
constexpr double G = 9.81;

QString bidi(const QString &s);                                // arabe : isole nombres, unités et formules (lus de gauche à droite)
inline QString L(const char *s) { return bidi(QCoreApplication::translate("Em", s)); }
inline QString num(double v, int dec = 2)
{
    if (std::abs(v) < 0.5 * std::pow(10.0, -dec)) v = 0;       // pas de « -0,00 »
    static const QLocale loc = QLocale().language() == QLocale::Arabic ? QLocale(QLocale::English) : QLocale();   // chiffres 0-9 partout
    return loc.toString(v, 'f', dec);
}
QString si(double v, const QString &unit, int dec = 2);        // 0,0032 V -> « 3,20 mV »

// ------------------------------------------------------------------ formules
double axialMagnet(double z, double Br, double a, double len); // B sur l'axe d'un aimant cylindrique, à z de la face
double pt100(double T);
double wheatstone(double U, double R1, double R2, double Rc);  // VA - VB
double wireField(double I, double r);
double solenoidField(double x, double n, double len, double R, double I);  // x compté depuis le centre
double coilFlux(double x, double m, double R, double coilLen, double magLen, int N); // flux total dans la bobine
QPointF loopField(double z, double rho, double R, double I);     // spire d'axe z : (Bz, Brho), Biot et Savart exact
double tubeBrake(double m, double sigma, double w, double a);  // coefficient alpha du freinage (dipôle)
double asyncTorque(double g, double gm, double Tmax);

struct Charge { QPointF p; double q; };                        // « masses magnétiques » en unités de dessin
QPointF fieldAt(const QVector<Charge> &c, const QPointF &p);
QPainterPath fieldLine(const QVector<Charge> &c, QPointF start, const std::function<bool(QPointF)> &inside,
                       QVector<QPair<QPointF, QPointF>> *arrows = nullptr);

// ------------------------------------------------------------------ courbes
class Plot : public QWidget
{
public:
    struct Series { QString name; QColor color; QVector<QPointF> pts; };
    struct Mark { QPointF p; QColor color; };
    explicit Plot(QWidget *parent = nullptr);
    void begin(const QString &x, const QString &y);
    void add(const QString &name, const QColor &c, const QVector<QPointF> &pts) { m_s.append({name, c, pts}); }
    void mark(const QPointF &p, const QColor &c) { m_m.append({p, c}); }
    void vline(double x, const QString &text) { m_v.append({x, text}); }
    void xRange(double a, double b) { m_x0 = a; m_x1 = b; m_fx = true; }
    void yRange(double a, double b) { m_y0 = a; m_y1 = b; m_fy = true; }
    void yMin(double span) { m_minSpan = span; }               // étendue minimale (évite de zoomer sur zéro)
    void xLog() { m_log = true; }                              // les x donnés sont des log10
    void message(const QString &t) { m_msg = t; }
protected:
    void paintEvent(QPaintEvent *) override;
private:
    QString m_xl, m_yl, m_msg;
    QVector<Series> m_s; QVector<Mark> m_m; QVector<QPair<double, QString>> m_v;
    double m_x0 = 0, m_x1 = 1, m_y0 = 0, m_y1 = 1, m_minSpan = 0;
    bool m_fx = false, m_fy = false, m_log = false;
};

// enregistreur : garde les dernières secondes d'une grandeur
struct Trace {
    double span; QVector<QPointF> pts;
    explicit Trace(double s) : span(s) {}
    void push(double t, double v) { pts.append({t, v}); while (pts.size() > 2 && pts.first().x() < t - span) pts.removeFirst(); }
    void clear() { pts.clear(); }
};

// ------------------------------------------------------------------ réglages (colonne de droite)
class Controls
{
public:
    explicit Controls(QVBoxLayout *l) : m_l(l) {}
    void slider(const QString &name, double *v, double lo, double hi, double step, const QString &unit, int dec,
                std::function<void()> changed = {});
    void logSlider(const QString &name, double *v, double lo, double hi, const QString &unit, std::function<void()> changed = {});
    void check(const QString &name, bool *v, std::function<void()> changed = {});
    void combo(const QString &name, int *v, const QStringList &items, std::function<void()> changed = {});
    void button(const QString &name, std::function<void()> f);
    void sync() { for (auto &f : m_sync) f(); }                // réglage changé à la souris dans la scène
private:
    QVBoxLayout *m_l;
    QVector<std::function<void()>> m_sync;
};

struct Readout { QString name, value; };

// ------------------------------------------------------------------ une expérience
class Experiment
{
public:
    static constexpr double W = 1000, H = 540;                 // taille de la scène, agrandie à l'écran
    virtual ~Experiment() = default;
    virtual void build(Controls &c) = 0;
    virtual void step(double /*dt*/) {}
    virtual void draw(QPainter &p) = 0;
    virtual QVector<Readout> read() const = 0;
    virtual bool hasPlot() const { return true; }
    virtual void plot(Plot &) const {}
    virtual QString help() const = 0;
    virtual bool press(const QPointF &) { return false; }      // vrai : la souris a saisi quelque chose
    virtual void move(const QPointF &) {}
    virtual void release() {}
};

template <class T> std::function<std::unique_ptr<Experiment>()> mk() { return [] { return std::make_unique<T>(); }; }

struct Entry { const char *group; const char *title; std::function<std::unique_ptr<Experiment>()> make; };
void addTpExperiments(std::vector<Entry> &v);                  // emlab_tp.cpp
void addFieldExperiments(std::vector<Entry> &v);               // emlab_field.cpp
void addMotorExperiments(std::vector<Entry> &v);               // emlab_motor.cpp
void addSignalExperiments(std::vector<Entry> &v);              // ellab_signal.cpp
void addPowerExperiments(std::vector<Entry> &v);               // ellab_power.cpp
void addOpampExperiments(std::vector<Entry> &v);               // ellab_opamp.cpp

// ------------------------------------------------------------------ dessin
const QColor cN(214, 48, 49), cS(45, 98, 200), cCu(200, 117, 51), cI(230, 126, 34), cB(39, 134, 84),
             cF(142, 68, 173), cInk(38, 44, 54), cGrey(120, 128, 140);

void text(QPainter &p, const QRectF &r, const QString &t, int px = 15, const QColor &c = cInk, bool bold = false,
          int flags = Qt::AlignCenter);
void arrow(QPainter &p, const QPointF &a, const QPointF &b, const QColor &c, double w = 3, const QString &label = {});
void magnet(QPainter &p, const QRectF &r, bool northRight);
void magnetV(QPainter &p, const QRectF &r, bool northTop);
void meter(QPainter &p, const QRectF &r, const QString &name, const QString &value);
void compass(QPainter &p, const QPointF &c, double r, const QPointF &dir);
void coilBack(QPainter &p, const QRectF &r, int turns, const QColor &c = cCu);
void coilFront(QPainter &p, const QRectF &r, int turns, const QColor &c = cCu, int currentDir = 0);
void wire(QPainter &p, const QPolygonF &pts, const QColor &c = cInk, double w = 3);
void flow(QPainter &p, const QPolygonF &pts, double phase, const QColor &c = cI);    // points qui suivent le courant
void resistor(QPainter &p, const QRectF &r, const QString &label, bool labelRight = true);
void led(QPainter &p, const QPointF &c, const QColor &col, double light, bool up);
void inOut(QPainter &p, const QPointF &c, double r, bool towards, const QColor &col);  // ⊙ / ⊗

} // namespace em
