#include "bench.h"
#include <memory>
#include <QCoreApplication>
#include <QPainter>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSceneWheelEvent>
#include <QGraphicsSceneHoverEvent>
#include <QCursor>
#include <QFontMetricsF>
#include <QKeyEvent>
#include <QDialog>
#include <QGuiApplication>
#include <QScreen>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QSet>
#include <QHash>
#include <QDoubleSpinBox>
#include <QDialogButtonBox>
#include <QToolBar>
#include <QMenuBar>
#include <QStatusBar>
#include <QLabel>
#include <QComboBox>
#include <QAction>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QShowEvent>
#include <QWheelEvent>
#include <QGraphicsSimpleTextItem>
#include <QtMath>
#include <algorithm>
#include <deque>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QCheckBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QPaintEvent>

static const double PI2 = 6.283185307179586;
// Banc vu de face : le pupitre (console + table + caisson des molettes) est au centre ;
// de la place est laissee de chaque cote, au sol, pour les charges et les transformateurs.
static const double kTableW = 3600, kTableH = 1380, kFloorY = 1300;
static const QPointF kBenchPos(700, 500);                // coin haut gauche du module « Pupitre »
static const QRectF kZoneTop(780, 20, 2040, 480);        // sur la tablette de la console : appareils de mesure
static const QRectF kZoneLeft(20, 340, 660, 950);        // a gauche du banc : charges
static const QRectF kZoneRight(2920, 340, 660, 950);     // a droite du banc : transformateurs
static const QRectF kZoneUnder(1130, 890, 1640, 400);    // sous la table, entre le caisson et le pied
static const QRectF kViewBench(640, 0, 2320, 1380);      // vue de depart : le pupitre et sa table

// =====================================================================================
//  Douille
// =====================================================================================
BenchSocket::BenchSocket(BenchModule *m, const QString &n, const QColor &c, QPointF pos)
    : QGraphicsEllipseItem(-9, -9, 18, 18, m), module(m), name(n), col(c)
{
    setPos(pos);
    setZValue(2);
    setToolTip(n);
}

void BenchSocket::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(QColor(30, 30, 30), 1.5));
    p->setBrush(col);
    p->drawEllipse(QPointF(0, 0), 9, 9);
    if (col == QColor(230, 200, 20)) {                 // PE : jaune / vert
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(40, 150, 60));
        p->drawRect(QRectF(-9, -2, 18, 4));
        p->setPen(QPen(QColor(30, 30, 30), 1.5));
        p->setBrush(Qt::NoBrush);
        p->drawEllipse(QPointF(0, 0), 9, 9);
    }
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(15, 15, 15));
    p->drawEllipse(QPointF(0, 0), 3.6, 3.6);
}

// =====================================================================================
//  Fil
// =====================================================================================
static const QColor kShuntColor(18, 18, 20);           // couleur reservee : fil dessine en cavalier (shunt rigide)

BenchWire::BenchWire(BenchSocket *a_, BenchSocket *b_, const QColor &col) : a(a_), b(b_)
{
    setPen(QPen(col, col == kShuntColor ? 8 : 4, Qt::SolidLine, col == kShuntColor ? Qt::FlatCap : Qt::RoundCap, Qt::MiterJoin));
    setZValue(10);
    setFlag(ItemIsSelectable);
    a->wires.push_back(this);
    b->wires.push_back(this);
    updatePath();
}

BenchWire::~BenchWire()
{
    { std::vector<BenchModule *> cs = clamps; clamps.clear(); for (BenchModule *m : cs) m->onWireRemoved(this); }
    for (BenchSocket *s : {a, b}) {
        auto &v = s->wires;
        v.erase(std::remove(v.begin(), v.end(), this), v.end());
    }
}

void BenchWire::updatePath()
{
    QPointF p1 = a->center(), p2 = b->center();
    if (pen().color() == kShuntColor) {                    // cavalier : petit pont rigide en U au-dessus des douilles
        const double up = 16;
        QPainterPath path(p1);
        const double top = std::min(p1.y(), p2.y()) - up;
        path.lineTo(p1.x(), top);
        path.lineTo(p2.x(), top);
        path.lineTo(p2);
        setPath(path);
        return;
    }
    double sag = 40 + 0.25 * QLineF(p1, p2).length();
    QPainterPath path(p1);
    path.cubicTo(p1 + QPointF(0, sag), p2 + QPointF(0, sag), p2);
    setPath(path);
}

QPainterPath BenchWire::shape() const
{
    QPainterPathStroker st; st.setWidth(14);
    return st.createStroke(path());
}

QRectF BenchWire::boundingRect() const { return QGraphicsPathItem::boundingRect().adjusted(-22, -22, 22, 22); }

void BenchWire::paint(QPainter *p, const QStyleOptionGraphicsItem *o, QWidget *w)
{
    QGraphicsPathItem::paint(p, o, w);
    if (clamped) {
        const QPointF m = path().pointAtPercent(0.5);
        p->setBrush(Qt::NoBrush);
        p->setPen(QPen(QColor(25, 25, 28), 9));
        p->drawEllipse(m, 11, 11);
        p->setPen(QPen(QColor(60, 190, 90), 4));
        p->drawEllipse(m, 11, 11);
    }
}

BenchJaw::BenchJaw(BenchModule *m, QPointF pos, double r) : QGraphicsEllipseItem(-r, -r, 2 * r, 2 * r, m), module(m)
{
    setPos(pos);
    setZValue(2);
    setToolTip(QCoreApplication::translate("Bench", "Anneau de la pince : cliquez dessus, puis cliquez sur un fil pour l'enserrer. Re-cliquez pour la retirer."));
}

void BenchJaw::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    const double r = rect().width() / 2;
    const bool on = module->clampedWire() != nullptr;
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(QColor(70, 72, 78), 3));
    p->drawEllipse(QPointF(0, 0), r, r);
    if (on) { p->setPen(QPen(QColor(60, 190, 90), 4)); p->drawEllipse(QPointF(0, 0), r - 5, r - 5); }
    else { p->setPen(QPen(QColor(200, 60, 60), 2, Qt::DashLine)); p->drawEllipse(QPointF(0, 0), r - 5, r - 5); }
}

// =====================================================================================
//  BenchModule
// =====================================================================================
BenchModule::BenchModule(const QString &t, int w_, int h_, const QColor &c) : title(t), w(w_), h(h_), body(c)
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setZValue(1);
}

BenchSocket *BenchModule::addSocket(const QString &name, const QColor &col, double x, double y)
{
    auto *s = new BenchSocket(this, name, col, QPointF(x, y));
    sockets.push_back(s);
    return s;
}

void BenchModule::paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *)
{
    p->setRenderHint(QPainter::Antialiasing);
    QColor border = !warn.isEmpty() ? QColor(210, 40, 40) : (isSelected() ? QColor(40, 110, 220) : QColor(70, 70, 70));
    p->setPen(QPen(border, !warn.isEmpty() || isSelected() ? 3 : 1.5));
    p->setBrush(body);
    {
        const QPainterPath bp = bodyPath();
        if (bp.isEmpty()) p->drawRoundedRect(QRectF(1, 1, w - 2, h - 2), 8, 8);
        else p->drawPath(bp);
    }

    QColor txt = body.lightness() < 120 ? QColor(240, 240, 240) : QColor(25, 25, 25);
    p->setPen(txt);
    QFont f = p->font(); f.setPointSize(9); f.setBold(true); p->setFont(f);
    p->drawText(QRectF(6, titleY(), w - 12, 18), Qt::AlignCenter, title);

    f.setBold(false); f.setPointSize(7); p->setFont(f);
    for (BenchSocket *s : sockets)
        p->drawText(QRectF(s->pos().x() - 24, s->pos().y() + 11, 48, 12), Qt::AlignCenter, s->name);

    paintExtra(p);

    if (!warn.isEmpty()) {
        f.setBold(true); f.setPointSize(8); p->setFont(f);
        p->setPen(QColor(210, 40, 40));
        p->drawText(QRectF(4, warnY(), w - 8, 14), Qt::AlignCenter, warn);
    }
}

QVariant BenchModule::itemChange(GraphicsItemChange c, const QVariant &v)
{
    if (c == ItemPositionChange) {                      // aimantation sur une grille de 10
        const QPointF p = v.toPointF();
        return QPointF(qRound(p.x() / 10.0) * 10, qRound(p.y() / 10.0) * 10);
    }
    if (c == ItemPositionHasChanged)
        for (BenchSocket *s : sockets)
            for (BenchWire *wi : s->wires) wi->updatePath();
    return QGraphicsItem::itemChange(c, v);
}

void BenchModule::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *)
{
    const QString plate = plateHtml();
    const bool form_ = !params.empty() && !plateOnly;
    if (plate.isEmpty() && !form_) return;
    QDialog d;
    d.setWindowTitle(plate.isEmpty() ? title : QCoreApplication::translate("Bench", "Plaque signaletique - ") + title);
    auto *lay = new QVBoxLayout(&d);
    QPixmap pm = platePixmap();
    if (!pm.isNull()) {                                 // dessin des plaques et des couplages
        if (const QScreen *sc = QGuiApplication::primaryScreen()) {       // petit ecran : on reduit le dessin
            const int avail = sc->availableGeometry().height() - 300;
            if (avail > 200 && pm.height() > avail) pm = pm.scaledToHeight(avail, Qt::SmoothTransformation);
        }
        auto *pic = new QLabel;
        pic->setPixmap(pm);
        pic->setAlignment(Qt::AlignCenter);
        lay->addWidget(pic);
    }
    if (!plate.isEmpty()) {                             // plaque signaletique, couplages
        auto *lab = new QLabel(plate);
        lab->setTextFormat(Qt::RichText);
        lab->setWordWrap(true);
        lab->setStyleSheet(QStringLiteral("QLabel { background:#1c1c1e; color:#f2f2f2; padding:12px; border:2px solid #c8c8c8; }"));
        lay->addWidget(lab);
    }
    auto *form = new QFormLayout;
    lay->addLayout(form);
    std::vector<QDoubleSpinBox *> boxes;
    if (form_)
        for (const BenchParam &pr : params) {
            auto *sb = new QDoubleSpinBox;
            sb->setDecimals(pr.decimals);
            sb->setRange(pr.min, pr.max);
            sb->setSingleStep(pr.step);
            sb->setValue(pr.value);
            if (!pr.unit.isEmpty()) sb->setSuffix(" " + pr.unit);
            form->addRow(pr.name, sb);
            boxes.push_back(sb);
        }
    auto *bb = new QDialogButtonBox(form_ ? QDialogButtonBox::Ok | QDialogButtonBox::Cancel : QDialogButtonBox::Close);
    lay->addWidget(bb);
    QObject::connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted || !form_) return;
    for (size_t i = 0; i < params.size(); ++i) params[i].value = boxes[i]->value();
    update();
    if (changed) changed();
}

void BenchModule::wheelEvent(QGraphicsSceneWheelEvent *e)
{
    if (wheelParam < 0 || wheelParam >= (int)params.size()) { e->ignore(); return; }
    BenchParam &p = params[wheelParam];
    p.value = qBound(p.min, p.value + (e->delta() > 0 ? p.step : -p.step), p.max);
    update();
    if (changed) changed();
    e->accept();
}

void BenchView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        const double f = e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15;
        setTransformationAnchor(AnchorUnderMouse);
        scale(f, f);
        e->accept();
        return;
    }
    QGraphicsView::wheelEvent(e);
}

// =====================================================================================
//  Scene
// =====================================================================================
BenchSocket *BenchScene::socketAt(QPointF p) const
{
    for (QGraphicsItem *it : items(p))
        if (auto *s = dynamic_cast<BenchSocket *>(it)) return s;
    return nullptr;
}

void BenchScene::mousePressEvent(QGraphicsSceneMouseEvent *e)
{
    if (e->button() == Qt::LeftButton) {
        if (pendingClamp) {
            BenchModule *pc = pendingClamp;
            pendingClamp = nullptr;
            for (QGraphicsItem *it : items(e->scenePos()))
                if (auto *w = dynamic_cast<BenchWire *>(it)) {
                    pc->clampTo(w);
                    if (onHint) onHint(QCoreApplication::translate("Bench", "Pince posee sur le fil."));
                    if (onClampChanged) onClampChanged();
                    e->accept();
                    return;
                }
            if (onHint) onHint(QCoreApplication::translate("Bench", "Pose de la pince annulee."));
        }
        for (QGraphicsItem *it : items(e->scenePos()))
            if (auto *j = dynamic_cast<BenchJaw *>(it)) {
                BenchModule *m = j->module;
                if (m->clampedWire()) { m->clampTo(nullptr); if (onClampChanged) onClampChanged(); }
                else { pendingClamp = m; if (onHint) onHint(QCoreApplication::translate("Bench", "Cliquez maintenant sur le fil a enserrer.")); }
                j->update();
                e->accept();
                return;
            }
        if (BenchSocket *s = socketAt(e->scenePos())) {
            from = s;
            temp = addLine(QLineF(s->center(), e->scenePos()), QPen(QColor(90, 90, 90), 3, Qt::DashLine));
            temp->setZValue(20);
            e->accept();
            return;
        }
    } else if (e->button() == Qt::RightButton) {
        for (QGraphicsItem *it : items(e->scenePos()))
            if (auto *w = dynamic_cast<BenchWire *>(it)) { if (onDeleteWire) onDeleteWire(w); e->accept(); return; }
    }
    QGraphicsScene::mousePressEvent(e);
}

void BenchScene::mouseMoveEvent(QGraphicsSceneMouseEvent *e)
{
    if (from && temp) { temp->setLine(QLineF(from->center(), e->scenePos())); return; }
    QGraphicsScene::mouseMoveEvent(e);
}

void BenchScene::mouseReleaseEvent(QGraphicsSceneMouseEvent *e)
{
    if (from) {
        BenchSocket *to = socketAt(e->scenePos());
        BenchSocket *f = from;
        from = nullptr;
        if (temp) { removeItem(temp); delete temp; temp = nullptr; }
        if (to && to != f && onConnect) onConnect(f, to);
        return;
    }
    QGraphicsScene::mouseReleaseEvent(e);
}

void BenchScene::keyPressEvent(QKeyEvent *e)
{
    if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && onDeleteSelection) {
        onDeleteSelection();
        return;
    }
    QGraphicsScene::keyPressEvent(e);
}

// =====================================================================================
//  Modules concrets
// =====================================================================================
namespace {

const QColor cRed(190, 30, 35), cBlack(35, 35, 38), cBlue(40, 90, 200), cPE(230, 200, 20), cBrown(120, 70, 35);

QString fmt(double x, int d = 2) { return QString::number(x, 'f', d); }

// ---- Pupitre : console d'alimentation du banc, table et caisson des autotransformateurs -------------------
// De gauche a droite, comme sur le banc reel : prises PC 230 V, sortie variable monophasee (0-250 V AC ou DC),
// sectionneur, marche / arret general et arret d'urgence, sortie fixe TRI 400 V + N, sortie variable triphasee
// (0-430 V AC ou 0-270 V DC), prises PC 230 V. Sous la table : grande molette = variable triphase,
// petite molette = variable monophase.
class Pupitre : public BenchModule {
public:
    enum { PSect, PAu, PTri, PMono, PGen, PFix, PVarM, PVarT, PSelM, PSelT };
    enum Ctl { CNone, CSect, CAu, CGenOn, CGenOff, CFixOn, CFixOff, CVmOn, CVmOff, CVtOn, CVtOff, CSelM, CSelT, CDialT, CDialM };
    static constexpr double OX = 60, CW = 2080, CH = 320;         // console : origine, largeur, hauteur

    Pupitre() : BenchModule(QCoreApplication::translate("Bench", "Pupitre d'alimentation"), 2200, 812, QColor(203, 204, 206)) {
        instrument = true;
        setZValue(0.5);                              // les autres modules passent toujours devant
        setFlag(ItemIsMovable, false);               // le pupitre est fixe : c'est le meuble du banc
        setAcceptHoverEvents(true);
        const double y = 222;
        // sortie fixe TRI 400 V + N (les 5 premieres douilles, dans l'ordre de l'ancien pupitre)
        fPe = addSocket("PE", cPE, OX + 1047, y);  fN = addSocket("N", cBlue, OX + 1091, y);
        for (int k = 0; k < 3; ++k) fP[k] = addSocket(QStringLiteral("PH%1").arg(k + 1), cRed, OX + 1135 + 44 * k, y);
        // variable monophase : 0-250 V AC puis 0-250 V DC
        mPe = addSocket("PE", cPE, OX + 256, y);  mN = addSocket("N", cBlue, OX + 300, y);  mP = addSocket("PH1", cRed, OX + 344, y);
        mPlus = addSocket("+", cRed, OX + 635, y);  mMinus = addSocket("-", cBlue, OX + 685, y);
        // variable triphase : 0-430 V AC puis 0-270 V DC
        tPe = addSocket("PE", cPE, OX + 1287, y);  tN = addSocket("N", cBlue, OX + 1331, y);
        for (int k = 0; k < 3; ++k) tP[k] = addSocket(QStringLiteral("PH%1").arg(k + 1), cRed, OX + 1375 + 44 * k, y);
        tPlus = addSocket("+", cRed, OX + 1755, y);  tMinus = addSocket("-", cBlue, OX + 1805, y);

        params = { {QCoreApplication::translate("Bench", "Sectionneur general (1 = ferme)"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Arret d'urgence (1 = enfonce)"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Molette du variable triphase"), "%", 0, 100, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Molette du variable monophase"), "%", 0, 100, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "General en marche"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "TRI 400 V + N en marche"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Variable monophase en marche"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Variable triphase en marche"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Selecteur du variable monophase (0 = AC, 1 = DC)"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Selecteur du variable triphase (0 = AC, 1 = DC)"), "", 0, 1, 0, 1, 0} };

        auto zone = [this](Ctl c, double cx, double cy, double r, const QString &tip) {
            zones.push_back({c, QRectF(OX + cx - r, cy - r, 2 * r, 2 * r), tip});
        };
        zone(CSect, 832, 192, 44, QCoreApplication::translate("Bench", "Sectionneur general : cliquer pour le fermer ou l'ouvrir. C'est la premiere manoeuvre de mise en service."));
        zone(CAu, 960, 234, 38, QCoreApplication::translate("Bench", "Arret d'urgence a cle : cliquer pour l'enfoncer (tout s'arrete), cliquer de nouveau pour le deverrouiller."));
        zone(CGenOn, 925, 108, 20, QCoreApplication::translate("Bench", "MARCHE general : met le pupitre sous tension (sectionneur ferme, arret d'urgence relache)."));
        zone(CGenOff, 995, 108, 20, QCoreApplication::translate("Bench", "ARRET general : coupe toutes les sorties."));
        zone(CFixOn, 1075, 108, 20, QCoreApplication::translate("Bench", "MARCHE (cle) de la sortie fixe TRI 400 V + N."));
        zone(CFixOff, 1195, 108, 20, QCoreApplication::translate("Bench", "ARRET de la sortie fixe TRI 400 V + N."));
        zone(CVmOn, 440, 108, 20, QCoreApplication::translate("Bench", "MARCHE du variable monophase (reglage : petite molette sous la table)."));
        zone(CVmOff, 510, 108, 20, QCoreApplication::translate("Bench", "ARRET du variable monophase."));
        zone(CSelM, 475, 222, 20, QCoreApplication::translate("Bench", "Commutateur AC / DC du variable monophase : sortie 0-250 V AC (PH1 - N) ou 0-250 V DC (+ / -)."));
        zone(CVtOn, 1520, 108, 20, QCoreApplication::translate("Bench", "MARCHE (cle) du variable triphase (reglage : grande molette sous la table)."));
        zone(CVtOff, 1640, 108, 20, QCoreApplication::translate("Bench", "ARRET du variable triphase."));
        zone(CSelT, 1580, 222, 20, QCoreApplication::translate("Bench", "Commutateur AC / DC du variable triphase : sortie 0-430 V AC ou 0-270 V DC (+ / -)."));
    }

    // ---------------------------------------------------------------- etat
    bool on(int i) const { return params[i].value > 0.5; }
    void set(int i, bool v) { params[i].value = v ? 1 : 0; }
    bool powered() const { return on(PSect) && !on(PAu); }
    void normalize() {                               // un arret en amont fait tomber tout ce qui est en aval
        if (!powered()) set(PGen, false);
        if (!on(PGen)) { set(PFix, false); set(PVarM, false); set(PVarT, false); }
    }
    double kT() const { return params[PTri].value / 100.0; }
    double kM() const { return params[PMono].value / 100.0; }

    bool isSupply() const override { return true; }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        l.push_back({fN, mN}); l.push_back({fN, tN});            // neutre commun
        l.push_back({fPe, mPe}); l.push_back({fPe, tPe});        // terre commune
    }
    void sources(std::vector<BenchSrc> &s) override {
        normalize();
        const double a3 = PI2 / 3;
        if (on(PFix))
            for (int k = 0; k < 3; ++k) s.push_back({fP[k], fN, std::polar(230.0, -a3 * k)});
        if (on(PVarT)) {
            if (!on(PSelT)) for (int k = 0; k < 3; ++k) s.push_back({tP[k], tN, std::polar(430.0 / std::sqrt(3.0) * kT(), -a3 * k)});
            else s.push_back({tPlus, tMinus, bcplx(0, 0), 270.0 * kT()});
        }
        if (on(PVarM)) {
            if (!on(PSelM)) s.push_back({mP, mN, std::polar(250.0 * kM(), 0.0)});
            else s.push_back({mPlus, mMinus, bcplx(0, 0), 250.0 * kM()});
        }
    }
    void post(const BenchSolution &sol) override {
        vMac = std::abs(sol.at(mP) - sol.at(mN));          iMac = std::abs(sol.iinAt(mP));
        vMdc = std::abs(sol.dcAt(mPlus) - sol.dcAt(mMinus)); iMdc = std::abs(sol.iinDcAt(mPlus));
        vTac = std::abs(sol.at(tP[0]) - sol.at(tP[1]));
        iTac = std::max({std::abs(sol.iinAt(tP[0])), std::abs(sol.iinAt(tP[1])), std::abs(sol.iinAt(tP[2]))});
        vTdc = std::abs(sol.dcAt(tPlus) - sol.dcAt(tMinus)); iTdc = std::abs(sol.iinDcAt(tPlus));
        QStringList w;
        if (iMac > 5.05) w << QCoreApplication::translate("Bench", "SURCHARGE 0-250 V AC (%1 A > 5 A)").arg(fmt(iMac, 1));
        if (iMdc > 5.05) w << QCoreApplication::translate("Bench", "SURCHARGE 0-250 V DC (%1 A > 5 A)").arg(fmt(iMdc, 1));
        if (iTac > 10.1) w << QCoreApplication::translate("Bench", "SURCHARGE 0-430 V AC (%1 A > 10 A)").arg(fmt(iTac, 1));
        if (iTdc > 20.2) w << QCoreApplication::translate("Bench", "SURCHARGE 0-270 V DC (%1 A > 20 A)").arg(fmt(iTdc, 1));
        if (!note.isEmpty()) w << note;
        warn = w.join("  -  ");
    }

    // ---------------------------------------------------------------- manoeuvres
    QPointF dialC(bool tri) const { return tri ? QPointF(240, 506) : QPointF(240, 700); }
    double dialR(bool tri) const { return tri ? 82 : 52; }
    Ctl hit(QPointF p, QString *tip = nullptr) const {
        for (bool tri : {true, false})
            if (QLineF(p, dialC(tri)).length() <= dialR(tri) + 6) {
                if (tip) *tip = tri ? QCoreApplication::translate("Bench", "Grande molette : variable TRIPHASE (%1 %). Molette de la souris ou glisser pour tourner.").arg(fmt(params[PTri].value, 0))
                                    : QCoreApplication::translate("Bench", "Petite molette : variable MONOPHASE (%1 %). Molette de la souris ou glisser pour tourner.").arg(fmt(params[PMono].value, 0));
                return tri ? CDialT : CDialM;
            }
        for (const Zone &z : zones)
            if (z.r.contains(p)) { if (tip) *tip = z.tip; return z.c; }
        return CNone;
    }
    void act(Ctl c) {
        note.clear();
        auto need = [this](bool ok, const QString &why) { if (!ok) note = why; return ok; };
        switch (c) {
        case CSect: set(PSect, !on(PSect)); break;
        case CAu: set(PAu, !on(PAu)); break;
        case CGenOn:
            if (need(on(PSect), QCoreApplication::translate("Bench", "Fermer d'abord le sectionneur general"))
                && need(!on(PAu), QCoreApplication::translate("Bench", "Deverrouiller l'arret d'urgence avant la mise en marche")))
                set(PGen, true);
            break;
        case CGenOff: set(PGen, false); break;
        case CFixOn: if (need(on(PGen), QCoreApplication::translate("Bench", "Appuyer d'abord sur MARCHE general"))) set(PFix, true); break;
        case CFixOff: set(PFix, false); break;
        case CVmOn: if (need(on(PGen), QCoreApplication::translate("Bench", "Appuyer d'abord sur MARCHE general"))) set(PVarM, true); break;
        case CVmOff: set(PVarM, false); break;
        case CVtOn: if (need(on(PGen), QCoreApplication::translate("Bench", "Appuyer d'abord sur MARCHE general"))) set(PVarT, true); break;
        case CVtOff: set(PVarT, false); break;
        case CSelM: set(PSelM, !on(PSelM)); break;
        case CSelT: set(PSelT, !on(PSelT)); break;
        default: break;
        }
        normalize();
        update();
        if (changed) changed();
    }
    void turn(bool tri, QPointF p) {                 // la molette suit le pointeur (0 % en bas a gauche, 100 % en bas a droite)
        const QPointF d = p - dialC(tri);
        double a = qRadiansToDegrees(std::atan2(d.x(), -d.y()));
        a = qBound(-150.0, a, 150.0);
        params[tri ? PTri : PMono].value = qRound((a + 150.0) / 3.0);
        note.clear();
        update();
        if (changed) changed();
    }

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        const Ctl c = e->button() == Qt::LeftButton ? hit(e->pos()) : CNone;
        if (c == CDialT || c == CDialM) { drag = c; turn(c == CDialT, e->pos()); e->accept(); return; }
        if (c != CNone) { act(c); e->accept(); return; }
        BenchModule::mousePressEvent(e);
    }
    void mouseMoveEvent(QGraphicsSceneMouseEvent *e) override {
        if (drag != CNone) { turn(drag == CDialT, e->pos()); e->accept(); return; }
        BenchModule::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e) override {
        if (drag != CNone) { drag = CNone; e->accept(); return; }
        BenchModule::mouseReleaseEvent(e);
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {      // un double-clic reste une manoeuvre, pas une fenetre
        const Ctl c = hit(e->pos());
        if (c != CNone && c != CDialT && c != CDialM) act(c);
        e->accept();
    }
    void wheelEvent(QGraphicsSceneWheelEvent *e) override {
        const Ctl c = hit(e->pos());
        if (c != CDialT && c != CDialM) { e->ignore(); return; }
        BenchParam &p = params[c == CDialT ? PTri : PMono];
        const double step = (e->modifiers() & Qt::ShiftModifier) ? 5 : 1;
        p.value = qBound(0.0, p.value + (e->delta() > 0 ? step : -step), 100.0);
        note.clear();
        update();
        if (changed) changed();
        e->accept();
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override {
        QString tip;
        hit(e->pos(), &tip);
        setToolTip(tip);
        setCursor(tip.isEmpty() ? Qt::ArrowCursor : Qt::PointingHandCursor);
    }

public:
    QPainterPath bodyPath() const override {         // zones cliquables : console, plateau, caisson, pied
        QPainterPath b;
        b.addRect(QRectF(OX, 0, CW, CH));
        b.addRect(QRectF(0, CH, w, 56));
        b.addRect(QRectF(70, CH + 56, 340, 424));
        b.addRect(QRectF(w - 110, CH + 56, 50, 424));
        return b;
    }

    // ---------------------------------------------------------------- dessin
    static void px(QPainter *p, int size, bool bold = true) { QFont f = p->font(); f.setPixelSize(size); f.setBold(bold); p->setFont(f); }
    static void plate(QPainter *p, double cx, double cy, const QString &t, bool red = false, int size = 9) {
        px(p, size);
        const QStringList lines = t.split('\n');
        double tw = 0;
        for (const QString &l : lines) tw = std::max(tw, (double)QFontMetricsF(p->font()).horizontalAdvance(l));
        const QRectF r(cx - tw / 2 - 9, cy - 4 - 5.5 * lines.size(), tw + 18, 8 + 11.0 * lines.size());
        p->setPen(QPen(QColor(235, 235, 235), 1));
        p->setBrush(red ? QColor(205, 40, 45) : QColor(22, 22, 24));
        p->drawRect(r);
        p->setPen(Qt::white);
        p->drawText(r, Qt::AlignCenter, t);
    }
    static void bezel(QPainter *p, double cx, double cy) {
        p->setPen(QPen(QColor(20, 20, 22), 1));
        p->setBrush(QColor(58, 60, 66));
        p->drawRect(QRectF(cx - 19, cy - 19, 38, 38));
    }
    static void lamp(QPainter *p, double cx, double cy, bool lit, bool label = true) {     // voyant « EN SERVICE »
        if (label) plate(p, cx, cy - 34, QCoreApplication::translate("Bench", "EN\nSERVICE"), false, 7);
        bezel(p, cx, cy);
        if (lit) { p->setPen(Qt::NoPen); p->setBrush(QColor(60, 255, 190, 70)); p->drawEllipse(QPointF(cx, cy), 25, 25); }
        p->setPen(QPen(QColor(15, 60, 50), 1.5));
        p->setBrush(lit ? QColor(40, 235, 170) : QColor(0, 120, 95));
        p->drawEllipse(QPointF(cx, cy), 15, 15);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(255, 255, 255, lit ? 150 : 50));
        p->drawEllipse(QPointF(cx - 5, cy - 5), 5, 4);
    }
    static void pushOn(QPainter *p, double cx, double cy, bool lit) {       // poussoir lumineux vert « MARCHE »
        plate(p, cx, cy - 31, QCoreApplication::translate("Bench", "MARCHE"), false, 8);
        bezel(p, cx, cy);
        p->setPen(QPen(QColor(200, 205, 210), 3));
        p->setBrush(lit ? QColor(40, 235, 170) : QColor(0, 140, 105));
        p->drawEllipse(QPointF(cx, cy), 14, 14);
    }
    static void pushOff(QPainter *p, double cx, double cy) {                // poussoir rouge « ARRET »
        plate(p, cx, cy - 31, QCoreApplication::translate("Bench", "ARRET"), true, 8);
        bezel(p, cx, cy);
        p->setPen(QPen(QColor(120, 20, 22), 1.5));
        p->setBrush(QColor(230, 62, 62));
        p->drawEllipse(QPointF(cx, cy), 16, 16);
    }
    static void keySwitch(QPainter *p, double cx, double cy, bool turned) { // bouton a cle « MARCHE »
        plate(p, cx, cy - 31, QCoreApplication::translate("Bench", "MARCHE"), false, 8);
        bezel(p, cx, cy);
        p->setPen(QPen(QColor(205, 208, 212), 3));
        p->setBrush(QColor(20, 20, 22));
        p->drawEllipse(QPointF(cx, cy), 15, 15);
        p->save();
        p->translate(cx, cy);
        p->rotate(turned ? 45 : -35);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(190, 192, 196));
        p->drawEllipse(QPointF(0, 0), 7, 7);
        p->setBrush(QColor(15, 15, 17));
        p->drawRoundedRect(QRectF(-3, -17, 6, 24), 2, 2);
        p->setBrush(Qt::white);
        p->drawRect(QRectF(-1, -15, 2, 7));
        p->restore();
    }
    static void selector(QPainter *p, double cx, double cy, bool dc) {      // commutateur AC / DC
        plate(p, cx, cy - 31, QStringLiteral("AC      DC"), false, 8);
        p->setPen(QPen(QColor(200, 203, 208), 3));
        p->setBrush(QColor(20, 20, 22));
        p->drawEllipse(QPointF(cx, cy), 16, 16);
        p->save();
        p->translate(cx, cy);
        p->rotate(dc ? 40 : -40);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(12, 12, 14));
        p->drawRoundedRect(QRectF(-5, -20, 10, 40), 4, 4);
        p->setBrush(Qt::white);
        p->drawRect(QRectF(-1.2, -18, 2.4, 16));
        p->restore();
    }
    // appareil a cadre mobile : aiguille pivotant en bas a droite, de l'horizontale (0) a la verticale (pleine echelle)
    static void meter(QPainter *p, double x, double y, const QString &letter, double max, double major, double value) {
        const QRectF r(OX + x, y, 80, 80);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(18, 18, 20));
        p->drawRect(r);
        p->setBrush(QColor(246, 246, 240));
        p->drawRect(r.adjusted(6, 6, -6, -6));
        const QPointF c(r.right() - 16, r.bottom() - 16);
        const double R = 54;
        auto pt = [&](double frac, double rad) { const double a = (180.0 - 90.0 * frac) * 3.14159265 / 180.0; return QPointF(c.x() + rad * std::cos(a), c.y() - rad * std::sin(a)); };
        p->setPen(QPen(QColor(20, 20, 20), 1));
        px(p, 8, false);
        const int n = qRound(max / (major / 5.0));
        for (int i = 0; i <= n; ++i) {
            const double v = i * major / 5.0, f = v / max;
            const bool big = (i % 5) == 0;
            p->drawLine(pt(f, R), pt(f, R - (big ? 7 : 4)));
            if (big && v > 0) {
                const QPointF t = pt(f, R - 15);
                p->drawText(QRectF(t.x() - 14, t.y() - 6, 28, 12), Qt::AlignCenter, QString::number(v, 'f', 0));
            }
        }
        px(p, 14);
        p->drawText(QRectF(r.left() + 9, r.top() + 7, 20, 18), Qt::AlignLeft | Qt::AlignVCenter, letter);
        p->setPen(QPen(QColor(15, 15, 15), 2));
        p->drawLine(pt(std::min(value / max, 1.04), 10), pt(std::min(value / max, 1.04), R - 2));
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(238, 234, 214));
        p->drawRect(QRectF(r.right() - 36, r.bottom() - 34, 30, 28));
        p->setBrush(QColor(20, 20, 20));
        p->drawEllipse(c, 4.5, 4.5);
    }
    static void outlet(QPainter *p, double x, double y) {                    // double prise 2P + T
        p->setPen(QPen(QColor(150, 150, 150), 1));
        p->setBrush(QColor(250, 250, 250));
        p->drawRoundedRect(QRectF(OX + x, y, 130, 62), 3, 3);
        for (int k = 0; k < 2; ++k) {
            const QPointF c(OX + x + 34 + 62 * k, y + 31);
            p->setPen(QPen(QColor(205, 205, 205), 1));
            p->setBrush(QColor(238, 238, 238));
            p->drawEllipse(c, 24, 24);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(25, 25, 25));
            p->drawEllipse(c + QPointF(-9, -6), 3, 3);
            p->drawEllipse(c + QPointF(7, 10), 3, 3);
            p->setPen(QPen(QColor(150, 150, 150), 3, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(c + QPointF(4, -6), c + QPointF(12, -9));
        }
    }
    void dial(QPainter *p, bool tri) const {
        const QPointF c = dialC(tri);
        const double R = dialR(tri), v = params[tri ? PTri : PMono].value;
        auto pt = [&](double deg, double rad) { const double a = deg * 3.14159265 / 180.0; return QPointF(c.x() + rad * std::sin(a), c.y() - rad * std::cos(a)); };
        p->setPen(QPen(QColor(10, 10, 10), 2));
        p->setBrush(QColor(24, 24, 26));
        p->drawEllipse(c, R, R);
        px(p, tri ? 9 : 7, false);
        for (int i = 0; i <= 50; ++i) {
            const double a = -150 + 6.0 * i;
            p->setPen(QPen(QColor(235, 235, 235), (i % 5) == 0 ? 1.6 : 0.8));
            p->drawLine(pt(a, R - 3), pt(a, R - ((i % 5) == 0 ? 11 : 7)));
            if ((i % 10) == 0) {
                const QPointF t = pt(a, R - 20);
                p->drawText(QRectF(t.x() - 12, t.y() - 6, 24, 12), Qt::AlignCenter, QString::number(i * 2));
            }
        }
        const double a = -150 + 3.0 * v, rk = R * 0.52;
        p->setPen(QPen(QColor(5, 5, 5), 2));
        p->setBrush(QColor(42, 42, 46));
        p->drawEllipse(c, rk, rk);
        p->setBrush(QColor(30, 30, 33));
        p->drawEllipse(c, rk * 0.62, rk * 0.62);
        p->setPen(QPen(Qt::white, tri ? 4 : 3, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(pt(a, rk * 0.25), pt(a, rk - 3));                          // repere du bouton
        p->setPen(Qt::NoPen);
        p->setBrush(Qt::white);
        QPolygonF idx;
        idx << pt(a, rk + R * 0.15) << pt(a - 10, rk - 1) << pt(a + 10, rk - 1);
        p->drawPolygon(idx);
        p->setPen(QColor(70, 72, 78));
        px(p, 11);
        p->drawText(QRectF(c.x() - 150, c.y() + R + 6, 300, 16), Qt::AlignCenter,
                    tri ? QCoreApplication::translate("Bench", "VARIABLE TRIPHASE : %1 %").arg(fmt(v, 0)) : QCoreApplication::translate("Bench", "VARIABLE MONOPHASE : %1 %").arg(fmt(v, 0)));
    }
    static void earth(QPainter *p, double cx, double cy) {
        p->setPen(QPen(Qt::white, 1.4));
        p->drawLine(QPointF(cx, cy - 5), QPointF(cx, cy - 1));
        p->drawLine(QPointF(cx - 7, cy - 1), QPointF(cx + 7, cy - 1));
        p->drawLine(QPointF(cx - 4.5, cy + 2), QPointF(cx + 4.5, cy + 2));
        p->drawLine(QPointF(cx - 2, cy + 5), QPointF(cx + 2, cy + 5));
    }

    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override {
        p->setRenderHint(QPainter::Antialiasing);
        const QColor frame(84, 86, 94), face(203, 204, 206), steel(196, 200, 204), dark(52, 54, 60);

        // ---- table : plateau, bandeau perfore, caisson des autotransformateurs, pied, traverse
        const double ty = CH;
        p->setPen(QPen(QColor(120, 122, 126), 1));
        p->setBrush(dark);
        p->drawRect(QRectF(410, ty + 300, w - 520, 26));                       // traverse
        p->setBrush(steel);
        p->drawRect(QRectF(w - 110, ty + 56, 50, 424));                        // pied droit
        p->drawRect(QRectF(70, ty + 56, 340, 424));                            // caisson
        p->setBrush(dark);
        p->drawRect(QRectF(30, ty + 26, w - 60, 30));                          // bandeau
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(225, 226, 228));
        for (double x = 110; x < w - 80; x += 130) p->drawEllipse(QPointF(x, ty + 41), 5, 5);
        p->setPen(QPen(QColor(20, 20, 22), 1));
        p->setBrush(QColor(240, 238, 230));
        p->drawRect(QRectF(0, ty, w, 20));                                     // plateau
        p->setBrush(QColor(20, 20, 22));
        p->drawRect(QRectF(0, ty + 20, w, 6));                                 // chant noir
        dial(p, true);
        dial(p, false);

        // ---- console
        p->setPen(QPen(isSelected() ? QColor(40, 110, 220) : QColor(40, 40, 44), isSelected() ? 3 : 1));
        p->setBrush(frame);
        p->drawRect(QRectF(OX, 0, CW, CH));
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(34, 34, 38));
        p->drawRect(QRectF(OX - 6, 0, CW + 12, 34));                           // tablette noire (dessus : appareils de mesure)
        p->setBrush(face);
        p->drawRect(QRectF(OX + 20, 50, CW - 40, CH - 68));

        const bool gen = on(PGen);
        // A - prises PC 230 V (gauche)
        lamp(p, OX + 115, 108, gen);
        plate(p, OX + 115, 160, QStringLiteral("PC 230V"));
        outlet(p, 50, 186);
        // B - variable monophase, alternatif
        meter(p, 215, 70, "V", 250, 100, vMac);
        meter(p, 305, 70, "A", 5, 2, iMac);
        plate(p, OX + 300, 165, QStringLiteral("0-250V AC"));
        // C - commandes du variable monophase
        pushOn(p, OX + 440, 108, on(PVarM));
        pushOff(p, OX + 510, 108);
        plate(p, OX + 475, 150, QCoreApplication::translate("Bench", "VARIABLE"));
        lamp(p, OX + 420, 222, on(PVarM) && !on(PSelM));
        selector(p, OX + 475, 222, on(PSelM));
        lamp(p, OX + 530, 222, on(PVarM) && on(PSelM));
        // D - variable monophase, continu
        meter(p, 575, 70, "V", 250, 100, vMdc);
        meter(p, 665, 70, "A", 5, 2, iMdc);
        plate(p, OX + 660, 165, QStringLiteral("0-250V DC"));
        plate(p, OX + 660, 276, QCoreApplication::translate("Bench", "NE RACCORDER\nQU'UN SEUL APPAREIL"), false, 8);
        // E - sectionneur general
        {
            const QPointF c(OX + 832, 192);
            p->setPen(QPen(QColor(20, 20, 20), 3));
            p->setBrush(QColor(250, 215, 30));
            p->drawRoundedRect(QRectF(c.x() - 42, c.y() - 42, 84, 84), 4, 4);
            p->setPen(QPen(QColor(20, 20, 20), 1.5));
            px(p, 10);
            p->drawText(QRectF(c.x() - 40, c.y() - 41, 20, 14), Qt::AlignCenter, "O");
            p->drawText(QRectF(c.x() + 20, c.y() - 41, 20, 14), Qt::AlignCenter, "I");
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(225, 60, 60));
            p->drawEllipse(c, 30, 30);
            p->save();
            p->translate(c);
            p->rotate(on(PSect) ? 45 : -45);
            p->setBrush(QColor(200, 45, 48));
            p->drawRoundedRect(QRectF(-9, -40, 18, 62), 6, 6);
            p->setBrush(QColor(245, 245, 240));
            p->drawRoundedRect(QRectF(-4, -38, 8, 34), 2, 2);
            p->restore();
        }
        // F - marche / arret general, arret d'urgence
        pushOn(p, OX + 925, 108, gen);
        pushOff(p, OX + 995, 108);
        plate(p, OX + 960, 150, QCoreApplication::translate("Bench", "GENERAL"));
        {
            const QPointF c(OX + 960, 234);
            p->setPen(QPen(QColor(150, 120, 0), 1));
            p->setBrush(QColor(250, 215, 30));
            p->drawEllipse(c, 37, 37);
            px(p, 9);
            p->setPen(QColor(20, 20, 20));
            p->drawText(QRectF(c.x() - 37, c.y() - 36, 74, 13), Qt::AlignCenter, QCoreApplication::translate("Bench", "ARRET"));
            const double rr = on(PAu) ? 21 : 25;
            p->setPen(QPen(QColor(120, 20, 22), 1.5));
            p->setBrush(on(PAu) ? QColor(190, 40, 44) : QColor(232, 66, 66));
            p->drawEllipse(c + QPointF(0, 4), rr, rr);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(200, 202, 206));
            p->drawEllipse(c + QPointF(0, 4), 7, 7);
            p->setBrush(QColor(30, 30, 30));
            p->save();
            p->translate(c + QPointF(0, 4));
            p->rotate(on(PAu) ? 90 : 0);
            p->drawRect(QRectF(-1.2, -5, 2.4, 10));
            p->restore();
        }
        // G - sortie fixe TRI 400 V + N
        keySwitch(p, OX + 1075, 108, on(PFix));
        lamp(p, OX + 1135, 108, on(PFix));
        pushOff(p, OX + 1195, 108);
        plate(p, OX + 1135, 160, QStringLiteral("TRI 400V+N"));
        // H - variable triphase, alternatif
        meter(p, 1290, 70, "V", 500, 200, vTac);
        meter(p, 1380, 70, "A", 10, 5, iTac);
        plate(p, OX + 1375, 165, QStringLiteral("0-430V AC"));
        // I - commandes du variable triphase
        keySwitch(p, OX + 1520, 108, on(PVarT));
        lamp(p, OX + 1580, 108, on(PVarT));
        pushOff(p, OX + 1640, 108);
        plate(p, OX + 1580, 150, QCoreApplication::translate("Bench", "VARIABLE"));
        lamp(p, OX + 1525, 222, on(PVarT) && !on(PSelT));
        selector(p, OX + 1580, 222, on(PSelT));
        lamp(p, OX + 1635, 222, on(PVarT) && on(PSelT));
        // J - variable triphase, continu
        meter(p, 1695, 70, "V", 300, 100, vTdc);
        meter(p, 1785, 70, "A", 20, 5, iTdc);
        plate(p, OX + 1780, 165, QStringLiteral("0-270V DC"));
        plate(p, OX + 1780, 276, QCoreApplication::translate("Bench", "NE RACCORDER\nQU'UN SEUL APPAREIL"), false, 8);
        // K - prises PC 230 V (droite)
        plate(p, OX + 1975, 160, QStringLiteral("PC 230V"));
        outlet(p, 1910, 186);

        // etiquettes des douilles
        for (BenchSocket *s : sockets) {
            const QPointF c = s->pos() + QPointF(0, 26);
            if (s->name == "PE") { plate(p, c.x(), c.y(), QStringLiteral("    "), false, 8); earth(p, c.x(), c.y()); }
            else plate(p, c.x(), c.y(), s->name == "-" ? QStringLiteral(" - ") : s->name == "+" ? QStringLiteral(" + ") : s->name, false, 8);
        }

        if (!warn.isEmpty()) {
            px(p, 12);
            p->setPen(QColor(255, 120, 110));
            p->drawText(QRectF(OX, 8, CW, 20), Qt::AlignCenter, warn);
        }
    }

    struct Zone { Ctl c; QRectF r; QString tip; };
    std::vector<Zone> zones;
    Ctl drag = CNone;
    QString note;
    double vMac = 0, iMac = 0, vMdc = 0, iMdc = 0, vTac = 0, iTac = 0, vTdc = 0, iTdc = 0;
    BenchSocket *fPe, *fN, *fP[3], *mPe, *mN, *mP, *mPlus, *mMinus, *tPe, *tN, *tP[3], *tPlus, *tMinus;
};

// ---- Rheostat (3 douilles + PE) -----------------------------------------------------------
class Rheostat : public BenchModule {
public:
    Rheostat(double r, double imax) : BenchModule(QCoreApplication::translate("Bench", "Rheostat %1 ohm").arg(r, 0, 'f', 0), 200, 150, QColor(95, 150, 195)) {
        c = addSocket("C (curseur)", cBlack, 100, 45);
        a = addSocket("A", cBlack, 45, 110);
        b = addSocket("B", cRed, 100, 110);
        pe = addSocket("PE", cPE, 155, 110);
        params = { {QCoreApplication::translate("Bench", "Resistance totale"), "ohm", 1, 100000, r, 10, 0},
                   {QCoreApplication::translate("Bench", "Courant admissible"), "A", 0.01, 50, imax, 0.1, 2},
                   {QCoreApplication::translate("Bench", "Position du curseur"), "%", 0, 100, 50, 2, 0} };
        wheelParam = 2;
    }
    double rac() const { return std::max(1e-3, params[0].value * params[2].value / 100.0); }
    double rcb() const { return std::max(1e-3, params[0].value * (1 - params[2].value / 100.0)); }
    void elements(std::vector<BenchElem> &e) override {
        e.push_back({a, c, 1.0 / rac()});
        e.push_back({c, b, 1.0 / rcb()});
    }
    void post(const BenchSolution &s) override {
        double i1 = std::abs((s.at(a) - s.at(c)) / rac());
        double i2 = std::abs((s.at(c) - s.at(b)) / rcb());
        i = std::max(i1, i2);
        warn = i > params[1].value * 1.001 ? QCoreApplication::translate("Bench", "SURCHARGE %1 A").arg(fmt(i, 2)) : QString();
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QColor(20, 20, 20));
        p->drawText(QRectF(6, 70, 188, 14), Qt::AlignCenter,
                    QCoreApplication::translate("Bench", "%1 ohm  -  curseur %2 %  -  %3 A max")
                        .arg(fmt(params[0].value, 0)).arg(fmt(params[2].value, 0)).arg(fmt(params[1].value, 2)));
    }
    BenchSocket *a, *b, *c, *pe;
    double i = 0;
};

// ---- Boite a decades (Langlois R50) -------------------------------------------------------------
// Panneau vertical a 5 roues (une par decade), chacune a 10 crans (0-9), comme le vrai boitier :
// la rangee de gauche porte le multiplicateur (x 10 kohm ... x 1 ohm), celle de droite le courant max.
static void drawDecadeKnob(QPainter *p, QPointF c, double rad, int pos)
{
    p->setPen(QPen(QColor(90, 90, 96), 1.4));
    p->setBrush(QColor(150, 152, 158));
    p->drawEllipse(c, rad, rad);
    p->setPen(QPen(QColor(120, 120, 126), 1));
    p->setBrush(QColor(224, 225, 228));
    p->drawEllipse(c, rad * 0.90, rad * 0.90);
    QFont f = p->font(); f.setPixelSize(qMax(5, qRound(rad * 0.26))); f.setBold(true); p->setFont(f);
    for (int i = 0; i < 10; ++i) {
        const double a = i * 36.0 * 3.14159265 / 180.0;
        const QPointF t(c.x() + rad * 0.72 * std::sin(a), c.y() - rad * 0.72 * std::cos(a));
        p->setPen(i == pos ? QColor(170, 25, 25) : QColor(35, 35, 38));
        p->drawText(QRectF(t.x() - rad * 0.3, t.y() - rad * 0.26, rad * 0.6, rad * 0.52), Qt::AlignCenter, QString::number(i));
    }
    p->save();
    p->translate(c);
    p->rotate(36.0 * pos);
    p->setPen(QPen(QColor(10, 10, 10), 1));
    p->setBrush(QColor(50, 50, 54));
    p->drawEllipse(QPointF(0, 0), rad * 0.44, rad * 0.44);
    p->setBrush(QColor(235, 235, 235));
    QPolygonF h; h << QPointF(0, -rad * 0.40) << QPointF(rad * 0.10, -rad * 0.10) << QPointF(-rad * 0.10, -rad * 0.10);
    p->drawPolygon(h);
    p->restore();
}

class Decades : public BenchModule {
public:
    Decades() : BenchModule(QCoreApplication::translate("Bench", "Boite a decades R50"), 220, 540, QColor(205, 208, 212)) {
        setAcceptHoverEvents(true);
        a = addSocket("", cBlack, 80, 500);
        b = addSocket("", cBlack, 140, 500);
        const char *mult[5] = {"x 10 kohm", "x 1 kohm", "x 100 ohm", "x 10 ohm", "x 1 ohm"};
        const char *imax[5] = {"7 mA", "20 mA", "70 mA", "200 mA", "700 mA"};
        for (int k = 0; k < 5; ++k) {
            cMult[k] = QString::fromUtf8(mult[k]);
            cImax[k] = QString::fromUtf8(imax[k]);
            params.push_back({QCoreApplication::translate("Bench", "Decade %1").arg(cMult[k]), "", 0, 9, 0, 1, 0});
        }
    }
    static double weight(int k) { static const double w[5] = {10000, 1000, 100, 10, 1}; return w[k]; }
    static double imaxOf(int k) { static const double m[5] = {0.007, 0.020, 0.070, 0.200, 0.700}; return m[k]; }
    double r() const {
        double s = 0;
        for (int k = 0; k < 5; ++k) s += params[k].value * weight(k);
        return std::max(s, 1e-3);
    }
    double limit() const {
        double m = 1e9;
        for (int k = 0; k < 5; ++k) if (params[k].value > 0.5) m = std::min(m, imaxOf(k));
        return m;
    }
    void elements(std::vector<BenchElem> &e) override { e.push_back({a, b, 1.0 / r()}); }
    void post(const BenchSolution &s) override {
        double i = std::abs((s.at(a) - s.at(b)) / r());
        warn = (i > limit() * 1.001 && limit() < 1e8) ? QCoreApplication::translate("Bench", "SURCHARGE %1 mA").arg(fmt(i * 1000, 1)) : QString();
    }
    QPointF knobCenter(int k) const { return QPointF(w / 2.0, 92 + 88 * k); }
    int knobAt(QPointF p) const {
        for (int k = 0; k < 5; ++k)
            if (QLineF(p, knobCenter(k)).length() <= knobRad) return k;
        return -1;
    }
    void paintExtra(QPainter *p) override {
        QFont f = p->font(); f.setBold(true); f.setPixelSize(15); p->setFont(f);
        p->setPen(QColor(25, 25, 28));
        p->drawText(QRectF(0, 22, w, 20), Qt::AlignCenter, QStringLiteral("R50"));
        f.setBold(false); f.setPixelSize(9); p->setFont(f);
        p->drawText(QRectF(0, 42, w, 14), Qt::AlignCenter, QStringLiteral("LANGLOIS  -  1 RMS max"));
        for (int k = 0; k < 5; ++k) {
            const QPointF c = knobCenter(k);
            drawDecadeKnob(p, c, knobRad, (int)params[k].value);
            f.setBold(true); f.setPixelSize(10); p->setFont(f);
            p->setPen(QColor(25, 25, 28));
            p->drawText(QRectF(4, c.y() - 10, c.x() - knobRad - 8, 20), Qt::AlignRight | Qt::AlignVCenter, cMult[k]);
            p->drawText(QRectF(c.x() + knobRad + 4, c.y() - 10, w - (c.x() + knobRad + 4) - 4, 20),
                        Qt::AlignLeft | Qt::AlignVCenter, cImax[k]);
        }
        p->setPen(QPen(QColor(90, 90, 96), 1));
        p->drawLine(QPointF(10, 460), QPointF(w - 10, 460));
        f.setBold(true); f.setPixelSize(12); p->setFont(f);
        p->drawText(QRectF(0, 466, w, 18), Qt::AlignCenter, QStringLiteral("RESISTANCE  Ω"));
        f.setBold(false); f.setPixelSize(10); p->setFont(f);
        p->drawText(QRectF(0, 486, w, 14), Qt::AlignCenter, QStringLiteral("R = %1 ohm").arg(fmt(r(), 0)));
        p->drawText(QRectF(0, 516, w, 14), Qt::AlignCenter, QCoreApplication::translate("Bench", "Precision : 0,5 %"));
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        const int k = (e->button() == Qt::LeftButton || e->button() == Qt::RightButton) ? knobAt(e->pos()) : -1;
        if (k < 0) { BenchModule::mousePressEvent(e); return; }
        BenchParam &pr = params[k];
        pr.value = std::fmod(pr.value + (e->button() == Qt::LeftButton ? 1 : 9), 10.0);
        update();
        if (changed) changed();
        e->accept();
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {
        if (knobAt(e->pos()) >= 0) { mousePressEvent(e); return; }
        BenchModule::mouseDoubleClickEvent(e);
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override {
        const bool onKnob = knobAt(e->pos()) >= 0;
        setToolTip(onKnob ? QCoreApplication::translate("Bench", "Roue de decade : clic = cran suivant, clic droit = cran precedent.") : QString());
        setCursor(onKnob ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
public:
    BenchSocket *a, *b;
    QString cMult[5], cImax[5];
    static constexpr double knobRad = 34;
};

// ---- Charge inductive (un bobinage : L serie R) ----------------------------------------------
class Inductor : public BenchModule {
public:
    Inductor() : BenchModule(QCoreApplication::translate("Bench", "Charge inductive (1 bobinage)"), 220, 120, QColor(160, 148, 130)) {
        a = addSocket("E", cBlack, 70, 85);
        b = addSocket("S", cBlack, 150, 85);
        params = { {QCoreApplication::translate("Bench", "Inductance L"), "H", 0.019, 0.856, 0.214, 0.01, 3},
                   {QCoreApplication::translate("Bench", "Resistance du cuivre"), "ohm", 0, 20, 0.46, 0.1, 2},
                   {QCoreApplication::translate("Bench", "Courant permanent"), "A", 0.1, 50, 13, 0.5, 1} };
    }
    bcplx z() const { return bcplx(params[1].value, PI2 * BenchWindow::kFreq * params[0].value); }
    void elements(std::vector<BenchElem> &e) override { e.push_back({a, b, 1.0 / z(), 1.0 / std::max(params[1].value, 1e-3)}); }
    void post(const BenchSolution &s) override {
        double i = std::abs((s.at(a) - s.at(b)) / z());
        warn = i > params[2].value * 1.001 ? QCoreApplication::translate("Bench", "SURCHARGE %1 A").arg(fmt(i, 1)) : QString();
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QColor(20, 20, 20));
        p->drawText(QRectF(6, 30, 208, 16), Qt::AlignCenter,
                    QStringLiteral("L = %1 H   X = %2 ohm").arg(fmt(params[0].value, 3)).arg(fmt(z().imag(), 1)));
    }
    BenchSocket *a, *b;
};

// ---- Trois condensateurs ---------------------------------------------------------------------
class Capas : public BenchModule {
public:
    Capas() : BenchModule(QCoreApplication::translate("Bench", "Condensateurs (3 x 5 uF)"), 300, 140, QColor(215, 217, 220)) {
        for (int k = 0; k < 3; ++k) {
            s[k][0] = addSocket(QStringLiteral("C%1+").arg(k + 1), cBlack, 50 + 100 * k, 50);
            s[k][1] = addSocket(QStringLiteral("C%1-").arg(k + 1), cRed, 50 + 100 * k, 105);
            params.push_back({QCoreApplication::translate("Bench", "Capacite C%1").arg(k + 1), "uF", 0.1, 100, 5, 0.5, 1});
        }
    }
    void elements(std::vector<BenchElem> &e) override {
        for (int k = 0; k < 3; ++k)
            e.push_back({s[k][0], s[k][1], bcplx(0, PI2 * BenchWindow::kFreq * params[k].value * 1e-6), 0.0});
    }
    BenchSocket *s[3][2];
};

// ---- Lampe : boitier Legrand IP55, ampoule a incandescence ou LED (meme boitier que sur les photos) --------
class LampBase : public BenchModule {
public:
    LampBase(const QString &t, double p0, bool led_)
        : BenchModule(t, 170, 190, QColor(222, 224, 227)), led(led_)
    {
        a = addSocket("1", cRed, 58, 153);
        b = addSocket("2", cRed, 112, 153);
        params = { {QCoreApplication::translate("Bench", "Puissance nominale"), "W", 1, 2000, p0, led_ ? 1.0 : 5.0, 0},
                   {QCoreApplication::translate("Bench", "Tension nominale"), "V", 1, 400, 230, 5, 0} };
    }
    double r() const { return params[1].value * params[1].value / std::max(0.01, params[0].value); }
    void elements(std::vector<BenchElem> &e) override { e.push_back({a, b, 1.0 / r()}); }
    void post(const BenchSolution &s) override { u = std::abs(s.at(a) - s.at(b)); }
    void paintExtra(QPainter *p) override {
        const double glow = std::min(1.0, std::pow(u / std::max(1.0, params[1].value), 2));
        drawBulb(p, glow);
        drawBox(p);
    }
    void drawBox(QPainter *p) const {
        const QRectF box(12, 106, w - 24, 72);
        p->setPen(QPen(QColor(150, 152, 157), 1.3));
        p->setBrush(QColor(248, 249, 250));
        p->drawRoundedRect(box, 9, 9);
        for (const QPointF &c : {box.topLeft() + QPointF(11, 11), box.topRight() + QPointF(-11, 11),
                                  box.bottomLeft() + QPointF(11, -11), box.bottomRight() + QPointF(-11, -11)}) {
            p->setPen(QPen(QColor(125, 127, 131), 1));
            p->setBrush(QColor(206, 207, 211));
            p->drawEllipse(c, 5.5, 5.5);
            p->drawLine(c + QPointF(-3.2, 0), c + QPointF(3.2, 0));
        }
        QFont f = p->font(); f.setPixelSize(8); f.setBold(false); f.setItalic(false); p->setFont(f);
        p->setPen(QColor(100, 102, 106));
        p->drawText(QRectF(box.left() + 8, box.bottom() - 15, 40, 12), Qt::AlignLeft | Qt::AlignVCenter, QStringLiteral("IP55"));
        f.setBold(true); f.setItalic(true); f.setPixelSize(10); p->setFont(f);
        p->drawText(QRectF(box.right() - 62, box.bottom() - 16, 56, 14), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("legrand"));
        // bague de douille B22, en haut du boitier
        p->setPen(QPen(QColor(122, 124, 128), 1));
        p->setBrush(QColor(224, 225, 228));
        p->drawRoundedRect(QRectF(w / 2.0 - 15, 92, 30, 17), 3, 3);
        for (int i = 0; i < 3; ++i) p->drawLine(QPointF(w / 2.0 - 15, 96 + i * 4.5), QPointF(w / 2.0 + 15, 96 + i * 4.5));
    }
    void drawBulb(QPainter *p, double glow) const {
        const QPointF c(w / 2.0, 58);
        if (led) {
            if (glow > 0.04) { p->setPen(Qt::NoPen); p->setBrush(QColor(255, 255, 230, int(130 * glow))); p->drawEllipse(c, 40, 38); }
            p->setPen(QPen(QColor(165, 166, 170), 1.3));
            p->setBrush(QColor(int(236 + 16 * glow), int(238 + 16 * glow), int(240 + 14 * glow)));
            p->drawEllipse(c, 27, 25);                                   // globe depoli, presque opaque froid
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(255, 255, 255, 160));
            p->drawEllipse(c + QPointF(-9, -9), 7, 5);
        } else {
            if (glow > 0.04) { p->setPen(Qt::NoPen); p->setBrush(QColor(255, 225, 140, int(120 * glow))); p->drawEllipse(c, 37, 35); }
            p->setPen(QPen(QColor(140, 140, 142), 1.2));
            p->setBrush(QColor(255, int(252 - 4 * glow), int(246 - 20 * glow)));
            p->drawEllipse(c, 26, 25);                                   // verre clair
            p->setPen(QPen(QColor(int(130 + 110 * glow), int(95 + 90 * glow), 35), 1.5));
            QPainterPath fp;                                              // filament en zigzag, visible a travers le verre
            fp.moveTo(c + QPointF(-9, 9)); fp.lineTo(c + QPointF(-4, -7)); fp.lineTo(c + QPointF(1, 7));
            fp.lineTo(c + QPointF(6, -7)); fp.lineTo(c + QPointF(10, 6));
            p->drawPath(fp);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(255, 255, 255, 110));
            p->drawEllipse(c + QPointF(-9, -9), 6, 4);
        }
        p->setPen(QPen(QColor(120, 120, 124), 1));
        p->setBrush(QColor(200, 201, 205));
        p->drawRect(QRectF(c.x() - 7, c.y() + 20, 14, 10));               // culot
    }
    BenchSocket *a, *b;
    bool led;
    double u = 0;
};
class Lamp : public LampBase { public: Lamp() : LampBase(QCoreApplication::translate("Bench", "Lampe a incandescence"), 60, false) {} };
class LedLamp : public LampBase { public: LedLamp() : LampBase(QCoreApplication::translate("Bench", "Ampoule LED"), 9, true) {} };

// ---- Pince multifonction (modele generique) ---------------------------------------------------------------
class Pince : public BenchModule {
public:
    Pince() : BenchModule(QCoreApplication::translate("Bench", "Pince multifonction"), 330, 200, QColor(45, 48, 55)) {
        instrument = true;
        v    = addSocket("V", cRed, 40, 160);
        com  = addSocket("COM", cBlack, 95, 160);
        iin  = addSocket("I entree", cRed, 155, 160);
        iout = addSocket("I sortie", cBlack, 210, 160);
        so   = addSocket("Sortie osc.", QColor(150, 150, 155), 285, 160);
        params = { {QCoreApplication::translate("Bench", "Sensibilite de la sortie oscillo"), "V/A", 0.001, 10, 0.1, 0.05, 3} };
        so->source = [this](const BenchSolution &s) { return (s.at(iin) - s.at(iout)) / kShunt * params[0].value; };
        so->scale = [this] { return 1.0 / params[0].value; };
        so->unit = "A";
    }
    void elements(std::vector<BenchElem> &e) override { e.push_back({iin, iout, 1.0 / kShunt}); }   // pince = 1 mohm serie
    void post(const BenchSolution &s) override {
        U = s.at(v) - s.at(com);
        I = (s.at(iin) - s.at(iout)) / kShunt;
        S = U * std::conj(I);
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QPen(QColor(10, 10, 10), 2));
        p->setBrush(QColor(150, 175, 140));
        p->drawRoundedRect(QRectF(15, 30, 300, 110), 5, 5);
        double sa = std::abs(S);
        double cosphi = sa > 1e-9 ? S.real() / sa : 0;
        QFont f("Monospace"); f.setStyleHint(QFont::TypeWriter); f.setPointSize(9); p->setFont(f);
        p->setPen(QColor(20, 30, 15));
        QStringList l = { QStringLiteral("U   = %1 V").arg(fmt(std::abs(U), 1)),
                          QStringLiteral("I   = %1 A").arg(fmt(std::abs(I), 3)),
                          QStringLiteral("P   = %1 W").arg(fmt(S.real(), 1)),
                          QStringLiteral("Q   = %1 var").arg(fmt(S.imag(), 1)),
                          QStringLiteral("S   = %1 VA").arg(fmt(sa, 1)),
                          QStringLiteral("cos = %1  (%2)").arg(fmt(cosphi, 2)).arg(S.imag() > 0.05 ? "ind" : (S.imag() < -0.05 ? "cap" : "")) };
        for (int k = 0; k < l.size(); ++k) p->drawText(QPointF(25, 50 + 16 * k), l[k]);
    }
    static constexpr double kShunt = 1e-3;
    BenchSocket *v, *com, *iin, *iout, *so;
    bcplx U{0, 0}, I{0, 0}, S{0, 0};
};

// ---- Sonde differentielle (rapport d'attenuation reglable) ---------------------------------------
class Probe : public BenchModule {
public:
    Probe() : BenchModule(QCoreApplication::translate("Bench", "Sonde differentielle"), 210, 150, QColor(60, 64, 70)) {
        instrument = true;
        p   = addSocket("+", cRed, 45, 100);
        m   = addSocket("-", cBlack, 105, 100);
        out = addSocket("Sortie", QColor(150, 150, 155), 165, 100);
        params = { {QCoreApplication::translate("Bench", "Rapport d'attenuation (V/V)"), "", 1, 2000, 100, 10, 0} };
        out->source = [this](const BenchSolution &s) { return (s.at(p) - s.at(m)) / params[0].value; };
        out->sourceDc = [this](const BenchSolution &s) { return (s.dcAt(p) - s.dcAt(m)) / params[0].value; };
        out->scale = [this] { return params[0].value; };
        out->unit = "V";
    }
    void paintExtra(QPainter *g) override {
        g->setPen(QColor(235, 235, 235));
        g->drawText(QRectF(6, 36, w - 12, 16), Qt::AlignCenter, QStringLiteral("1 / %1").arg(fmt(params[0].value, 0)));
    }
    BenchSocket *p, *m, *out;
};

// ---- Oscilloscope 2 voies ------------------------------------------------------------------------
class Scope : public BenchModule {
public:
    Scope() : BenchModule(QCoreApplication::translate("Bench", "Oscilloscope 2 voies"), 440, 420, QColor(70, 74, 82)) {
        instrument = true;
        c1  = addSocket("CH1", QColor(235, 205, 60), 90, 394);
        c2  = addSocket("CH2", QColor(60, 200, 220), 180, 394);
        gnd = addSocket("Masse", cBlack, 270, 394);
        params = { {QCoreApplication::translate("Bench", "CH1 : sensibilite par division (V ou A selon la sonde)"), "", 0.001, 1000, 100, 10, 3},
                   {QCoreApplication::translate("Bench", "CH2 : sensibilite par division (V ou A selon la sonde)"), "", 0.001, 1000, 0.5, 0.1, 3},
                   {QCoreApplication::translate("Bench", "Base de temps"), "ms/div", 0.1, 100, 5, 1, 1} };
        wheelParam = 2;
    }
    bool on1() const { return !c1->wires.empty(); }
    bool on2() const { return !c2->wires.empty(); }
    void read(const BenchSolution &s, BenchSocket *c, bcplx &ac, double &dc) const {
        ac = s.at(c) - (gnd->wires.empty() ? bcplx(0, 0) : s.at(gnd));
        dc = s.dcAt(c) - (gnd->wires.empty() ? 0.0 : s.dcAt(gnd));
        for (BenchSocket *t : s.all)
            if (t != c && t->net == c->net) {
                if (t->source)   ac += t->source(s);
                if (t->sourceDc) dc += t->sourceDc(s);
            }
    }
    // sonde branchee sur la voie : rapport (grandeur reelle / volt) et unite affichee
    void probeOf(const BenchSolution &s, const BenchSocket *c, double &k, QString &u) const {
        k = 1.0; u = QStringLiteral("V");
        for (BenchSocket *t : s.all)
            if (t != c && t->net == c->net && t->source && t->scale) { k = t->scale(); u = t->unit; return; }
    }
    void post(const BenchSolution &s) override {
        read(s, c1, v1, d1); read(s, c2, v2, d2);
        probeOf(s, c1, k1, u1); probeOf(s, c2, k2, u2);
    }
    static QPainterPath trace(const bcplx &v, double dc, double vdiv, double msdiv, double t0) {
        QPainterPath path;
        const double w = PI2 * BenchWindow::kFreq;
        for (int px = 0; px <= 400; px += 2) {
            double t = msdiv * 1e-3 * 10.0 * px / 400.0 + t0;
            double val = std::real(std::sqrt(2.0) * v * std::polar(1.0, w * t)) + dc;
            double y = 188 - val / vdiv * 40.0;
            y = std::max(20.0, std::min(356.0, y));
            if (px == 0) path.moveTo(20 + px, y); else path.lineTo(20 + px, y);
        }
        return path;
    }
    void paintExtra(QPainter *p) override {
        const QRectF scr(20, 28, 400, 320);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(12, 22, 16));
        p->drawRect(scr);
        p->setPen(QPen(QColor(55, 85, 65), 1));
        for (int i = 0; i <= 10; ++i) p->drawLine(QPointF(20 + 40 * i, 28), QPointF(20 + 40 * i, 348));
        for (int j = 0; j <= 8; ++j)  p->drawLine(QPointF(20, 28 + 40 * j), QPointF(420, 28 + 40 * j));
        p->setPen(QPen(QColor(90, 130, 100), 1.5));
        p->drawLine(QPointF(20, 188), QPointF(420, 188));
        p->drawLine(QPointF(220, 28), QPointF(220, 348));

        const double w = PI2 * BenchWindow::kFreq;
        bool a1 = on1() && std::abs(v1) > 1e-9, a2 = on2() && std::abs(v2) > 1e-9;   // phase : composante alternative
        double ph = a1 ? std::arg(v1) : (a2 ? std::arg(v2) : 0.0);
        double t0 = (-PI2 / 4 - ph) / w;                 // declenchement : front montant de la voie 1
        p->save();
        p->setClipRect(scr);
        p->setRenderHint(QPainter::Antialiasing);
        p->setBrush(Qt::NoBrush);                        // sinon le trace est rempli et masque l'autre voie
        if (on1()) { p->setPen(QPen(QColor(235, 205, 60), 2)); p->drawPath(trace(v1, d1, params[0].value / k1, params[2].value, t0)); }
        if (on2()) { p->setPen(QPen(QColor(60, 200, 220), 2)); p->drawPath(trace(v2, d2, params[1].value / k2, params[2].value, t0)); }
        p->restore();

        QFont f = p->font(); f.setPointSize(8); f.setBold(false); p->setFont(f);
        p->setPen(QColor(235, 205, 60));
        p->drawText(QPointF(24, 361), QStringLiteral("CH1 %1 %3/div  eff %2 %3").arg(QString::number(params[0].value, 'g', 4)).arg(QString::number(std::abs(v1) * k1, 'g', 4)).arg(u1));
        p->setPen(QColor(60, 200, 220));
        p->drawText(QPointF(24, 375), QStringLiteral("CH2 %1 %3/div  eff %2 %3").arg(QString::number(params[1].value, 'g', 4)).arg(QString::number(std::abs(v2) * k2, 'g', 4)).arg(u2));
        p->setPen(QColor(230, 230, 230));
        QString dphi = (a1 && a2) ? fmt(std::arg(v2 / v1) * 180.0 / 3.141592653589793, 1) + QStringLiteral(" deg") : QStringLiteral("-");
        p->drawText(QPointF(250, 361), QStringLiteral("%1 ms/div").arg(fmt(params[2].value, 1)));
        p->drawText(QPointF(250, 375), QCoreApplication::translate("Bench", "Dephasage CH2/CH1 : ") + dphi);
    }
    BenchSocket *c1, *c2, *gnd;
    bcplx v1{0, 0}, v2{0, 0};
    double d1 = 0, d2 = 0, k1 = 1, k2 = 1;
    QString u1 = "V", u2 = "V";
};

// ---- Multimetre numerique (V alt./cont., A alt./cont.) -----------------------------------------------
class Multimeter : public BenchModule {
public:
    Multimeter() : BenchModule(QCoreApplication::translate("Bench", "Multimetre numerique"), 250, 215, QColor(225, 190, 50)) {
        instrument = true;
        v   = addSocket("V", cRed, 50, 180);
        com = addSocket("COM", cBlack, 125, 180);
        a   = addSocket("A", cRed, 200, 180);
        params = { {QCoreApplication::translate("Bench", "Fonction (0 = V alt., 1 = V cont., 2 = A alt., 3 = A cont.)"), "", 0, 3, 0, 1, 0} };
        wheelParam = 0;
    }
    int mode() const { return int(params[0].value + 0.5); }
    void elements(std::vector<BenchElem> &e) override {
        if (mode() >= 2) e.push_back({a, com, 1.0 / kShunt});                 // ampermetre : quasi court-circuit
    }
    void post(const BenchSolution &s) override {
        switch (mode()) {
        case 0: value = std::abs(s.at(v) - s.at(com)); break;
        case 1: value = s.dcAt(v) - s.dcAt(com); break;
        case 2: value = std::abs((s.at(a) - s.at(com)) / kShunt); break;
        default: value = (s.dcAt(a) - s.dcAt(com)) / kShunt; break;
        }
        if (mode() >= 2 && std::abs(value) > 10.0) warn = QCoreApplication::translate("Bench", "CALIBRE 10 A DEPASSE");
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QPen(QColor(10, 10, 10), 2));
        p->setBrush(QColor(160, 185, 150));
        p->drawRoundedRect(QRectF(20, 32, 210, 75), 5, 5);
        const char *unit[4] = {"V ~", "V =", "A ~", "A ="};
        QFont f("Monospace"); f.setStyleHint(QFont::TypeWriter); f.setPointSize(20); f.setBold(true); p->setFont(f);
        p->setPen(QColor(20, 30, 15));
        p->drawText(QRectF(25, 38, 200, 45), Qt::AlignRight | Qt::AlignVCenter, fmt(value, std::abs(value) < 10 ? 3 : 2));
        f.setPointSize(10); p->setFont(f);
        p->drawText(QRectF(25, 82, 200, 20), Qt::AlignRight | Qt::AlignVCenter, QString::fromLatin1(unit[mode()]));
        f.setPointSize(8); f.setBold(false); p->setFont(f);
        p->setPen(QColor(40, 40, 40));
        p->drawText(QRectF(8, 118, 234, 40), Qt::AlignCenter | Qt::TextWordWrap,
                    mode() < 2 ? QCoreApplication::translate("Bench", "Tension : bornes V et COM en parallele")
                               : QCoreApplication::translate("Bench", "Courant : bornes A et COM EN SERIE dans le circuit"));
    }
    static constexpr double kShunt = 1e-3;
    BenchSocket *v, *com, *a;
    double value = 0;
};

// ---- Alimentation continue double -------------------------------------------------------------------------
// Boitier blanc, afficheurs rouges VOLTS/AMPS, boutons ON, bornes -/+ : d'apres la TTi EL302RD photographiee.
class DcSupply : public BenchModule {
public:
    DcSupply() : BenchModule(QCoreApplication::translate("Bench", "Alimentation continue 2 x 30 V"), 360, 220, QColor(238, 239, 240)) {
        instrument = true;
        m1 = addSocket("1-", cBlack, 52, 182);
        p1 = addSocket("1+", cRed, 100, 182);
        m2 = addSocket("2-", cBlack, 260, 182);
        p2 = addSocket("2+", cRed, 308, 182);
        params = { {QCoreApplication::translate("Bench", "Tension voie 1"), "V", 0, 30, 10, 0.5, 2},
                   {QCoreApplication::translate("Bench", "Tension voie 2"), "V", 0, 30, 10, 0.5, 2},
                   {QCoreApplication::translate("Bench", "Sortie (0 = coupee, 1 = active)"), "", 0, 1, 1, 1, 0} };
        wheelParam = 0;
    }
    bool on() const { return params[2].value > 0.5; }
    bool isSupply() const override { return true; }
    void sources(std::vector<BenchSrc> &s) override {
        if (!on()) return;
        s.push_back({p1, m1, bcplx(0, 0), params[0].value});
        s.push_back({p2, m2, bcplx(0, 0), params[1].value});
    }
    void post(const BenchSolution &sol) override {
        i1 = std::abs(sol.iinDcAt(p1));
        i2 = std::abs(sol.iinDcAt(p2));
    }
    void drawChannel(QPainter *g, double x0, double volts, double amps) const {
        const QRectF disp(x0, 30, 140, 46);
        g->setPen(QPen(QColor(10, 10, 10), 1.5));
        g->setBrush(QColor(18, 18, 20));
        g->drawRoundedRect(disp, 4, 4);
        QFont f("Monospace"); f.setStyleHint(QFont::TypeWriter); f.setBold(true); f.setPixelSize(17); g->setFont(f);
        g->setPen(on() ? QColor(230, 40, 35) : QColor(70, 25, 25));
        g->drawText(disp.adjusted(4, 0, -4, -16), Qt::AlignCenter, fmt(on() ? volts : 0, 2));
        f.setPixelSize(11); f.setBold(false); g->setFont(f);
        g->setPen(on() ? QColor(230, 150, 40) : QColor(60, 45, 20));
        g->drawText(QRectF(disp.left(), disp.bottom() - 16, disp.width() * 0.5, 14), Qt::AlignLeft | Qt::AlignVCenter,
                    QStringLiteral("  %1 A").arg(fmt(on() ? amps : 0, 2)));
        f.setBold(true); g->setFont(f);
        g->setPen(QColor(90, 90, 92));
        g->drawText(QRectF(disp.left(), disp.bottom() - 16, disp.width(), 14), Qt::AlignRight | Qt::AlignVCenter, QStringLiteral("VOLTS  "));
        // 3 boutons decoratifs (tension grossiere / fine / limite de courant), comme sur l'appareil reel
        const char *lab[3] = {"V", "V", "A"};
        for (int k = 0; k < 3; ++k) {
            const QPointF c(x0 + 22 + 48 * k, 100);
            g->setPen(QPen(QColor(120, 121, 125), 1.2));
            g->setBrush(QColor(235, 236, 238));
            g->drawEllipse(c, 16, 16);
            g->setPen(QPen(QColor(60, 60, 64), 1.5));
            g->drawLine(c, c + QPointF(10, -8));
            g->setPen(QColor(70, 70, 74));
            QFont fl = g->font(); fl.setBold(false); fl.setPixelSize(8); g->setFont(fl);
            g->drawText(QRectF(c.x() - 14, c.y() + 18, 28, 12), Qt::AlignCenter, QString::fromLatin1(lab[k]));
        }
        // bouton ON (vert si actif) et bornes
        g->setPen(QPen(QColor(90, 90, 92), 1));
        g->setBrush(on() ? QColor(70, 210, 90) : QColor(150, 152, 155));
        g->drawEllipse(QPointF(x0 + 120, 142), 7, 7);
        g->setPen(QColor(70, 70, 74));
        QFont fs = g->font(); fs.setPixelSize(8); fs.setBold(false); g->setFont(fs);
        g->drawText(QRectF(x0 + 30, 150, 110, 12), Qt::AlignCenter, QStringLiteral("- 30V 2A +"));
    }
    void paintExtra(QPainter *g) override {
        QFont f = g->font(); f.setPixelSize(9); f.setBold(false); g->setFont(f);
        g->setPen(QColor(90, 90, 92));
        g->drawText(QRectF(0, 18, w, 12), Qt::AlignCenter, QStringLiteral("DUAL POWER SUPPLY  -  0-30V 2A"));
        drawChannel(g, 24, params[0].value, i1);
        drawChannel(g, w - 164, params[1].value, i2);
    }
    BenchSocket *p1, *m1, *p2, *m2;
    double i1 = 0, i2 = 0;
};

// ---- Bornier de distribution : deux rangees de 4 douilles reliees entre elles -------------------------
class Bornier : public BenchModule {
public:
    Bornier() : BenchModule(QCoreApplication::translate("Bench", "Bornier (2 x 4 douilles)"), 260, 150, QColor(200, 204, 196)) {
        for (int k = 0; k < 4; ++k) {
            top[k] = addSocket(QStringLiteral("A%1").arg(k + 1), cBlack, 40 + 60 * k, 60);
            bot[k] = addSocket(QStringLiteral("B%1").arg(k + 1), cBlack, 40 + 60 * k, 115);
        }
    }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        for (int k = 0; k < 3; ++k) { l.push_back({top[k], top[k + 1]}); l.push_back({bot[k], bot[k + 1]}); }
    }
    void paintExtra(QPainter *g) override {
        g->setPen(QPen(QColor(120, 120, 120), 6, Qt::SolidLine, Qt::RoundCap));
        g->drawLine(QPointF(40, 60), QPointF(220, 60));
        g->drawLine(QPointF(40, 115), QPointF(220, 115));
    }
    BenchSocket *top[4], *bot[4];
};

// ---- Courant dans un fil (pour les pinces a machoire) ------------------------------------------------------
// Les fils et les liaisons internes sont des conducteurs parfaits. On reconstruit le paquet de douilles relie par
// des fils autour de w ; le calcul donne le courant que chaque douille envoie dans son appareil (iin). On repartit
// ces courants dans les fils en donnant a chaque cordon la meme petite resistance : pour un cablage sans boucle
// c'est exactement la loi des noeuds, et dans une boucle de cordons le courant se partage entre eux comme en vrai.
// Resultat compte de a vers b. Faux seulement si le fil double une liaison interne (courant indetermine).
bool wireCurrent(const BenchSolution &s, const BenchWire *w, bcplx &I, double &Idc)
{
    QHash<BenchSocket *, std::vector<BenchSocket *>> lk;                 // liaisons internes, par douille
    for (const auto &pr : s.links) { lk[pr.first].push_back(pr.second); lk[pr.second].push_back(pr.first); }
    // 1) paquet de douilles au meme potentiel que le fil
    QHash<BenchSocket *, int> node;                                       // douille -> noeud (fusion par liaison interne)
    std::vector<BenchSocket *> order, todo{w->a};
    QSet<BenchSocket *> seen{w->a};
    QSet<const BenchWire *> wires;
    while (!todo.empty()) {
        BenchSocket *x = todo.back(); todo.pop_back();
        order.push_back(x);
        auto push = [&](BenchSocket *y) { if (!seen.contains(y)) { seen.insert(y); todo.push_back(y); } };
        for (BenchWire *o : x->wires) { wires.insert(o); push(o->a == x ? o->b : o->a); }
        for (BenchSocket *y : lk.value(x)) push(y);
    }
    // 2) noeuds = douilles fusionnees par les liaisons internes
    int n = 0;
    for (BenchSocket *x : order) {
        if (node.contains(x)) continue;
        std::vector<BenchSocket *> st{x};
        node[x] = n;
        while (!st.empty()) {
            BenchSocket *y = st.back(); st.pop_back();
            for (BenchSocket *z : lk.value(y)) if (!node.contains(z)) { node[z] = n; st.push_back(z); }
        }
        ++n;
    }
    const int na = node.value(w->a, -1), nb = node.value(w->b, -1);
    if (na < 0 || nb < 0 || na == nb) return false;
    // 3) reseau de cordons : laplacien reel, second membre = courant rendu par les appareils a chaque noeud
    std::vector<double> A((size_t)n * n, 0.0);
    std::vector<bcplx> J(n, bcplx(0, 0));
    std::vector<double> Jd(n, 0.0);
    auto at = [&](int r, int c) -> double & { return A[(size_t)r * n + c]; };
    for (const BenchWire *o : wires) {
        const int i = node.value(o->a), j = node.value(o->b);
        if (i == j) continue;
        at(i, i) += 1; at(j, j) += 1; at(i, j) -= 1; at(j, i) -= 1;
    }
    for (BenchSocket *x : order) { J[node[x]] -= s.iinAt(x); Jd[node[x]] -= s.iinDcAt(x); }
    // noeud 0 pris comme reference, elimination de Gauss sur les n-1 autres
    for (int c = 1; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(at(r, c)) > std::abs(at(piv, c))) piv = r;
        if (std::abs(at(piv, c)) < 1e-12) return false;
        if (piv != c) { for (int k = 1; k < n; ++k) std::swap(at(c, k), at(piv, k)); std::swap(J[c], J[piv]); std::swap(Jd[c], Jd[piv]); }
        for (int r = c + 1; r < n; ++r) {
            const double f = at(r, c) / at(c, c);
            if (f == 0.0) continue;
            for (int k = c; k < n; ++k) at(r, k) -= f * at(c, k);
            J[r] -= f * J[c]; Jd[r] -= f * Jd[c];
        }
    }
    std::vector<bcplx> ph(n, bcplx(0, 0));
    std::vector<double> pd(n, 0.0);
    for (int r = n - 1; r >= 1; --r) {
        bcplx v = J[r]; double d = Jd[r];
        for (int k = r + 1; k < n; ++k) { v -= at(r, k) * ph[k]; d -= at(r, k) * pd[k]; }
        ph[r] = v / at(r, r); pd[r] = d / at(r, r);
    }
    I = ph[na] - ph[nb];
    Idc = pd[na] - pd[nb];
    return true;
}

// Sens « source -> charge » du fil w : +1 si l'extremite a est du cote de la source, -1 si c'est b.
// On compte le nombre d'appareils a traverser pour rejoindre une borne de source depuis chaque extremite
// (les fils ne comptent pas, les voltmetres ne conduisent pas) ; a egalite, on regarde le sens de la puissance.
int wireSense(const BenchSolution &s, const BenchWire *w, bcplx I, double Idc)
{
    const int N = (int)s.all.size();
    if (w->a->idx < 0 || w->b->idx < 0 || w->a->idx >= N || w->b->idx >= N) return 1;
    std::vector<std::vector<std::pair<int, int>>> adj(N);
    auto edge = [&](BenchSocket *x, BenchSocket *y, int cost) {
        if (x->idx < 0 || y->idx < 0 || x->idx >= N || y->idx >= N) return;
        adj[x->idx].push_back({y->idx, cost}); adj[y->idx].push_back({x->idx, cost});
    };
    for (BenchSocket *x : s.all)
        for (BenchWire *o : x->wires) if (o != w && o->a == x) edge(o->a, o->b, 0);
    for (const auto &pr : s.links) edge(pr.first, pr.second, 0);
    for (const BenchElem &e : s.el) {
        const double g = std::max(std::abs(e.y), e.ydc >= 0 ? e.ydc : 0.0);
        if (g >= 1e-4) edge(e.a, e.b, 1);
    }
    std::vector<char> isSrc(N, 0);
    for (const BenchSrc &q : s.src) {
        if (q.p->idx >= 0 && q.p->idx < N) isSrc[q.p->idx] = 1;
        if (q.n->idx >= 0 && q.n->idx < N) isSrc[q.n->idx] = 1;
    }
    auto dist = [&](int start) {
        std::vector<int> d(N, 1 << 28);
        std::deque<int> q{start};
        d[start] = 0;
        while (!q.empty()) {
            const int x = q.front(); q.pop_front();
            if (isSrc[x]) return d[x];
            for (const auto &e : adj[x])
                if (d[x] + e.second < d[e.first]) {
                    d[e.first] = d[x] + e.second;
                    if (e.second == 0) q.push_front(e.first); else q.push_back(e.first);
                }
        }
        return 1 << 28;
    };
    const int da = dist(w->a->idx), db = dist(w->b->idx);
    if (da != db) return da < db ? 1 : -1;
    const double P = (s.at(w->a) * std::conj(I)).real() + s.dcAt(w->a) * Idc;
    const double S = std::abs(s.at(w->a)) * std::abs(I) + std::abs(s.dcAt(w->a) * Idc);
    if (S > 1e-9 && std::abs(P) > 1e-3 * S) return P > 0 ? 1 : -1;
    return 1;
}

// ---- Base des pinces : anneau cliquable + fil pince -----------------------------------------------------------
class ClampBase : public BenchModule {
public:
    ClampBase(const QString &t, int w_, int h_, const QColor &c) : BenchModule(t, w_, h_, c) {
        instrument = true;
        w = 250;
        jaw = new BenchJaw(this, QPointF(w_ / 2.0, 84), 38);
    }
    ~ClampBase() override {
        detach();
    }
    void detach() {
        if (!wire) return;
        auto &v = wire->clamps;
        v.erase(std::remove(v.begin(), v.end(), (BenchModule *)this), v.end());
        wire->refreshClamp();
        wire = nullptr;
    }
    bool canClamp() const override { return true; }
    BenchWire *clampedWire() const override { return wire; }
    void clampTo(BenchWire *w) override {
        detach();
        wire = w;
        if (w) { w->clamps.push_back(this); w->refreshClamp(); }
        update();
        if (jaw) jaw->update();
    }
    void onWireRemoved(BenchWire *w) override { if (wire == w) { wire = nullptr; if (jaw) jaw->update(); } }
    // 0 = pas de fil, 1 = ok, 2 = fil ambigu ; I et Idc selon le sens choisi
    int current(const BenchSolution &s, bcplx &I, double &Idc) const {
        if (!wire) return 0;
        if (!wireCurrent(s, wire, I, Idc)) return 2;
        if (wireSense(s, wire, I, Idc) < 0) { I = -I; Idc = -Idc; }      // fleche de la pince : de la source vers la charge
        if (flip() > 0.5) { I = -I; Idc = -Idc; }
        return 1;
    }
    double flip() const { return (flipIdx >= 0 && flipIdx < (int)params.size()) ? params[flipIdx].value : 0; }
    int flipIdx = -1;                                   // rang du reglage « sens de la pince »
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && flipIdx >= 0 && triggerPath().contains(e->pos())) {   // gachette : retourner la pince
            params[flipIdx].value = params[flipIdx].value > 0.5 ? 0 : 1;
            update();
            if (changed) changed();
            e->accept();
            return;
        }
        BenchModule::mousePressEvent(e);
    }
public:
    // ---- dessin commun des pinces : machoire rouge effilee, collerette, corps sombre, gachette ----
    static QPainterPath holePath() {
        QPainterPath h;
        h.moveTo(98, 138); h.lineTo(152, 138);
        h.cubicTo(170, 108, 184, 70, 168, 42);
        h.cubicTo(155, 20, 95, 20, 82, 42);
        h.cubicTo(66, 70, 80, 108, 98, 138);
        return h;
    }
    static QPainterPath jawOuter() {
        QPainterPath j;
        j.moveTo(58, 152); j.lineTo(36, 72); j.quadTo(30, 4, 100, 3);
        j.lineTo(150, 3); j.quadTo(220, 4, 214, 72); j.lineTo(192, 152); j.closeSubpath();
        return j;
    }
    static QPainterPath triggerPath() {
        QPainterPath t;
        t.moveTo(30, 205); t.lineTo(5, 238); t.quadTo(0, 262, 18, 267); t.lineTo(34, 267); t.closeSubpath();
        return t;
    }
    QPainterPath bodyPath() const override {
        QPainterPath b; b.addRoundedRect(QRectF(bx0, 150, bx1 - bx0, h - 151), 16, 16);
        QPainterPath col; col.addRoundedRect(QRectF(8, 148, 234, 20), 10, 10);
        return b.united(col).united(jawOuter()).united(triggerPath()).subtracted(holePath());
    }
    double titleY() const override { return 149; }
    void paintDeco(QPainter *p, const QString &cat) {
        p->setBrush(QColor(196, 32, 38));
        p->setPen(QPen(QColor(120, 18, 22), 1.5));
        p->drawPath(jawOuter().united(triggerPath()).subtracted(holePath()));
        p->setPen(QPen(QColor(120, 18, 22), 2));
        p->drawLine(QPointF(125, 3), QPointF(125, 21));                              // fente du haut de la machoire
        QPolygonF plate; plate << QPointF(52, 112) << QPointF(198, 112) << QPointF(194, 148) << QPointF(56, 148);
        p->setBrush(QColor(48, 48, 52)); p->setPen(QPen(QColor(25, 25, 28), 1.5));
        p->drawPolygon(plate);
        p->setPen(QColor(235, 235, 235));
        QFont f = p->font(); f.setPointSize(8); f.setBold(true); p->setFont(f);
        p->drawText(QRectF(52, 120, 146, 22), Qt::AlignCenter, cat);
        p->setPen(QPen(QColor(105, 105, 112), 2)); p->setBrush(Qt::NoBrush);          // arete de la collerette
        p->drawRoundedRect(QRectF(8, 148, 234, 20), 10, 10);
    }
    double bx0 = 22, bx1 = 228;
    BenchWire *wire = nullptr;
    BenchJaw *jaw = nullptr;
};

// ---- Pince wattmetre (types F205, F407, F27) --------------------------------------------------------------------
class PowerClamp : public ClampBase {
public:
    PowerClamp(int model)
        : ClampBase(model == 0 ? QCoreApplication::translate("Bench", "Pince wattmetre 600 A")
                    : model == 1 ? QCoreApplication::translate("Bench", "Pince wattmetre 1000 A")
                                 : QCoreApplication::translate("Bench", "Pince wattmetre 1000 A (ancien)"),
                    250, model == 2 ? 612 : 565, QColor(58, 58, 62)), model_(model) {
        com = addSocket("COM", QColor(20, 20, 22), 80, model == 2 ? 575 : 525);
        vp  = addSocket("V+", cRed, 170, model == 2 ? 575 : 525);
        if (model == 2) { bx0 = 14; bx1 = 236; }
        params = { {QCoreApplication::translate("Bench", "Fonction (0 OFF, 1 V, 2 A, 3 W, 4 ohm)"), "", 0, 4, 3, 1, 0},
                   {QCoreApplication::translate("Bench", "Grandeur en W (0 P, 1 S, 2 Q, 3 PF)"), "", 0, 3, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Maintien de l'affichage (HOLD)"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Sens de la pince (0 normal, 1 inverse)"), "", 0, 1, 0, 1, 0},
                   {QCoreApplication::translate("Bench", "Afficher la frequence (Hz)"), "", 0, 1, 0, 1, 0} };
        params.push_back({QCoreApplication::translate("Bench", "Triphase equilibre 3F (0 = monophase, 1 = total triphase)"), "", 0, 1, 0, 1, 0});
        wheelParam = 0;
        flipIdx = 3;
        setAcceptHoverEvents(true);
    }
    int fn() const { return int(params[0].value + 0.5); }
    bool tri3() const { return model_ != 2 && params[5].value > 0.5; }
    // ---- touches cliquables ----
    enum Key { KNone, KHold, KTri, KHz, KQty, KFn, KFlip };
    Key keyAt(QPointF p) const {
        if (triggerPath().contains(p)) return KFlip;
        if (model_ != 2) {
            if (QRectF(42, 322, 48, 24).contains(p)) return KHold;
            if (QRectF(104, 322, 48, 24).contains(p)) return KTri;
            if (QRectF(104, 356, 48, 24).contains(p)) return KHz;
            if (QRectF(44, 394, 162, 106).contains(p)) return KQty;
            if (QLineF(p, QPointF(150, 232)).length() <= 42) return KFn;
        } else {
            if (QRectF(172, 178, 44, 18).contains(p)) return KHold;
            if (QRectF(82, 530, 38, 18).contains(p)) return KHz;
            if (QRectF(44, 336, 162, 140).contains(p)) return KQty;
            if (QLineF(p, QPointF(135, 244)).length() <= 42) return KFn;
        }
        return KNone;
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        const Key k = e->button() == Qt::LeftButton ? keyAt(e->pos()) : KNone;
        if (k == KNone || k == KFlip) { ClampBase::mousePressEvent(e); return; }
        auto toggle = [this](int i) { params[i].value = params[i].value > 0.5 ? 0 : 1; };
        if (k == KHold) toggle(2);
        else if (k == KTri) toggle(5);
        else if (k == KHz) toggle(4);
        else if (k == KQty) params[1].value = (int(params[1].value + 0.5) + 1) % 4;
        else if (k == KFn) params[0].value = (fn() + 1) % 5;
        update();
        if (changed) changed();
        e->accept();
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {
        if (keyAt(e->pos()) != KNone) { mousePressEvent(e); return; }
        BenchModule::mouseDoubleClickEvent(e);
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override {
        static const char *tips[] = {
            QT_TRANSLATE_NOOP("Bench", "Double-clic : reglages. Molette de la souris : fonction (OFF, V, A, W, ohm)."),
            QT_TRANSLATE_NOOP("Bench", "HOLD : fige l'affichage."),
            QT_TRANSLATE_NOOP("Bench", "1F / 3F : puissance monophasee, ou puissance totale d'un triphase equilibre " "(cordon rouge sur L1, noir sur L2, pince sur L3)."),
            QT_TRANSLATE_NOOP("Bench", "Hz : affiche la frequence."),
            QT_TRANSLATE_NOOP("Bench", "Afficheur : cliquer pour passer de W a VA, var puis PF (fonction W)."),
            QT_TRANSLATE_NOOP("Bench", "Commutateur : cliquer (ou molette) pour changer de fonction."),
            QT_TRANSLATE_NOOP("Bench", "Gachette : retourner la pince (la fleche va de la source vers la charge par defaut).") };
        const Key k = keyAt(e->pos());
        setToolTip(QCoreApplication::translate("Bench", tips[k]));
        setCursor(k == KNone ? Qt::ArrowCursor : Qt::PointingHandCursor);
    }
public:
    static QString num(double x) {
        if (std::abs(x) < 5e-4) x = 0;                  // pas de « -0.000 »
        const double a = std::abs(x);
        return fmt(x, a < 10 ? 3 : (a < 100 ? 2 : (a < 1000 ? 1 : 0)));
    }
    void post(const BenchSolution &s) override {
        const bcplx uac = s.at(vp) - s.at(com);
        const double udc = s.dcAt(vp) - s.dcAt(com);
        bcplx iac(0, 0); double idc = 0;
        const int st = current(s, iac, idc);
        const double urms = std::hypot(std::abs(uac), udc), irms = std::hypot(std::abs(iac), idc);
        const bcplx sp = uac * std::conj(iac);
        // 1F : P = U I cos(phi). 3F equilibre (rouge sur L1, noir sur L2, pince sur L3) : la tension simple de la
        // phase pincee est en quadrature avec la tension composee mesuree, d'ou P = -rac(3) Im(U I*), Q = rac(3) Re(U I*).
        const double r3 = std::sqrt(3.0);
        const double P = tri3() ? -r3 * sp.imag() : sp.real() + udc * idc;
        const double Q = tri3() ? r3 * sp.real() : sp.imag();
        const double S = tri3() ? r3 * std::abs(uac) * std::abs(iac) : urms * irms, PF = S > 1e-9 ? P / S : 0;
        main_ = "---"; unit_ = ""; sub_.clear();
        const bool needI = (fn() == 2 || fn() == 3);
        if (fn() == 0) main_.clear();
        else if (fn() == 1) { main_ = num(urms); unit_ = "V"; sub_ = "TRMS AC+DC"; }
        else if (fn() == 4 && model_ == 2) { main_ = "PrGM"; unit_ = ""; sub_ = QCoreApplication::translate("Bench", "non disponible"); }
        else if (fn() == 4) {
            if (std::abs(uac) > 5 || std::abs(udc) > 5) { main_ = "OL"; unit_ = "ohm"; sub_ = QCoreApplication::translate("Bench", "circuit sous tension !"); warn = QCoreApplication::translate("Bench", "OHMMETRE SOUS TENSION"); }
            else {
                const double r = s.rdc ? s.rdc(vp, com) : 1e12;
                if (r > 5e7) { main_ = "OL"; unit_ = "ohm"; sub_ = QCoreApplication::translate("Bench", "circuit ouvert"); }
                else if (r >= 1000) { main_ = num(r / 1000.0); unit_ = "kohm"; }
                else { main_ = num(r); unit_ = "ohm"; }
            }
        }
        else if (st == 0) sub_ = QCoreApplication::translate("Bench", "Cliquez sur l'anneau, puis sur un fil");
        else if (st == 2) { main_ = "?"; warn = QCoreApplication::translate("Bench", "FIL AMBIGU"); sub_ = QCoreApplication::translate("Bench", "ce fil double une liaison interne de l'appareil"); }
        else if (fn() == 2) { main_ = num(irms); unit_ = "A"; sub_ = "TRMS AC+DC"; }
        else {
            const int g = int(params[1].value + 0.5);
            if (g == 0) { main_ = num(P); unit_ = "W"; }
            else if (g == 1) { main_ = num(S); unit_ = "VA"; }
            else if (g == 2) { main_ = num(Q); unit_ = "var"; }
            else { main_ = fmt(PF, 2); unit_ = "PF"; }
            sub_ = QStringLiteral("%1 V  %2 A").arg(num(urms), num(irms));
            if (std::abs(Q) > 0.05 * S && S > 1e-6) sub_ += (Q > 0) == (P > -0.02 * S) ? "  ind" : "  cap";
            if (P < -0.02 * S && S > 1e-6)
                sub_ += tri3() ? QCoreApplication::translate("Bench", "\nP < 0 : rouge L1, noir L2, pince L3 ?") : QCoreApplication::translate("Bench", "\nP < 0 : inverser cordons ou pince");
        }
        (void)needI;
        if (params[4].value > 0.5) sub_ = QStringLiteral("%1 Hz").arg((std::abs(uac) > 0.5 || std::abs(iac) > 1e-3) ? "50.0" : "0.0");
        const bool hold = params[2].value > 0.5;
        if (hold && !wasHold_) { hMain_ = main_; hUnit_ = unit_; hSub_ = sub_; }
        wasHold_ = hold;
        if (hold) { main_ = hMain_; unit_ = hUnit_; sub_ = hSub_; }
        const double vmax = model_ == 1 ? 1000 : 600;
        if (urms > vmax) warn = QCoreApplication::translate("Bench", "TENSION > %1 V").arg(vmax);
    }
    void lcd(QPainter *p, const QRectF &r, int big) {
        p->setPen(QPen(QColor(15, 15, 15), 2)); p->setBrush(QColor(165, 188, 155));
        p->drawRoundedRect(r, 5, 5);
        p->setPen(QColor(20, 30, 15));
        QFont m("Monospace"); m.setStyleHint(QFont::TypeWriter); m.setBold(true); m.setPointSize(big); p->setFont(m);
        p->drawText(QRectF(r.x() + 4, r.y() + 4, r.width() - 8, r.height() * 0.45), Qt::AlignRight | Qt::AlignVCenter, main_);
        m.setPointSize(10); p->setFont(m);
        p->drawText(QRectF(r.x() + 4, r.y() + r.height() * 0.46, r.width() - 8, 18), Qt::AlignRight | Qt::AlignVCenter, unit_);
        m.setPointSize(7); m.setBold(false); p->setFont(m);
        p->drawText(QRectF(r.x() + 5, r.y() + r.height() * 0.66, r.width() - 10, r.height() * 0.32), Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, sub_);
        m.setBold(true); p->setFont(m);
        QStringList flags;
        if (params[2].value > 0.5) flags << "HOLD";
        if (tri3()) flags << "3F";
        if (flip() > 0.5) flags << "INV";
        p->drawText(QRectF(r.x() + 5, r.y() + 3, 90, 12), Qt::AlignLeft, flags.join(' '));
    }
    void knob(QPainter *p, QPointF c, const QPointF &dir, double rr) {
        p->setPen(QPen(QColor(25, 25, 28), 1.5)); p->setBrush(QColor(112, 112, 118));
        p->drawEllipse(c, rr, rr);
        p->setPen(QPen(QColor(80, 80, 86), 2));
        for (int k = 0; k < 28; ++k) {                                   // molettage du bord
            const double a = k * 6.2831853 / 28;
            p->drawLine(c + QPointF(std::cos(a), std::sin(a)) * (rr - 1), c + QPointF(std::cos(a), std::sin(a)) * (rr - 5));
        }
        p->setPen(QPen(QColor(25, 25, 28), 1.5)); p->setBrush(QColor(46, 46, 50));
        p->drawEllipse(c, rr - 8, rr - 8);
        p->setPen(QPen(QColor(235, 235, 235), 5, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(c, c + dir);
    }
    void key(QPainter *p, QRectF r, const QColor &col, const QString &t, const QColor &tc = QColor(15, 15, 15)) {
        p->setPen(QPen(QColor(10, 10, 10), 1.5)); p->setBrush(col);
        p->drawRoundedRect(r, 6, 6);
        QFont k = p->font(); k.setPointSize(6); k.setBold(true); p->setFont(k);
        p->setPen(tc); p->drawText(r, Qt::AlignCenter, t);
    }
    void paintExtra(QPainter *p) override {
        paintDeco(p, model_ == 1 ? QStringLiteral("1000 V CAT IV   1000 A") : (model_ == 0 ? QStringLiteral("600 V CAT IV   600 A") : QStringLiteral("600 V CAT III   1000 A")));
        QFont f = p->font(); f.setBold(true); f.setPointSize(8); p->setFont(f);
        const QColor white(236, 236, 236), yellow(232, 200, 40);
        if (model_ != 2) {
            const QPointF dc(150, 232);
            struct L { const char *t; QPointF v; QColor c; };
            const L labs[5] = { {"OFF", QPointF(0, 58), white}, {"V", QPointF(-56, 42), white}, {"A", QPointF(-66, -10), white},
                                {"W", QPointF(-52, -40), white}, {"ohm", QPointF(-66, 16), yellow} };
            for (int k = 0; k < 5; ++k) { p->setPen(labs[k].c); p->drawText(QRectF(dc.x() + labs[k].v.x() - 24, dc.y() + labs[k].v.y() - 8, 48, 16), Qt::AlignCenter, labs[k].t); }
            p->setPen(white); f.setPointSize(6); p->setFont(f);
            p->drawText(QRectF(36, 178, 70, 12), Qt::AlignLeft, "VA var PF");
            const int fi = std::max(0, std::min(4, fn()));
            QPointF d = labs[fi].v; if (fi == 0) d = QPointF(0, 40);
            const double len = std::hypot(d.x(), d.y());
            knob(p, dc, d / len * 28.0, 42);
            // touches
            key(p, QRectF(42, 322, 48, 24), QColor(70, 130, 215), "HOLD", QColor(255, 255, 255));
            key(p, QRectF(104, 322, 48, 24), yellow, QStringLiteral("1F/3F"));
            key(p, QRectF(166, 322, 48, 24), QColor(46, 46, 50), model_ == 1 ? "^" : "*", white);
            key(p, QRectF(42, 356, 48, 24), QColor(46, 46, 50), "MAX/MIN", white);
            key(p, QRectF(104, 356, 48, 24), QColor(190, 190, 195), "Hz");
            key(p, QRectF(166, 356, 48, 24), QColor(46, 46, 50), model_ == 1 ? "v" : "REL", white);
            lcd(p, QRectF(44, 394, 162, 106), 21);
            p->setPen(QPen(QColor(200, 30, 35), 4)); p->setBrush(Qt::NoBrush);        // anneau rouge de la borne V+
            p->drawEllipse(QPointF(170, 525), 17, 17);
        } else {
            const QPointF dc(135, 244);
            struct L { const char *t; QPointF v; };
            const L labs[5] = { {"OFF", QPointF(0, -56)}, {"V", QPointF(-62, -38)}, {"A", QPointF(-72, -8)}, {"W", QPointF(-70, 24)}, {"PRGM", QPointF(-30, 56)} };
            p->setPen(white);
            for (int k = 0; k < 4; ++k) p->drawText(QRectF(dc.x() + labs[k].v.x() - 24, dc.y() + labs[k].v.y() - 8, 48, 16), Qt::AlignCenter, labs[k].t);
            p->drawText(QRectF(60, 292, 150, 14), Qt::AlignCenter, "PRGM");
            key(p, QRectF(172, 178, 44, 18), QColor(110, 120, 190), "HOLD", white);
            const int fi = std::max(0, std::min(4, fn()));
            QPointF d = labs[fi].v; if (fi == 0) d = QPointF(0, -40); if (fi == 4) d = QPointF(-24, 40);
            const double len = std::hypot(d.x(), d.y());
            knob(p, dc, d / len * 28.0, 42);
            p->setPen(Qt::NoPen); p->setBrush(QColor(168, 174, 180));                 // boitier translucide de l'afficheur
            p->drawRoundedRect(QRectF(30, 322, 190, 168), 8, 8);
            lcd(p, QRectF(44, 336, 162, 140), 22);
            p->setBrush(QColor(28, 28, 30));                                          // clavier
            p->drawRoundedRect(QRectF(30, 498, 190, 56), 8, 8);
            const char *kl[8] = {"MIN", "SMOOTH", "HARM", "^", "AC/DC", "Hz", "v", ""};
            for (int k = 0; k < 8; ++k) {
                if (!kl[k][0]) continue;
                key(p, QRectF(38 + (k % 4) * 44, 506 + (k / 4) * 24, 38, 18), QColor(58, 58, 62), kl[k], white);
            }
        }
    }
    int model_;
    BenchSocket *com, *vp;
    QString main_, unit_, sub_, hMain_, hUnit_, hSub_;
    bool wasHold_ = false;
};

// ---- Pince de courant (sortie vers l'oscilloscope) ---------------------------------------------------------------
class CurrentProbe : public ClampBase {
public:
    CurrentProbe() : ClampBase(QCoreApplication::translate("Bench", "Pince de courant (sortie oscillo)"), 250, 330, QColor(58, 58, 62)) {
        out = addSocket("Sortie", QColor(150, 150, 155), 125, 285);
        params = { {QCoreApplication::translate("Bench", "Sensibilite"), "V/A", 0.001, 10, 0.1, 0.05, 3},
                   {QCoreApplication::translate("Bench", "Sens de la pince (0 normal, 1 inverse)"), "", 0, 1, 0, 1, 0} };
        out->scale = [this] { return 1.0 / params[0].value; };
        out->unit = "A";
        out->source = [this](const BenchSolution &s) {
            bcplx I(0, 0); double d = 0;
            return current(s, I, d) == 1 ? I * params[0].value : bcplx(0, 0);
        };
        out->sourceDc = [this](const BenchSolution &s) {
            bcplx I(0, 0); double d = 0;
            return current(s, I, d) == 1 ? d * params[0].value : 0.0;
        };
        flipIdx = 1;
    }
    void paintExtra(QPainter *p) override {
        paintDeco(p, QStringLiteral("CAT III   100 A"));
        p->setPen(QColor(236, 236, 236));
        QFont f = p->font(); f.setPointSize(9); f.setBold(true); p->setFont(f);
        p->drawText(QRectF(30, 190, 190, 18), Qt::AlignCenter, QStringLiteral("%1 V/A").arg(fmt(params[0].value, 3)));
        f.setBold(false); f.setPointSize(7); p->setFont(f);
        p->drawText(QRectF(30, 214, 190, 40), Qt::AlignCenter | Qt::TextWordWrap,
                    wire ? QCoreApplication::translate("Bench", "Pince posee sur un fil") : QCoreApplication::translate("Bench", "Cliquez sur l'anneau, puis sur un fil"));
    }
    BenchSocket *out;
};

// ---- Transformateurs : enroulements accessibles (bornes U1-U2 / u1-u2), a coupler en etoile ou en triangle ----
// Modele : deux enroulements couples (R + L propres, mutuelle M), inverses en matrice d'admittance.
struct TrafoModel {
    double sn, u1, u2, ucc, ur, i0;      // VA, V, V, %, %, %
    double r1 = 0, r2 = 0;
    bcplx y11, y12, y22;
    void build() {
        const double w = PI2 * BenchWindow::kFreq, n = u2 / u1;
        const double zb = u1 * u1 / sn, xcc = std::sqrt(std::max(1e-12, std::pow(ucc / 100.0 * zb, 2) - std::pow(ur / 100.0 * zb, 2)));
        const double i1n = sn / u1, xm = u1 / std::max(1e-6, i0 / 100.0 * i1n);
        r1 = ur / 100.0 * zb / 2; r2 = r1 * n * n;
        const double lm = xm / w, ls1 = xcc / 2 / w, ls2 = xcc / 2 / w * n * n;
        const bcplx z11(r1, w * (lm + ls1)), z22(r2, w * (n * n * lm + ls2)), z12(0, w * n * lm);
        const bcplx det = z11 * z22 - z12 * z12;
        y11 = z22 / det; y22 = z11 / det; y12 = -z12 / det;
    }
    // stampe 4 noeuds [p1,p2,s1,s2] en admittances deux a deux
    void stamp(BenchSocket *p1, BenchSocket *p2, BenchSocket *s1, BenchSocket *s2, std::vector<BenchElem> &el) const {
        BenchSocket *nd[4] = {p1, p2, s1, s2};
        const double B[2][4] = {{1, -1, 0, 0}, {0, 0, 1, -1}};
        const bcplx Y[2][2] = {{y11, y12}, {y12, y22}};
        bcplx Y4[4][4];
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 4; ++j) {
                bcplx s(0, 0);
                for (int a = 0; a < 2; ++a) for (int b = 0; b < 2; ++b) s += B[a][i] * Y[a][b] * B[b][j];
                Y4[i][j] = s;
            }
        for (int i = 0; i < 4; ++i)
            for (int j = i + 1; j < 4; ++j) {
                double ydc = -1;
                if (i == 0 && j == 1) ydc = 1.0 / std::max(r1, 1e-3);
                else if (i == 2 && j == 3) ydc = 1.0 / std::max(r2, 1e-3);
                else ydc = 0.0;
                el.push_back({nd[i], nd[j], -Y4[i][j], ydc});
            }
    }
    bcplx i1(bcplx v1, bcplx v2) const { return y11 * v1 + y12 * v2; }
    bcplx i2(bcplx v1, bcplx v2) const { return y12 * v1 + y22 * v2; }
};

class Trafo : public BenchModule {
public:
    Trafo() : BenchModule(QCoreApplication::translate("Bench", "Transformateur monophase"), 300, 270, QColor(120, 128, 138)) {
        p1 = addSocket("U1", cRed, w / 2.0 - 30, 55);
        p2 = addSocket("U2", cBlack, w / 2.0 + 30, 55);
        s1 = addSocket("u1", cRed, w / 2.0 - 30, h - 62);
        s2 = addSocket("u2", cBlack, w / 2.0 + 30, h - 62);
        pe = addSocket("PE", cPE, 26, h / 2.0);                 // masse de la carcasse (borne de terre)
        params = { {QCoreApplication::translate("Bench", "Puissance apparente"), "VA", 50, 20000, 1000.0, 50, 0},
                   {QCoreApplication::translate("Bench", "Tension primaire"), "V", 10, 1000, 230, 5, 0},
                   {QCoreApplication::translate("Bench", "Tension secondaire"), "V", 5, 1000, 115.0, 5, 0},
                   {QCoreApplication::translate("Bench", "Tension de court-circuit"), "%", 1, 20, 5, 0.5, 1},
                   {QCoreApplication::translate("Bench", "Pertes Joule nominales"), "%", 0.2, 10, 2, 0.1, 1},
                   {QCoreApplication::translate("Bench", "Courant a vide"), "%", 0.5, 20, 3, 0.5, 1} };
    }
    TrafoModel model() const {
        TrafoModel m{params[0].value, params[1].value, params[2].value, params[3].value, 0, params[5].value};
        m.ur = std::min(params[4].value, params[3].value * 0.95);
        m.build();
        return m;
    }
    void elements(std::vector<BenchElem> &el) override { model().stamp(p1, p2, s1, s2, el); }
    void post(const BenchSolution &sol) override {
        const TrafoModel m = model();
        const bcplx v1 = sol.at(p1) - sol.at(p2), v2 = sol.at(s1) - sol.at(s2);
        i1 = std::abs(m.i1(v1, v2)); i2 = std::abs(m.i2(v1, v2));
        i1n = params[0].value / params[1].value; i2n = params[0].value / params[2].value;
        warn = (i1 > 1.1 * i1n || i2 > 1.1 * i2n) ? QCoreApplication::translate("Bench", "SURCHARGE  I1 = %1 A  I2 = %2 A").arg(fmt(i1, 1)).arg(fmt(i2, 1)) : QString();
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QPen(QColor(235, 235, 235), 2));
        p->setBrush(Qt::NoBrush);
        const double cx = (p1->pos().x() + p2->pos().x()) / 2;
        for (int side = 0; side < 2; ++side) {
            const double yc = side == 0 ? 112 : h - 112, ys = side == 0 ? 55 : h - 62;
            p->drawLine(QPointF(cx - 30, ys), QPointF(cx - 30, yc));
            p->drawLine(QPointF(cx + 30, ys), QPointF(cx + 30, yc));
            QPainterPath pa; pa.moveTo(cx - 30, yc);
            for (int i = 0; i < 6; ++i) pa.arcTo(QRectF(cx - 30 + i * 10, yc - 8, 10, 16), 180, -180);
            p->drawPath(pa);
        }
        p->drawLine(QPointF(cx - 34, h / 2.0 - 6), QPointF(cx + 34, h / 2.0 - 6));
        p->drawLine(QPointF(cx - 34, h / 2.0 + 2), QPointF(cx + 34, h / 2.0 + 2));
        QFont f = p->font(); f.setPointSize(8); p->setFont(f);
        p->setPen(QColor(240, 240, 240));
        p->drawText(QRectF(6, 24, w - 12, 16), Qt::AlignCenter,
                    QStringLiteral("%1 VA   %2 V / %3 V   ucc %4 %").arg(fmt(params[0].value, 0)).arg(fmt(params[1].value, 0))
                        .arg(fmt(params[2].value, 0)).arg(fmt(params[3].value, 1)));
        p->drawText(QRectF(6, h - 32, w - 12, 14), Qt::AlignCenter,
                    QCoreApplication::translate("Bench", "I1 = %1 A (nom. %2)    I2 = %3 A (nom. %4)").arg(fmt(i1, 2)).arg(fmt(i1n, 2)).arg(fmt(i2, 2)).arg(fmt(i2n, 2)));
    }
    QString plateHtml() const override {
        const double sn = params[0].value, u1 = params[1].value, u2 = params[2].value;
        return QCoreApplication::translate("Bench", "<h3>TRANSFORMATEUR MONOPHASE</h3>"
            "<table border='1' cellspacing='0' cellpadding='4'>"
            "<tr><td>Puissance</td><td><b>%1 kVA</b></td><td>Frequence</td><td><b>50 Hz</b></td></tr>"
            "<tr><td>Primaire</td><td><b>%2 V</b></td><td colspan='2'>Courant nominal</td><td colspan='2'><b>%3 A</b></td></tr>"
            "<tr><td>Secondaire</td><td><b>%4 V</b></td><td colspan='2'>Courant nominal</td><td colspan='2'><b>%5 A</b></td></tr>"
            "<tr><td>Tension de court-circuit</td><td><b>%6 %</b></td><td colspan='2'>Courant a vide</td><td colspan='2'><b>%7 %</b></td></tr></table>"
            "<p>Primaire U1 - U2, secondaire u1 - u2.</p>")
            .arg(fmt(sn / 1000.0, 2)).arg(fmt(u1, 0)).arg(fmt(sn / u1, 2)).arg(fmt(u2, 0)).arg(fmt(sn / u2, 2))
            .arg(fmt(params[3].value, 1)).arg(fmt(params[5].value, 1));
    }
    BenchSocket *p1, *p2, *s1, *s2;
    double i1 = 0, i2 = 0, i1n = 0, i2n = 0;
    BenchSocket *pe = nullptr;
};

// Inversion d'une matrice complexe n x n (Gauss-Jordan, pivot partiel) : utilisee pour le transformateur
// triphase a enroulements segmentes, ou chaque colonne couple plusieurs bobinages a un meme flux.
static bool invertComplex(int n, std::vector<bcplx> &a)
{
    std::vector<bcplx> inv(n * n, bcplx(0, 0));
    for (int i = 0; i < n; ++i) inv[i * n + i] = bcplx(1, 0);
    for (int c = 0; c < n; ++c) {
        int piv = c;
        for (int r = c + 1; r < n; ++r) if (std::abs(a[r * n + c]) > std::abs(a[piv * n + c])) piv = r;
        if (std::abs(a[piv * n + c]) < 1e-15) return false;
        if (piv != c)
            for (int k = 0; k < n; ++k) { std::swap(a[c * n + k], a[piv * n + k]); std::swap(inv[c * n + k], inv[piv * n + k]); }
        const bcplx d = a[c * n + c];
        for (int k = 0; k < n; ++k) { a[c * n + k] /= d; inv[c * n + k] /= d; }
        for (int r = 0; r < n; ++r) {
            if (r == c) continue;
            const bcplx f = a[r * n + c];
            if (f == bcplx(0, 0)) continue;
            for (int k = 0; k < n; ++k) { a[r * n + k] -= f * a[c * n + k]; inv[r * n + k] -= f * inv[c * n + k]; }
        }
    }
    a = inv;
    return true;
}

// ---- Transformateur triphase du laboratoire (panneau SFME photographie) ------------------------
// Une colonne du vrai appareil porte :
//   - au primaire UN enroulement a prises, bornes A0 A1 A2 A3 (3 troncons en serie) ;
//   - au secondaire DEUX enroulements independants, bornes a1-a2 et a3-a4 (a2 et a3 ne sont pas
//     relies entre eux). Ce sont ces deux demi-enroulements qui permettent de realiser les couplages
//     en zigzag du cours (Yz, Dz), impossibles avec un secondaire d'un seul tenant.
// Les 5 bobines d'une colonne partagent le flux de cette colonne : elles sont couplees entre elles par
// une matrice d'admittance 5x5. L'eleve realise lui-meme etoile / triangle / zigzag avec des fils entre
// les prises, exactement comme sur l'appareil reel ; l'indice horaire n'est pas choisi dans un menu, il
// est MESURE a partir des tensions calculees (outil "Indice horaire" du menu Outils).
struct SegTrafoModel {
    double sn, u1, u2w, ucc, ur, i0;    // VA/colonne, primaire complet, UN enroulement secondaire, %, %, %
    double r1 = 0, r2 = 0;              // resistance d'un troncon primaire / d'un enroulement secondaire
    bcplx Y[5][5];
    void build() {
        const double w = PI2 * BenchWindow::kFreq;
        const double u1s = std::max(1e-6, u1);
        const double nfull = 2.0 * u2w / u1s;          // secondaire complet (2 bobines) / primaire complet
        const double g = 3.0 * u2w / u1s;              // spires d'une bobine secondaire (1 = 1 troncon primaire)
        const double zb = u1 * u1 / sn;
        const double xcc = std::sqrt(std::max(1e-12, std::pow(ucc / 100.0 * zb, 2) - std::pow(ur / 100.0 * zb, 2)));
        const double i1n = sn / u1s, xm = u1 / std::max(1e-6, i0 / 100.0 * i1n);
        const double r1t = ur / 100.0 * zb / 2, r2t = r1t * nfull * nfull;
        r1 = r1t / 3.0; r2 = r2t / 2.0;
        // lm est l'inductance magnetisante d'UNE spire-unite : le primaire complet vaut 3 unites, donc
        // (3)^2.w.lm doit redonner la reactance magnetisante xm de l'enroulement complet.
        const double lm = xm / (9.0 * w);
        const double ls1 = (xcc / 2 / w) / 3.0, ls2 = (xcc / 2 / w * nfull * nfull) / 2.0;
        const double a[5] = {1, 1, 1, g, g};
        const double rr[5] = {r1, r1, r1, r2, r2};
        const double ll[5] = {ls1, ls1, ls1, ls2, ls2};
        std::vector<bcplx> Z(25, bcplx(0, 0));
        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 5; ++j)
                Z[i * 5 + j] = (i == j) ? bcplx(rr[i], w * (lm * a[i] * a[i] + ll[i])) : bcplx(0, w * lm * a[i] * a[j]);
        invertComplex(5, Z);
        for (int i = 0; i < 5; ++i) for (int j = 0; j < 5; ++j) Y[i][j] = Z[i * 5 + j];
    }
    // noeuds (8) : 0..3 = A0 A1 A2 A3 ; 4..7 = a1 a2 a3 a4. Bobines : (0,1) (1,2) (2,3) au primaire,
    // (4,5) et (6,7) au secondaire -- rien entre 5 et 6, les deux bobines sont separees.
    void stamp(BenchSocket *nd[8], std::vector<BenchElem> &el) const {
        static const int wa[5] = {0, 1, 2, 4, 6}, wb[5] = {1, 2, 3, 5, 7};
        const double rseg[5] = {r1, r1, r1, r2, r2};
        auto b = [&](int k, int node) -> double { return wa[k] == node ? 1.0 : (wb[k] == node ? -1.0 : 0.0); };
        for (int i = 0; i < 8; ++i)
            for (int j = i + 1; j < 8; ++j) {
                bcplx y(0, 0);
                for (int p = 0; p < 5; ++p) {
                    const double bi = b(p, i);
                    if (bi == 0.0) continue;
                    for (int q = 0; q < 5; ++q) { const double bj = b(q, j); if (bj != 0.0) y += bi * Y[p][q] * bj; }
                }
                if (std::abs(y) < 1e-15) continue;
                int seg = -1;
                for (int p = 0; p < 5; ++p) if ((wa[p] == i && wb[p] == j) || (wa[p] == j && wb[p] == i)) seg = p;
                el.push_back({nd[i], nd[j], -y, seg >= 0 ? 1.0 / std::max(1e-6, rseg[seg]) : 0.0});
            }
    }
};

// Bornes de ligne d'un cote d'un transformateur triphase : le triplet (une prise par colonne, sur trois
// reseaux distincts) qui donne les plus grandes tensions entre lui. En etoile ce sont les extremites
// libres, en triangle les sommets : les bornes ou l'on mesure. Faux si les colonnes ne sont pas reliees.
static bool triLineTerminals(BenchSocket *const taps[3][4], const BenchSolution &sol, BenchSocket *line[3], bcplx v[3],
                             const int sel[3] = nullptr)
{
    // une prise est « de sortie » si un fil la relie a un AUTRE appareil (charge, pupitre, appareil de
    // mesure) : en triangle, chaque sommet porte deux prises (a1 et c4 par exemple) et c'est le fil qui
    // part vers l'exterieur qui dit laquelle est la borne a. Sans fil exterieur : la prise choisie par
    // l'etudiant (sel), sinon le debut d'enroulement (plus petit numero).
    auto external = [](BenchSocket *s) {
        for (BenchWire *w : s->wires) {
            BenchSocket *o = (w->a == s) ? w->b : w->a;
            if (o && o->module != s->module) return 1;
        }
        return 0;
    };
    double best = -1;
    for (int t0 = 0; t0 < 4; ++t0) for (int t1 = 0; t1 < 4; ++t1) for (int t2 = 0; t2 < 4; ++t2) {
        const int tt[3] = {t0, t1, t2};
        bool skip = false;
        for (int k = 0; k < 3; ++k) if (sel && sel[k] >= 0 && sel[k] != tt[k]) skip = true;
        if (skip) continue;
        BenchSocket *so[3] = {taps[0][t0], taps[1][t1], taps[2][t2]};
        if (so[0]->net < 0 || so[1]->net < 0 || so[2]->net < 0) continue;
        if (so[0]->net == so[1]->net || so[1]->net == so[2]->net || so[0]->net == so[2]->net) continue;
        const bcplx a = sol.at(so[0]), b = sol.at(so[1]), c = sol.at(so[2]);
        double score = std::abs(a - b) + std::abs(b - c) + std::abs(c - a);
        score = std::round(score * 10.0) / 10.0 + 1e6 * (external(so[0]) + external(so[1]) + external(so[2]));
        if (score > best + 1e-9) { best = score; for (int k = 0; k < 3; ++k) line[k] = so[k]; v[0] = a; v[1] = b; v[2] = c; }
    }
    return best > 0;
}

class TrafoTri : public BenchModule {
public:
    // Dessine d'apres le panneau reel du labo (SFME) : secondaire en haut (douilles noires, bornes
    // a1..a4 en DEUX bobines separees), plaque signaletique au centre, primaire en bas (douilles
    // rouges, bornes A0..A3 d'un seul enroulement a prises), voyant vert et boulons de fixation.
    TrafoTri() : BenchModule(QCoreApplication::translate("Bench", "Transformateur triphase"), 660, 420, QColor(234, 230, 219)) {
        const char pn[3] = {'A', 'B', 'C'}, sn[3] = {'a', 'b', 'c'};
        const double x0 = 72, dx = 196, dt = 27;
        for (int k = 0; k < 3; ++k) {
            const double gx = x0 + dx * k;
            for (int t = 0; t < 4; ++t) {
                // l'ordre de creation ne change pas (compatibilite des fichiers enregistres) : seuls
                // les noms et les positions suivent desormais ceux du panneau reel.
                nP[k][t] = addSocket(QStringLiteral("%1%2").arg(QChar(pn[k])).arg(t), cRed, gx + dt * t, h - 96);
                nS[k][t] = addSocket(QStringLiteral("%1%2").arg(QChar(sn[k])).arg(t + 1), QColor(48, 48, 52), gx + dt * t, 78);
            }
        }
        pe = addSocket("PE", cPE, 44, h / 2.0 + 52);          // borne de terre de la carcasse
        params = { {QCoreApplication::translate("Bench", "Puissance apparente"), "VA", 50, 20000, 3000.0, 50, 0},
                   {QCoreApplication::translate("Bench", "Tension primaire (enroulement complet A0-A3)"), "V", 10, 1000, 230, 5, 0},
                   {QCoreApplication::translate("Bench", "Tension par enroulement secondaire (a1-a2)"), "V", 1, 1000, 125.0, 5, 0},
                   {QCoreApplication::translate("Bench", "Tension de court-circuit"), "%", 1, 20, 5, 0.5, 1},
                   {QCoreApplication::translate("Bench", "Pertes Joule nominales"), "%", 0.2, 10, 2, 0.1, 1},
                   {QCoreApplication::translate("Bench", "Courant a vide"), "%", 0.5, 20, 3, 0.5, 1} };
    }
    double u2full() const { return 2.0 * params[2].value; }      // les deux bobines secondaires en serie
    SegTrafoModel model() const {
        SegTrafoModel m{params[0].value / 3.0, params[1].value, params[2].value, params[3].value, 0, params[5].value};
        m.ur = std::min(params[4].value, params[3].value * 0.95);
        m.build();
        return m;
    }
    void elements(std::vector<BenchElem> &el) override {
        const SegTrafoModel m = model();
        for (int k = 0; k < 3; ++k) {
            BenchSocket *nd[8] = {nP[k][0], nP[k][1], nP[k][2], nP[k][3], nS[k][0], nS[k][1], nS[k][2], nS[k][3]};
            m.stamp(nd, el);
        }
    }
    void post(const BenchSolution &sol) override {
        // tensions composees U AB et U ab entre les bornes de ligne reellement cablees (etoile, triangle...)
        BenchSocket *lp[3], *ls[3];
        bcplx Vp[3], Vs[3];
        bcplx vp(0, 0), vs(0, 0);
        if (triLineTerminals(nP, sol, lp, Vp, lineSel[0])) vp = Vp[0] - Vp[1];
        if (triLineTerminals(nS, sol, ls, Vs, lineSel[1])) vs = Vs[0] - Vs[1];
        uP = std::abs(vp); uS = std::abs(vs);
        if (uP > 1.0 && uS > 0.5) {
            // indice horaire = retard de U ab sur U AB, en heures de 30 deg
            double d = std::fmod(qRadiansToDegrees(std::arg(vp) - std::arg(vs)), 360.0);
            if (d < 0) d += 360.0;
            indice = int(std::lround(d / 30.0)) % 12;
            indiceOk = true;
        } else indiceOk = false;
        // ordre de grandeur des courants : modele simple applique a l'enroulement complet de chaque
        // colonne (secondaire = les deux bobines en serie).
        TrafoModel sm{params[0].value / 3.0, params[1].value, u2full(), params[3].value, 0, params[5].value};
        sm.ur = std::min(params[4].value, params[3].value * 0.95);
        sm.build();
        double ip = 0, is = 0;
        for (int k = 0; k < 3; ++k) {
            const bcplx v1 = sol.at(nP[k][0]) - sol.at(nP[k][3]);
            const bcplx v2 = (sol.at(nS[k][0]) - sol.at(nS[k][1])) + (sol.at(nS[k][2]) - sol.at(nS[k][3]));
            ip = std::max(ip, std::abs(sm.i1(v1, v2)));
            is = std::max(is, std::abs(sm.i2(v1, v2)));
        }
        i1n = params[0].value / 3.0 / params[1].value;
        i2n = params[0].value / 3.0 / std::max(1e-6, u2full());
        i1 = ip; i2 = is;
        warn = (ip > 1.1 * i1n || is > 1.1 * i2n) ? QCoreApplication::translate("Bench", "SURCHARGE  I1 = %1 A  I2 = %2 A").arg(fmt(ip, 1)).arg(fmt(is, 1)) : QString();
    }
    // bobine dessinee comme sur le panneau : trait de base + bosses. dir = +1 : bosses vers le bas.
    void coil(QPainter *p, double x1, double x2, double yb, int dir, int bumps) const {
        const double step = (x2 - x1) / bumps;
        QPainterPath pa; pa.moveTo(x1, yb);
        for (int i = 0; i < bumps; ++i)
            pa.arcTo(QRectF(x1 + i * step, yb - 7, step, 14), 180, dir > 0 ? -180 : 180);
        p->drawPath(pa);
    }
    void paintExtra(QPainter *p) override {
        const QColor ink(32, 48, 120), coilCol(188, 86, 70), steel(150, 150, 150);
        QFont f = p->font();
        // boulons de fixation du panneau
        p->setPen(QPen(QColor(120, 120, 120), 1));
        p->setBrush(QColor(176, 176, 176));
        for (double bx : {26.0, w - 26.0})
            for (double by : {16.0, h - 16.0}) p->drawEllipse(QPointF(bx, by), 6, 6);
        for (double by : {h / 2.0 - 30, h / 2.0 + 30}) { p->drawEllipse(QPointF(20, by), 6, 6); p->drawEllipse(QPointF(w - 20, by), 6, 6); }
        // voyant de mise sous tension
        p->setBrush(QColor(236, 226, 90));
        p->setPen(QPen(QColor(150, 145, 60), 1.4));
        p->drawEllipse(QPointF(44, h / 2.0), 11, 11);
        p->setBrush(uP > 1.0 ? QColor(70, 210, 90) : QColor(40, 90, 50));
        p->setPen(Qt::NoPen);
        p->drawEllipse(QPointF(44, h / 2.0), 6, 6);

        // ---- secondaire (en haut) : deux bobines separees par colonne ----
        f.setPointSize(9); f.setBold(true); p->setFont(f);
        p->setPen(ink);
        p->drawText(QRectF(0, h / 2.0 - 64, w, 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "Secondaire"));
        for (int k = 0; k < 3; ++k) {
            const double x[4] = {nS[k][0]->pos().x(), nS[k][1]->pos().x(), nS[k][2]->pos().x(), nS[k][3]->pos().x()};
            p->setPen(QPen(coilCol, 1.6));
            p->setBrush(Qt::NoBrush);
            for (int b = 0; b < 2; ++b) {                 // bobine a1-a2 puis bobine a3-a4
                const double xa = x[2 * b], xb = x[2 * b + 1];
                coil(p, xa, xb, 54, -1, 3);
                p->drawLine(QPointF(xa, 54), QPointF(xa, 66));
                p->drawLine(QPointF(xb, 54), QPointF(xb, 66));
            }
            f.setPointSize(7); f.setBold(false); p->setFont(f);
            p->setPen(coilCol);
            for (int b = 0; b < 2; ++b)
                p->drawText(QRectF((x[2 * b] + x[2 * b + 1]) / 2.0 - 24, 32, 48, 12), Qt::AlignCenter,
                            QStringLiteral("%1 V").arg(fmt(params[2].value, 0)));
        }
        // ---- primaire (en bas) : un seul enroulement a prises ----
        f.setPointSize(9); f.setBold(true); p->setFont(f);
        p->setPen(ink);
        p->drawText(QRectF(0, h / 2.0 + 36, w, 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "Primaire"));
        for (int k = 0; k < 3; ++k) {
            const double xa = nP[k][0]->pos().x(), xd = nP[k][3]->pos().x();
            p->setPen(QPen(coilCol, 1.6));
            p->setBrush(Qt::NoBrush);
            coil(p, xa, xd, h - 52, +1, 9);
            for (int t = 0; t < 4; ++t) {                 // chaque prise est reliee a l'enroulement
                const double x = nP[k][t]->pos().x();
                p->drawLine(QPointF(x, h - 72), QPointF(x, h - 52));   // part sous l etiquette de la douille
            }
            p->setBrush(coilCol); p->setPen(Qt::NoPen);
            for (int t = 0; t < 4; ++t) p->drawEllipse(QPointF(nP[k][t]->pos().x(), h - 52), 2.0, 2.0);
            p->setBrush(QColor(40, 40, 40));
            p->drawEllipse(QPointF(xa - 12, h - 52), 3.4, 3.4);   // repere de debut d'enroulement
        }
        // ---- plaque signaletique au centre ----
        const QRectF pl(w / 2.0 - 118, h / 2.0 - 46, 236, 62);
        p->setPen(QPen(QColor(25, 25, 25), 1.2));
        p->setBrush(QColor(38, 38, 40));
        p->drawRect(pl);
        p->setPen(QColor(222, 222, 222));
        f.setPointSize(7); f.setBold(true); p->setFont(f);
        p->drawText(QRectF(pl.left(), pl.top() + 2, pl.width(), 12), Qt::AlignCenter, QStringLiteral("TRANSFORMATEUR   SFME  PANTIN"));
        f.setBold(false); p->setFont(f);
        p->drawText(QRectF(pl.left() + 6, pl.top() + 16, pl.width() - 12, 12), Qt::AlignLeft,
                    QStringLiteral("kVA %1      PHASE 3      Hz 50").arg(fmt(params[0].value / 1000.0, 2)));
        p->drawText(QRectF(pl.left() + 6, pl.top() + 28, pl.width() - 12, 12), Qt::AlignLeft,
                    QStringLiteral("V %1 / %2 (2 x %3)").arg(fmt(params[1].value, 0)).arg(fmt(u2full(), 0)).arg(fmt(params[2].value, 0)));
        p->drawText(QRectF(pl.left() + 6, pl.top() + 40, pl.width() - 12, 12), Qt::AlignLeft,
                    QStringLiteral("A %1 / %2      ucc %3 %").arg(fmt(i1n, 2)).arg(fmt(i2n, 2)).arg(fmt(params[3].value, 1)));
        // ---- releves : sous la plaque, la seule bande que les fils ne traversent pas ----
        f.setPointSize(8); p->setFont(f);
        p->setPen(QColor(60, 70, 95));
        p->drawText(QRectF(6, h / 2.0 + 20, w - 12, 14), Qt::AlignCenter,
                    QCoreApplication::translate("Bench", "I1 = %1 A      I2 = %2 A      indice horaire : %3")
                        .arg(fmt(i1, 2)).arg(fmt(i2, 2))
                        .arg(indiceOk ? QStringLiteral("%1 h").arg(indice) : QCoreApplication::translate("Bench", "- (primaire non alimente)")));
    }
    QString plateHtml() const override {
        const double sn = params[0].value, u1 = params[1].value, u2 = params[2].value;
        return QCoreApplication::translate("Bench", "<h3>TRANSFORMATEUR TRIPHASE (SFME)</h3>"
            "<table border='1' cellspacing='0' cellpadding='4'>"
            "<tr><td>Puissance</td><td><b>%1 kVA</b></td><td>Phases</td><td><b>TRI</b></td><td>Frequence</td><td><b>50 Hz</b></td></tr>"
            "<tr><td>Primaire A0-A3 (enroulement complet)</td><td><b>%2 V</b></td><td colspan='2'>Courant nominal</td><td colspan='2'><b>%3 A</b></td></tr>"
            "<tr><td>Secondaire : 2 bobines de</td><td><b>%4 V</b></td><td colspan='2'>soit a1-a2 + a3-a4</td><td colspan='2'><b>%5 V</b></td></tr>"
            "<tr><td>Tension de court-circuit</td><td><b>%6 %</b></td><td colspan='2'>Courant a vide</td><td colspan='2'><b>%7 %</b></td></tr></table>"
            "<p>Chaque colonne reproduit le panneau du laboratoire :</p>"
            "<ul><li><b>Primaire</b> : un seul enroulement a prises, bornes <b>A0 A1 A2 A3</b> "
            "(3 troncons en serie, les prises intermediaires permettent de changer la tension).</li>"
            "<li><b>Secondaire</b> : <b>deux enroulements independants</b>, bornes <b>a1-a2</b> et "
            "<b>a3-a4</b> (a2 et a3 ne sont pas relies). Ce sont eux qui permettent le <b>zigzag</b> : "
            "une demi-bobine sur une colonne, l'autre sur la colonne voisine.</li></ul>"
            "<p>Realisez etoile, triangle ou zigzag avec des fils entre les prises : l'indice horaire "
            "n'est pas choisi, il se mesure (menu <b>Outils &gt; Indice horaire</b>).</p>")
            .arg(fmt(sn / 1000.0, 2)).arg(fmt(u1, 0)).arg(fmt(sn / 3.0 / u1, 2)).arg(fmt(u2, 0)).arg(fmt(u2full(), 0))
            .arg(fmt(params[3].value, 1)).arg(fmt(params[5].value, 1));
    }
    BenchSocket *nP[3][4], *nS[3][4];
    double i1 = 0, i2 = 0, i1n = 0, i2n = 0, uP = 0, uS = 0;
    int indice = 0;
    bool indiceOk = false;
    int lineSel[2][3] = {{-1, -1, -1}, {-1, -1, -1}};   // bornes de ligne imposees (-1 : automatique)
    BenchSocket *pe = nullptr;
};

// =====================================================================================
//  Plaques de couplage des chariots (dessinees comme les plaques gravees : bornes et barrettes)
// =====================================================================================
static const QColor kInk(238, 230, 205);          // gravure claire sur plaque noire
static const QColor kInkOn(110, 235, 120);        // couplage realise en ce moment sur le chariot

static void inkText(QPainter *p, const QRectF &r, const QString &t, double px, int flags = Qt::AlignCenter,
                    const QColor &c = kInk, bool bold = true)
{
    QFont f = p->font(); f.setPixelSize(qMax(3, qRound(px))); f.setBold(bold); p->setFont(f);
    p->setPen(c);
    p->drawText(r, flags | Qt::TextDontClip, t);
}
static void plateFrame(QPainter *p, const QRectF &r)
{
    const double u = qMax(0.6, r.height() / 80.0);
    p->setPen(QPen(QColor(196, 176, 116), u));
    p->setBrush(QColor(16, 16, 18));
    p->drawRect(r);
    p->setPen(Qt::NoPen); p->setBrush(QColor(196, 176, 116));
    for (const QPointF &c : {r.topLeft() + QPointF(3 * u, 3 * u), r.topRight() + QPointF(-3 * u, 3 * u),
                             r.bottomLeft() + QPointF(3 * u, -3 * u), r.bottomRight() + QPointF(-3 * u, -3 * u)})
        p->drawEllipse(c, 1.3 * u, 1.3 * u);
}
static void inkLine(QPainter *p, const QRectF &plate, QPointF a, QPointF b)
{
    p->setPen(QPen(kInk, qMax(0.5, plate.height() / 110.0)));
    p->drawLine(a, b);
}
// bornes en grille (rows x cols) dans r ; chaque barrette entoure les bornes first..second (rang = ligne * cols + colonne)
static void boardPicto(QPainter *p, const QRectF &r, int rows, int cols, const std::vector<std::pair<int, int>> &straps, const QColor &ink)
{
    const double dx = r.width() / cols, dy = r.height() / rows, rad = qMin(dx, dy) * 0.15, lw = qMax(0.5, rad * 0.45);
    auto c = [&](int i) { return QPointF(r.left() + dx * (i % cols + 0.5), r.top() + dy * (i / cols + 0.5)); };
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(ink, lw));
    for (int i = 0; i < rows * cols; ++i) p->drawEllipse(c(i), rad, rad);
    for (const auto &s : straps) {
        const QRectF rr = QRectF(c(s.first), c(s.second)).normalized().adjusted(-rad * 1.8, -rad * 1.8, rad * 1.8, rad * 1.8);
        p->drawRoundedRect(rr, rad * 1.8, rad * 1.8);
    }
}
// bornier 2 x 3 : 0 = etoile (rangee du haut pontee), 1 = triangle (3 barrettes verticales), 2 = mono (2 rangees pontees)
static std::vector<std::pair<int, int>> straps3(int mode)
{
    if (mode == 0) return {{0, 2}};
    if (mode == 1) return {{0, 3}, {1, 4}, {2, 5}};
    if (mode == 2) return {{0, 2}, {3, 5}};
    return {};
}

// Schema de cablage d'un couplage : bornier 2 x 3 avec le nom des bornes, les 3 elements internes (entre une borne
// du bas et la borne du haut de la colonne suivante), les barrettes a poser et les arrivees.
// kind : 0 resistance, 1 inductance, 2 condensateur
static void wiringDiagram(QPainter *p, const QRectF &r, int mode, const QStringList &top, const QStringList &bot,
                          const QString &title, const QString &sub, int kind, bool active)
{
    p->setPen(QPen(active ? QColor(40, 160, 70) : QColor(110, 110, 110), active ? 3 : 1));
    p->setBrush(QColor(250, 250, 246));
    p->drawRoundedRect(r, 6, 6);
    QFont f = p->font(); f.setPixelSize(13); f.setBold(true); p->setFont(f);
    p->setPen(QColor(20, 20, 20));
    p->drawText(QRectF(r.left(), r.top() + 6, r.width(), 18), Qt::AlignCenter, title);
    f.setPixelSize(11); f.setBold(false); p->setFont(f);
    p->drawText(QRectF(r.left(), r.top() + 24, r.width(), 16), Qt::AlignCenter, sub);

    const double dx = 62, x0 = r.center().x() - dx, yT = r.top() + 98, yB = yT + 62;
    QPointF T[3], B[3];
    for (int k = 0; k < 3; ++k) { T[k] = QPointF(x0 + dx * k, yT); B[k] = QPointF(x0 + dx * k, yB); }
    // elements internes
    for (int k = 0; k < 3; ++k) {
        const QPointF a = B[k], b = T[(k + 1) % 3];
        p->setPen(QPen(QColor(120, 120, 125), 1.2, Qt::DashLine));
        p->drawLine(a, b);
        p->save();
        const QPointF m = a + (b - a) * (k == 2 ? 0.75 : 0.3);
        p->translate(m);
        p->rotate(qRadiansToDegrees(std::atan2(b.y() - a.y(), b.x() - a.x())));
        p->setPen(QPen(QColor(30, 30, 30), 1.4));
        p->setBrush(QColor(250, 250, 246));
        if (kind == 0) p->drawRect(QRectF(-11, -4.5, 22, 9));
        else if (kind == 2) {
            p->setPen(Qt::NoPen); p->drawRect(QRectF(-3, -8, 6, 16));
            p->setPen(QPen(QColor(30, 30, 30), 2));
            p->drawLine(QPointF(-3, -8), QPointF(-3, 8)); p->drawLine(QPointF(3, -8), QPointF(3, 8));
        } else {
            p->setPen(Qt::NoPen); p->drawRect(QRectF(-12, -5, 24, 6));
            p->setPen(QPen(QColor(30, 30, 30), 1.6)); p->setBrush(Qt::NoBrush);
            for (int i = 0; i < 3; ++i) p->drawArc(QRectF(-12 + 8 * i, -5, 8, 10), 0, 180 * 16);
        }
        p->restore();
    }
    // barrettes
    p->setPen(QPen(QColor(214, 126, 34), 8, Qt::SolidLine, Qt::RoundCap));
    if (mode == 0) p->drawLine(T[0], T[2]);
    if (mode == 1) for (int k = 0; k < 3; ++k) p->drawLine(T[k], B[k]);
    if (mode == 2) { p->drawLine(T[0], T[2]); p->drawLine(B[0], B[2]); }
    // bornes et noms
    f.setPixelSize(11); f.setBold(true); p->setFont(f);
    for (int k = 0; k < 3; ++k) {
        for (const QPointF &c : {T[k], B[k]}) {
            p->setPen(QPen(QColor(30, 30, 30), 1.5)); p->setBrush(QColor(170, 172, 178));
            p->drawEllipse(c, 8, 8);
            p->setPen(Qt::NoPen); p->setBrush(QColor(20, 20, 22));
            p->drawEllipse(c, 3.2, 3.2);
        }
        p->setPen(QColor(20, 20, 20));
        p->drawText(QRectF(T[k].x() - 30, yT - 26, 60, 14), Qt::AlignCenter, top.value(k));
        p->drawText(QRectF(B[k].x() - 30, yB + 11, 60, 14), Qt::AlignCenter, bot.value(k));
    }
    // arrivees
    auto arrow = [&](QPointF from, QPointF to, const QString &name, const QColor &col, bool nameAtStart) {
        p->setPen(QPen(col, 2.2));
        p->drawLine(from, to);
        const double a = std::atan2(to.y() - from.y(), to.x() - from.x());
        QPolygonF h; h << to << to - QPointF(std::cos(a - 0.45), std::sin(a - 0.45)) * 9 << to - QPointF(std::cos(a + 0.45), std::sin(a + 0.45)) * 9;
        p->setBrush(col); p->drawPolygon(h);
        const QPointF t = nameAtStart ? from : to;
        p->drawText(QRectF(t.x() - 22, from.y() < to.y() ? t.y() - 16 : t.y() + 2, 44, 14), Qt::AlignCenter, name);
    };
    const QColor red(200, 35, 35), blue(40, 90, 210);
    if (mode == 2) {
        arrow(QPointF(B[0].x(), yB + 62), QPointF(B[0].x(), yB + 27), QStringLiteral("PH"), red, true);
        arrow(QPointF(T[1].x() + 34, yT - 44), QPointF(T[1].x() + 10, yT - 12), QStringLiteral("N"), blue, true);
    } else {
        for (int k = 0; k < 3; ++k)
            arrow(QPointF(B[k].x(), yB + 62), QPointF(B[k].x(), yB + 27), QStringLiteral("L%1").arg(k + 1), red, true);
    }
    f.setPixelSize(11); f.setBold(false); p->setFont(f);
    p->setPen(QColor(60, 60, 60));
    p->drawText(QRectF(r.left(), yB + 80, r.width(), 14), Qt::AlignCenter,
                mode == 2 ? QCoreApplication::translate("Bench", "alimentation : douilles MONOPHASE") : QCoreApplication::translate("Bench", "alimentation : douilles TRIPHASE"));
    if (active) {
        f.setBold(true); p->setFont(f);
        p->setPen(QColor(30, 140, 60));
        p->drawText(QRectF(r.left(), r.bottom() - 20, r.width(), 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "COUPLAGE ACTUEL DU CHARIOT"));
    }
}

// ---- Chariots de charges : commutateurs en facade, plaque de couplage, 6 bornes, entrees TRIPHASE / MONOPHASE ----
// Les 3 elements sont entre U1-U2, V1-V2, W1-W2. Bornes disposees comme sur la plaque :
//      W2  U2  V2      rangee du haut pontee = ETOILE
//      U1  V1  W1      3 barrettes verticales = TRIANGLE ; les deux rangees pontees = MONO (elements en parallele)
// Entrees TRIPHASE reliees a U1 V1 W1 ; entree MONOPHASE : rouge (PH) = U1, bleu (N) = U2.
// roulettes pivotantes d'un chariot de charge, sous la caisse (y0 = bas de la caisse)
static void drawCasters(QPainter *p, double w, double y0)
{
    for (double x : {46.0, w - 46.0}) {
        p->setPen(QPen(QColor(30, 30, 32), 1));
        p->setBrush(QColor(150, 152, 158));
        p->drawRect(QRectF(x - 15, y0, 30, 4));                           // platine vissee sous la caisse
        p->setBrush(QColor(120, 122, 128));
        QPolygonF fork;                                                    // chape
        fork << QPointF(x - 8, y0 + 4) << QPointF(x + 8, y0 + 4) << QPointF(x + 10, y0 + 15) << QPointF(x - 6, y0 + 15);
        p->drawPolygon(fork);
        p->setBrush(QColor(28, 28, 30));                                   // roue (bandage caoutchouc)
        p->drawEllipse(QPointF(x + 2, y0 + 14), 9, 9);
        p->setBrush(QColor(200, 202, 206));                                // moyeu
        p->drawEllipse(QPointF(x + 2, y0 + 14), 3, 3);
    }
    p->setPen(QPen(QColor(0, 0, 0, 60), 2));                               // ombre au sol
    p->drawLine(QPointF(30, y0 + 23.5), QPointF(w - 30, y0 + 23.5));
}

class Cart : public BenchModule {
public:
    struct Sw { QPointF c; QStringList pos; std::vector<double> pct; int param; double a0; };
    Cart(const QString &t, const QColor &col) : BenchModule(t, 320, 450 + kCasterH, col) {
        setAcceptHoverEvents(true);
        plateOnly = true;
    }
    static constexpr int kCasterH = 24;                               // hauteur des roulettes sous la caisse
    QPainterPath bodyPath() const override { QPainterPath b; b.addRoundedRect(QRectF(1, 1, w - 2, h - kCasterH - 2), 8, 8); return b; }
    double warnY() const override { return h - kCasterH - 16; }
    void terminals(const QColor &triCol) {
        const char *bot[3] = {"U1", "V1", "W1"}, *top[3] = {"W2", "U2", "V2"};
        for (int k = 0; k < 3; ++k) a1[k] = addSocket(bot[k], QColor(120, 122, 128), 110 + 50 * k, 346);
        for (int k = 0; k < 3; ++k) bsock[k] = addSocket(top[k], QColor(120, 122, 128), 110 + 50 * k, 312);
        a2[0] = bsock[1]; a2[1] = bsock[2]; a2[2] = bsock[0];              // U2, V2, W2
        pe = addSocket("PE", cPE, 36, 330);
        for (int k = 0; k < 3; ++k) tri[k] = addSocket(QStringLiteral("L%1").arg(k + 1), triCol, 70 + 40 * k, 412);
        mB = addSocket("N", cBlue, 230, 412);
        mR = addSocket("PH", cRed, 280, 412);
    }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        for (int k = 0; k < 3; ++k) l.push_back({tri[k], a1[k]});
        l.push_back({mR, a1[0]});
        l.push_back({mB, a2[0]});
    }
    double percent() const {
        double s = 0;
        for (const Sw &q : sw) s += q.pct[qBound(0, (int)params[q.param].value, (int)q.pct.size() - 1)];
        return s;
    }
    // a0 : angle de la premiere position (0 = en haut, -90 = a gauche), les suivantes dans le sens horaire
    void addSwitch(QPointF c, const QStringList &pos, std::vector<double> pct, double a0) {
        const int n = (int)pos.size();
        params.push_back({QCoreApplication::translate("Bench", "Commutateur %1").arg(sw.size() + 1), "", 0.0, double(n - 1), 0.0, 1.0, 0});
        sw.push_back({c, pos, std::move(pct), (int)params.size() - 1, a0});
    }
    // couplage realise par les fils : 0 etoile, 1 triangle, 2 mono (parallele), -1 aucun
    int coupling() const {
        auto n = [](const BenchSocket *s) { return s->net; };
        if (n(a1[0]) < 0) return -1;
        const bool topAll = n(bsock[0]) == n(bsock[1]) && n(bsock[1]) == n(bsock[2]);
        const bool botAll = n(a1[0]) == n(a1[1]) && n(a1[1]) == n(a1[2]);
        if (topAll && botAll) return n(a1[0]) != n(bsock[0]) ? 2 : -1;
        if (topAll) return 0;
        if (n(a1[0]) == n(bsock[0]) && n(a1[1]) == n(bsock[1]) && n(a1[2]) == n(bsock[2])) return 1;
        return -1;
    }
    static QString couplingName(int c) {
        return c == 0 ? QCoreApplication::translate("Bench", "ETOILE") : c == 1 ? QCoreApplication::translate("Bench", "TRIANGLE") : c == 2 ? QCoreApplication::translate("Bench", "MONO") : QCoreApplication::translate("Bench", "non couple");
    }
    static void drawSwitch(QPainter *p, const Sw &q, int pos, bool dark) {
        p->setPen(QPen(QColor(20, 20, 20), 1.5));
        p->setBrush(dark ? QColor(28, 28, 30) : QColor(226, 226, 220));
        p->drawRoundedRect(QRectF(q.c.x() - 40, q.c.y() - 40, 80, 80), 7, 7);
        QFont f = p->font(); f.setPixelSize(8); f.setBold(true); p->setFont(f);
        const int n = (int)q.pos.size();
        for (int i = 0; i < n; ++i) {
            const double a = (q.a0 + 90.0 * i) * 3.14159265 / 180.0;
            const bool side = std::abs(std::sin(a)) > 0.5;                   // etiquette de gauche ou de droite : plus etroite
            const QPointF t(q.c.x() + 28 * std::sin(a), q.c.y() - 31 * std::cos(a));
            const double hw = side ? 11 : 16;
            p->setPen(Qt::NoPen);
            p->setBrush(i == pos ? QColor(255, 225, 90) : QColor(240, 238, 228));
            p->drawRoundedRect(QRectF(t.x() - hw, t.y() - 6, 2 * hw, 12), 3, 3);
            p->setPen(QColor(20, 20, 20));
            p->drawText(QRectF(t.x() - hw - 2, t.y() - 6, 2 * hw + 4, 12), Qt::AlignCenter, q.pos[i]);
        }
        p->save();
        p->translate(q.c);
        p->rotate(q.a0 + 90.0 * pos);
        p->setPen(QPen(QColor(10, 10, 10), 1));
        p->setBrush(dark ? QColor(60, 60, 64) : QColor(170, 172, 176));
        p->drawEllipse(QPointF(0, 0), 13, 13);
        p->setBrush(dark ? QColor(20, 20, 22) : QColor(120, 122, 126));
        QPolygonF h; h << QPointF(0, -16) << QPointF(6, -4) << QPointF(4, 12) << QPointF(-4, 12) << QPointF(-6, -4);
        p->drawPolygon(h);
        p->setPen(QPen(QColor(240, 240, 240), 1.5));
        p->drawLine(QPointF(0, -14), QPointF(0, -7));                        // index blanc de la manette
        p->setPen(QPen(QColor(10, 10, 10), 1));
        p->setBrush(QColor(190, 160, 60));
        p->drawEllipse(QPointF(0, 0), 3, 3);
        p->restore();
    }
    int swAt(QPointF p) const {
        for (size_t i = 0; i < sw.size(); ++i)
            if (QRectF(sw[i].c.x() - 40, sw[i].c.y() - 40, 80, 80).contains(p)) return (int)i;
        return -1;
    }
    QRectF plateRect() const { return QRectF(40, 216, 240, 78); }
    // plaque gravee : res = chariot resistif (4 KW), sinon capacitif (4 KVA)
    void drawPlate(QPainter *p, const QRectF &r, int active) const {
        plateFrame(p, r);
        const double fs = r.height() / 8.5, pad = r.height() * 0.05;
        auto ink = [&](int m) { return m == active ? kInkOn : kInk; };
        const QString u = unitName();
        if (resistive()) {
            const double h1 = r.height() * 0.5, xm = r.center().x();
            inkLine(p, r, QPointF(r.left(), r.top() + h1), QPointF(r.right(), r.top() + h1));
            inkLine(p, r, QPointF(xm, r.top()), QPointF(xm, r.top() + h1));
            for (int m = 0; m < 2; ++m) {
                const QRectF c(m == 0 ? r.left() : xm, r.top(), r.width() / 2, h1);
                inkText(p, QRectF(c.left(), c.top() + pad, c.width(), fs * 1.3), QStringLiteral("4 %1  TRI  %2 V").arg(u).arg(m == 0 ? 380 : 220), fs, Qt::AlignCenter, ink(m));
                boardPicto(p, QRectF(c.center().x() - c.width() * 0.26, c.top() + pad + fs * 1.4, c.width() * 0.52, h1 - pad * 2 - fs * 1.4), 2, 3, straps3(m), ink(m));
            }
            const QRectF c(r.left(), r.top() + h1, r.width(), r.height() - h1);
            const double lh = (c.height() - 2 * pad) / 3;
            const char *l1[3] = {"4 %1 MONO   CONT 220V", "1,33   \"        \"    127V", "1        \"        \"    110V"};
            for (int i = 0; i < 3; ++i)
                inkText(p, QRectF(c.left() + c.width() * 0.05, c.top() + pad + lh * i, c.width() * 0.6, lh),
                        i == 0 ? QString::fromLatin1(l1[0]).arg(u) : QString::fromLatin1(l1[i]), fs * 0.92, Qt::AlignLeft | Qt::AlignVCenter, ink(2));
            boardPicto(p, QRectF(c.left() + c.width() * 0.66, c.top() + pad, c.width() * 0.28, c.height() - 2 * pad), 2, 3, straps3(2), ink(2));
        } else {
            const double xm = r.left() + r.width() * 0.48, h1 = r.height() * 0.5;
            inkLine(p, r, QPointF(xm, r.top()), QPointF(xm, r.bottom()));
            inkLine(p, r, QPointF(r.left(), r.top() + h1), QPointF(xm, r.top() + h1));
            for (int m = 0; m < 2; ++m) {
                const QRectF c(r.left(), r.top() + h1 * m, xm - r.left(), h1);
                inkText(p, QRectF(c.left(), c.top() + pad, c.width(), fs * 1.3), QStringLiteral("4 %1  TRI  %2 V").arg(u).arg(m == 0 ? 380 : 220), fs, Qt::AlignCenter, ink(m));
                boardPicto(p, QRectF(c.center().x() - c.width() * 0.27, c.top() + pad + fs * 1.4, c.width() * 0.54, h1 - pad * 2 - fs * 1.4), 2, 3, straps3(m), ink(m));
            }
            const QRectF c(xm, r.top(), r.right() - xm, r.height());
            boardPicto(p, QRectF(c.center().x() - c.width() * 0.26, c.top() + pad, c.width() * 0.52, c.height() * 0.42), 2, 3, straps3(2), ink(2));
            const double y0 = c.top() + c.height() * 0.5, lh = (c.height() * 0.5 - pad) / 3;
            const char *l1[3] = {"4 %1  MONO  220 V", "1,33     \"       127 V", "1          \"       110 V"};
            for (int i = 0; i < 3; ++i)
                inkText(p, QRectF(c.left() + c.width() * 0.06, y0 + lh * i, c.width() * 0.9, lh),
                        i == 0 ? QString::fromLatin1(l1[0]).arg(u) : QString::fromLatin1(l1[i]), fs * 0.8, Qt::AlignLeft | Qt::AlignVCenter, ink(2));
        }
    }
    virtual bool resistive() const = 0;
    virtual QString unitName() const = 0;
    void paintCommon(QPainter *p, const QString &ratingLine, bool darkSw) {
        for (const Sw &q : sw) drawSwitch(p, q, (int)params[q.param].value, darkSw);
        p->setPen(QPen(QColor(235, 235, 235), 1));
        p->setBrush(QColor(22, 22, 24));
        p->drawRect(QRectF(30, 195, 260, 17));
        QFont f = p->font(); f.setPixelSize(9); f.setBold(true); p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(QRectF(30, 195, 260, 17), Qt::AlignCenter, ratingLine + QStringLiteral("  -  ") + couplingName(coupling()));
        drawPlate(p, plateRect(), coupling());
        f.setPixelSize(8); p->setFont(f);
        p->setPen(body.lightness() < 120 ? QColor(240, 240, 240) : QColor(25, 25, 25));
        p->drawText(QRectF(50, 380, 120, 12), Qt::AlignCenter, QCoreApplication::translate("Bench", "TRIPHASE"));
        p->drawText(QRectF(205, 380, 100, 12), Qt::AlignCenter, QCoreApplication::translate("Bench", "MONOPHASE"));
        drawCasters(p, w, h - kCasterH);
    }
    int elemKind() const { return resistive() ? 0 : 2; }
    QPixmap platePixmap() const override {
        QPixmap pm(724, 500);
        pm.fill(body);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const int c = coupling();
        drawPlate(&p, QRectF(142, 12, 440, 190), c);
        const QStringList top{"W2", "U2", "V2"}, bot{"U1", "V1", "W1"};
        const char *tt[3] = {QT_TRANSLATE_NOOP("Bench", "ETOILE  -  TRI 380 / 400 V"), QT_TRANSLATE_NOOP("Bench", "TRIANGLE  -  TRI 220 / 230 V"), QT_TRANSLATE_NOOP("Bench", "MONO 220 / 230 V  (127 V, 110 V)")};
        const char *ss[3] = {QT_TRANSLATE_NOOP("Bench", "barrette W2 - U2 - V2"), QT_TRANSLATE_NOOP("Bench", "barrettes U1-W2, V1-U2, W1-V2"), QT_TRANSLATE_NOOP("Bench", "W2 - U2 - V2 et U1 - V1 - W1")};
        for (int m = 0; m < 3; ++m)
            wiringDiagram(&p, QRectF(8 + 238 * m, 214, 232, 278), m, top, bot, QCoreApplication::translate("Bench", tt[m]), QCoreApplication::translate("Bench", ss[m]), elemKind(), m == c);
        return pm;
    }
    QString stateHtml(const QString &head, const QString &now) const {
        const int c = coupling();
        return head + QCoreApplication::translate("Bench", "<p>Les 3 elements sont branches entre U1-U2, V1-V2 et W1-W2 (220 / 230 V maximum par element). "
            "Les barrettes se posent avec des fils entre les 6 bornes grises, comme sur les dessins.</p>"
            "<p>Commutateurs : <b>%1 %</b> &nbsp;|&nbsp; %2 &nbsp;|&nbsp; couplage actuel : <b>%3</b></p>")
            .arg(fmt(percent(), 0)).arg(now).arg(couplingName(c));
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        const int i = (e->button() == Qt::LeftButton || e->button() == Qt::RightButton) ? swAt(e->pos()) : -1;
        if (i < 0) { BenchModule::mousePressEvent(e); return; }
        BenchParam &pr = params[sw[i].param];
        const int n = (int)sw[i].pos.size();
        pr.value = (int(pr.value) + (e->button() == Qt::LeftButton ? 1 : n - 1)) % n;     // clic droit : cran precedent
        update();
        if (changed) changed();
        e->accept();
    }
    void wheelEvent(QGraphicsSceneWheelEvent *e) override {          // molette sur un commutateur : cran suivant / precedent
        const int i = swAt(e->pos());
        if (i < 0) { e->ignore(); return; }
        BenchParam &pr = params[sw[i].param];
        const int n = (int)sw[i].pos.size();
        pr.value = qBound(0, int(pr.value) + (e->delta() > 0 ? 1 : -1), n - 1);
        update();
        if (changed) changed();
        e->accept();
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {
        if (swAt(e->pos()) >= 0) { mousePressEvent(e); return; }       // double-clic sur un commutateur = deux crans
        BenchModule::mouseDoubleClickEvent(e);
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override {
        const bool onSw = swAt(e->pos()) >= 0;
        setToolTip(onSw ? QCoreApplication::translate("Bench", "Commutateur : clic = cran suivant, clic droit = cran precedent, molette = tourner.")
                        : QCoreApplication::translate("Bench", "Double-clic : plaque signaletique et dessins des couplages."));
        setCursor(onSw ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
public:
    std::vector<Sw> sw;
    BenchSocket *a1[3], *a2[3], *bsock[3], *pe, *tri[3], *mB, *mR;
};

class ResCart : public Cart {                        // charge resistive 4 kW
public:
    ResCart() : Cart(QCoreApplication::translate("Bench", "Charge resistive 4 kW"), QColor(150, 118, 92)) {
        // commutateurs du chariot : 0 - 0 - 1 - 2 %, 0 - 3 - 6 - 9 %, puis 3 x (0 - 10 - 20 - 30 %)
        addSwitch(QPointF(110, 64), {"0", "0", "1 %", "2 %"}, {0, 0, 1, 2}, -90);
        addSwitch(QPointF(210, 64), {"0", "3 %", "6 %", "9 %"}, {0, 3, 6, 9}, -90);
        for (double x : {60.0, 160.0, 260.0}) addSwitch(QPointF(x, 150), {"0", "10 %", "20 %", "30 %"}, {0, 10, 20, 30}, -90);
        terminals(cRed);
    }
    bool resistive() const override { return true; }
    QString unitName() const override { return QStringLiteral("KW"); }
    double g() const { return percent() / 100.0 / 36.3; }           // 4 kW sous 380 V etoile : 36,3 ohm par element a 100 %
    void elements(std::vector<BenchElem> &el) override {
        if (g() <= 0) return;
        for (int k = 0; k < 3; ++k) el.push_back({a1[k], a2[k], bcplx(g(), 0), g()});
    }
    void post(const BenchSolution &s) override {
        double u = 0, pw = 0;
        for (int k = 0; k < 3; ++k) {
            const double ua = std::abs(s.at(a1[k]) - s.at(a2[k])), ud = std::abs(s.dcAt(a1[k]) - s.dcAt(a2[k]));
            u = std::max({u, ua, ud});
            pw += (ua * ua + ud * ud) * g();
        }
        power = pw;
        warn = u > 245 ? QCoreApplication::translate("Bench", "SURTENSION %1 V par element : revoir le couplage").arg(fmt(u, 0)) : QString();
    }
    void paintExtra(QPainter *p) override {
        paintCommon(p, QStringLiteral("%1 %  -  %2 W").arg(fmt(percent(), 0)).arg(fmt(power, 0)), true);
    }
    QString plateHtml() const override {
        return stateHtml(QCoreApplication::translate("Bench", "<h3>Charge resistive - 4 kW</h3>"),
                         QCoreApplication::translate("Bench", "puissance absorbee : <b>%1 W</b> (element : %2 ohm)").arg(fmt(power, 0)).arg(g() > 0 ? fmt(1.0 / g(), 1) : QStringLiteral("infini")));
    }
    double power = 0;
};

class CapCart : public Cart {                        // charge capacitive 4 kvar
public:
    CapCart() : Cart(QCoreApplication::translate("Bench", "Charge capacitive 4 kVAR"), QColor(150, 140, 110)) {
        // 6 commutateurs a 4 crans : ARRET - x % - ARRET - x %
        const double pc[6] = {5, 10, 10, 25, 25, 25};
        for (int i = 0; i < 6; ++i) {
            const QString t = QStringLiteral("%1 %").arg(pc[i]);
            addSwitch(QPointF(60 + 100 * (i % 3), i < 3 ? 64 : 150), {QCoreApplication::translate("Bench", "ARRET"), t, QCoreApplication::translate("Bench", "ARRET"), t}, {0, pc[i], 0, pc[i]}, 0);
        }
        terminals(cRed);
    }
    bool resistive() const override { return false; }
    QString unitName() const override { return QStringLiteral("KVA"); }
    double cap() const { return percent() / 100.0 * 87.7e-6; }      // 4 kvar sous 380 V etoile : 87,7 uF par element a 100 %
    void elements(std::vector<BenchElem> &el) override {
        if (cap() <= 0) return;
        for (int k = 0; k < 3; ++k) el.push_back({a1[k], a2[k], bcplx(0, PI2 * BenchWindow::kFreq * cap()), 0.0});
    }
    void post(const BenchSolution &s) override {
        double u = 0, q = 0;
        for (int k = 0; k < 3; ++k) {
            const double ua = std::abs(s.at(a1[k]) - s.at(a2[k]));
            u = std::max({u, ua, std::abs(s.dcAt(a1[k]) - s.dcAt(a2[k]))});
            q += ua * ua * PI2 * BenchWindow::kFreq * cap();
        }
        qvar = q;
        warn = u > 245 ? QCoreApplication::translate("Bench", "SURTENSION %1 V par element : revoir le couplage").arg(fmt(u, 0)) : QString();
    }
    void paintExtra(QPainter *p) override {
        paintCommon(p, QStringLiteral("%1 %  -  %2 var").arg(fmt(percent(), 0)).arg(fmt(qvar, 0)), true);
    }
    QString plateHtml() const override {
        return stateHtml(QCoreApplication::translate("Bench", "<h3>Charge capacitive - 4 kVAR</h3>"),
                         QCoreApplication::translate("Bench", "puissance reactive fournie : <b>%1 var</b> (element : %2 uF)").arg(fmt(qvar, 0)).arg(fmt(cap() * 1e6, 1)));
    }
    double qvar = 0;
};

// ---- Charge inductive a noyau plongeur : 6 bobinages (2 par phase), volant de reglage sur la face ------------
// Douilles noires, par phase :   E2  S1      bobinages E1-S1 et E2-S2 d'une meme colonne
//                                E1  S2      SERIE = barrette E2-S1 ; PARALLELE = barrettes E2-E1 et S1-S2
// Douilles vertes (reliees en interne aux douilles noires de meme nom) :   S6  S2  S4
//                                                                          E1  E3  E5
//   etoile = S6-S2-S4 ; triangle = S6-E1, S2-E3, S4-E5 ; mono = S6-S2-S4 et E1-E3-E5.
class IndCart : public BenchModule {
public:
    IndCart() : BenchModule(QCoreApplication::translate("Bench", "Charge inductive reglable"), 320, 450 + Cart::kCasterH, QColor(158, 134, 118)) {
        setAcceptHoverEvents(true);
        plateOnly = true;
        const QColor blk(52, 48, 46), grn(40, 150, 70);
        for (int g = 0; g < 3; ++g)
            for (int r = 0; r < 2; ++r) {
                const int n = 2 * g + r + 1;                                 // r = 0 : bobinage impair, r = 1 : pair
                const double cx = 60 + 100 * g;
                e[n - 1] = addSocket(QStringLiteral("E%1").arg(n), blk, cx - 20, r == 0 ? 84 : 48);
                s[n - 1] = addSocket(QStringLiteral("S%1").arg(n), blk, cx + 20, r == 0 ? 48 : 84);
            }
        const char *gn[6] = {"S6", "S2", "S4", "E1", "E3", "E5"};
        for (int k = 0; k < 6; ++k) spare[k] = addSocket(QString::fromLatin1(gn[k]), grn, 134 + 26 * (k % 3), 262 + 40 * (k / 3));
        pe = addSocket("PE", cPE, 137, 412);
        mB = addSocket("N", cBlue, 40, 412);
        mR = addSocket("PH", cRed, 85, 412);
        for (int k = 0; k < 3; ++k) tri[k] = addSocket(QStringLiteral("L%1").arg(k + 1), cRed, 190 + 45 * k, 412);
        params = { {QCoreApplication::translate("Bench", "Position du volant (0 = L min, 100 = L max)"), "%", 0, 100, 100, 1, 0} };
    }
    QPainterPath bodyPath() const override { QPainterPath b; b.addRoundedRect(QRectF(1, 1, w - 2, h - Cart::kCasterH - 2), 8, 8); return b; }
    double warnY() const override { return h - Cart::kCasterH - 16; }
    BenchSocket *gTop(int k) const { return spare[k]; }          // S6, S2, S4
    BenchSocket *gBot(int k) const { return spare[3 + k]; }      // E1, E3, E5
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        l.push_back({spare[0], s[5]}); l.push_back({spare[1], s[1]}); l.push_back({spare[2], s[3]});   // vertes du haut
        for (int k = 0; k < 3; ++k) l.push_back({spare[3 + k], e[2 * k]});                             // vertes du bas
        for (int k = 0; k < 3; ++k) l.push_back({tri[k], e[2 * k]});            // L1 = E1, L2 = E3, L3 = E5
        l.push_back({mR, e[0]});
        l.push_back({mB, s[1]});                                                  // N = S2
    }
    double L1() const { return 0.019 + (0.214 - 0.019) * params[0].value / 100.0; }   // un bobinage seul
    TrafoModel pair() const {                         // deux bobinages d'une meme colonne : couplage magnetique serre
        TrafoModel m{};
        const double wl = PI2 * BenchWindow::kFreq * L1(), r = 0.92;
        const bcplx z(r, wl), zm(0, 0.995 * wl), det = z * z - zm * zm;
        m.y11 = z / det; m.y22 = z / det; m.y12 = -zm / det;
        m.r1 = m.r2 = r;
        return m;
    }
    void elements(std::vector<BenchElem> &el) override {
        const TrafoModel m = pair();
        for (int g = 0; g < 3; ++g) m.stamp(e[2 * g], s[2 * g], e[2 * g + 1], s[2 * g + 1], el);
    }
    void post(const BenchSolution &sol) override {
        const TrafoModel m = pair();
        double im = 0;
        for (int g = 0; g < 3; ++g) {
            const bcplx v1 = sol.at(e[2 * g]) - sol.at(s[2 * g]), v2 = sol.at(e[2 * g + 1]) - sol.at(s[2 * g + 1]);
            im = std::max({im, std::abs(m.i1(v1, v2)), std::abs(m.i2(v1, v2)),
                           std::abs(sol.dcAt(e[2 * g]) - sol.dcAt(s[2 * g])) / 0.92, std::abs(sol.dcAt(e[2 * g + 1]) - sol.dcAt(s[2 * g + 1])) / 0.92});
        }
        imax = im;
        warn = im > 6.55 ? QCoreApplication::translate("Bench", "SURCHARGE %1 A par bobinage (6,5 A permanent)").arg(fmt(im, 1)) : QString();
    }
    // montage des colonnes : 0 serie, 1 parallele, -1 non fait ou different d'une colonne a l'autre
    int columnMode() const {
        if (e[0]->net < 0) return -1;
        int ser = 0, par = 0;
        for (int g = 0; g < 3; ++g) {
            const bool p_ = e[2 * g]->net == e[2 * g + 1]->net && s[2 * g]->net == s[2 * g + 1]->net;
            const bool s_ = s[2 * g]->net == e[2 * g + 1]->net;
            if (p_ && !s_) ++par; else if (s_ && !p_) ++ser;
        }
        return ser == 3 ? 0 : par == 3 ? 1 : -1;
    }
    // couplage entre colonnes : 0 etoile, 1 triangle, 2 mono, -1 aucun
    int coupling() const {
        auto n = [](const BenchSocket *x) { return x->net; };
        if (n(e[0]) < 0) return -1;
        const bool topAll = n(gTop(0)) == n(gTop(1)) && n(gTop(1)) == n(gTop(2));
        const bool botAll = n(gBot(0)) == n(gBot(1)) && n(gBot(1)) == n(gBot(2));
        if (topAll && botAll) return n(gTop(0)) != n(gBot(0)) ? 2 : -1;
        if (topAll) return 0;
        if (n(gTop(0)) == n(gBot(0)) && n(gTop(1)) == n(gBot(1)) && n(gTop(2)) == n(gBot(2))) return 1;
        return -1;
    }
    QPointF dialC() const { return QPointF(160, 166); }
    // plaque de gauche : caracteristiques par bobinage
    static void drawDataPlate(QPainter *p, const QRectF &r, int colMode) {
        plateFrame(p, r);
        const double fs = r.height() / 15.0, hh = r.height() * 0.15, bh = (r.height() - hh) / 2;
        inkText(p, QRectF(r.left(), r.top(), r.width(), hh), QCoreApplication::translate("Bench", "PAR BOBINAGE"), fs * 1.05);
        const char *nm[2] = {"PARALLELE", "SERIE"};
        const char *ln[2][5] = {{"L max =  0,214 H", "L min =  0,019 H", "I permanent =  13 A", "I max interm. =  21,7 A", "R cuivre =  0,46 ohm"},
                                {"L max =  0,856 H", "L min =  0,076 H", "I permanent =  6,5 A", "I max interm. =  10,8 A", "R cuivre =  1,84 ohm"}};
        for (int b = 0; b < 2; ++b) {
            const QRectF c(r.left(), r.top() + hh + bh * b, r.width(), bh);
            const QColor ink = (colMode == 1 - b) ? kInkOn : kInk;
            inkLine(p, r, c.topLeft(), c.topRight());
            const double xs = c.left() + c.width() * 0.35;
            inkLine(p, r, QPointF(xs, c.top() + bh * 0.12), QPointF(xs, c.bottom() - bh * 0.12));
            inkText(p, QRectF(c.left(), c.top() + bh * 0.18, xs - c.left(), bh * 0.3), QCoreApplication::translate("Bench", "MONTAGE"), fs * 0.95, Qt::AlignCenter, ink);
            inkText(p, QRectF(c.left(), c.top() + bh * 0.52, xs - c.left(), bh * 0.3), QString::fromLatin1(nm[b]), fs * 0.95, Qt::AlignCenter, ink);
            const double lh = bh * 0.84 / 5;
            for (int i = 0; i < 5; ++i)
                inkText(p, QRectF(xs + c.width() * 0.04, c.top() + bh * 0.08 + lh * i, c.right() - xs, lh), QString::fromLatin1(ln[b][i]), fs * 0.8,
                        Qt::AlignLeft | Qt::AlignVCenter, ink);
        }
    }
    // plaque de droite : SERIE / PARALLELE par colonne, puis etoile / triangle / mono
    static void drawCouplingPlate(QPainter *p, const QRectF &r, int colMode, int coup) {
        plateFrame(p, r);
        const double fs = r.height() / 17.0, h1 = r.height() * 0.27, xl = r.left() + r.width() * 0.26;
        const char *topN[3] = {"E2    S1", "E4    S3", "E6    S5"}, *botN[3] = {"E1    S2", "E3    S4", "E5    S6"};
        for (int b = 0; b < 2; ++b) {                                         // 0 = SERIE, 1 = PARALLELE
            const QRectF c(r.left(), r.top() + h1 * b, r.width(), h1);
            const QColor ink = (colMode == b) ? kInkOn : kInk;
            inkLine(p, r, c.bottomLeft(), c.bottomRight());
            inkText(p, QRectF(c.left(), c.top(), xl - c.left(), c.height()), b == 0 ? QCoreApplication::translate("Bench", "SERIE") : QCoreApplication::translate("Bench", "PARALLELE"), fs, Qt::AlignCenter, ink);
            const double gw = (c.right() - xl) / 3;
            for (int g = 0; g < 3; ++g) {
                const QRectF gr(xl + gw * g, c.top(), gw, c.height());
                inkText(p, QRectF(gr.left(), gr.top() + c.height() * 0.03, gw, fs * 1.2), QString::fromLatin1(topN[g]), fs * 0.9, Qt::AlignCenter, ink);
                inkText(p, QRectF(gr.left(), gr.bottom() - fs * 1.35, gw, fs * 1.2), QString::fromLatin1(botN[g]), fs * 0.9, Qt::AlignCenter, ink);
                boardPicto(p, QRectF(gr.center().x() - gw * 0.34, gr.top() + fs * 1.35, gw * 0.68, c.height() - fs * 2.8), 2, 2,
                           b == 0 ? std::vector<std::pair<int, int>>{{0, 1}} : std::vector<std::pair<int, int>>{{0, 2}, {1, 3}}, ink);
            }
        }
        const QRectF c(r.left(), r.top() + 2 * h1, r.width(), r.height() - 2 * h1);
        const double cw = c.width() / 3;
        for (int m = 0; m < 3; ++m) {
            const QRectF cell(c.left() + cw * m, c.top(), cw, c.height());
            const QColor ink = (coup == m) ? kInkOn : kInk;
            if (m > 0) inkLine(p, r, cell.topLeft(), cell.bottomLeft());
            const QPointF sc(cell.center().x(), cell.top() + fs * 1.3);
            p->setPen(QPen(ink, qMax(0.6, fs * 0.16))); p->setBrush(Qt::NoBrush);
            if (m == 0) {                                                     // etoile
                p->drawLine(sc, sc + QPointF(0, -fs * 0.8)); p->drawLine(sc, sc + QPointF(-fs * 0.7, fs * 0.6)); p->drawLine(sc, sc + QPointF(fs * 0.7, fs * 0.6));
            } else if (m == 1) {                                              // triangle
                QPolygonF t; t << sc + QPointF(0, -fs * 0.8) << sc + QPointF(-fs * 0.8, fs * 0.6) << sc + QPointF(fs * 0.8, fs * 0.6);
                p->drawPolygon(t);
            } else inkText(p, QRectF(cell.left(), cell.top() + fs * 0.5, cw, fs * 1.5), QCoreApplication::translate("Bench", "MONO"), fs, Qt::AlignCenter, ink);
            inkText(p, QRectF(cell.left(), cell.top() + fs * 2.3, cw, fs * 1.2), QStringLiteral("S6   S2   S4"), fs * 0.9, Qt::AlignCenter, ink);
            inkText(p, QRectF(cell.left(), cell.bottom() - fs * 1.4, cw, fs * 1.2), QStringLiteral("E1   E3   E5"), fs * 0.9, Qt::AlignCenter, ink);
            boardPicto(p, QRectF(cell.center().x() - cw * 0.36, cell.top() + fs * 3.6, cw * 0.72, cell.height() - fs * 5.2), 2, 3, straps3(m), ink);
        }
    }
    void paintExtra(QPainter *p) override {
        const QPointF c = dialC();
        // volant de reglage
        p->setPen(QPen(QColor(15, 15, 15), 1));
        p->setBrush(QColor(225, 225, 220));
        p->drawEllipse(c, 24, 24);
        p->setPen(QPen(QColor(15, 15, 15), 8));
        p->setBrush(Qt::NoBrush);
        p->drawEllipse(c, 40, 40);
        p->save();
        p->translate(c);
        p->rotate(-150 + 3.0 * params[0].value);
        p->setPen(QPen(QColor(15, 15, 15), 5, Qt::SolidLine, Qt::RoundCap));
        for (int k = 0; k < 3; ++k) { p->drawLine(QPointF(0, 0), QPointF(0, -38)); p->rotate(120); }
        p->setPen(QPen(QColor(200, 202, 206), 5, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(QPointF(0, -40), QPointF(0, -50));                        // poignee
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(25, 25, 27));
        p->drawEllipse(QPointF(0, 0), 12, 12);
        p->restore();
        QFont f = p->font(); f.setPixelSize(8); f.setBold(true); p->setFont(f);
        p->setPen(QColor(25, 25, 25));
        p->drawText(QRectF(4, 138, 100, 60), Qt::AlignCenter | Qt::TextWordWrap, QCoreApplication::translate("Bench", "L min\n0 %"));
        p->drawText(QRectF(216, 138, 100, 60), Qt::AlignCenter | Qt::TextWordWrap, QCoreApplication::translate("Bench", "L max\n100 %"));
        f.setPixelSize(9); p->setFont(f);
        const int cm = columnMode(), cp = coupling();
        p->drawText(QRectF(4, 220, 312, 14), Qt::AlignCenter,
                    QCoreApplication::translate("Bench", "volant %1 %  -  L = %2 H / bobinage  -  %3  -  %4").arg(fmt(params[0].value, 0)).arg(fmt(L1(), 3))
                        .arg(cm == 0 ? QCoreApplication::translate("Bench", "SERIE") : cm == 1 ? QCoreApplication::translate("Bench", "PARALLELE") : QCoreApplication::translate("Bench", "colonnes non pontees"))
                        .arg(Cart::couplingName(cp)));
        drawDataPlate(p, QRectF(8, 240, 104, 104), cm);
        drawCouplingPlate(p, QRectF(208, 240, 104, 104), cm, cp);
        f.setPixelSize(8); p->setFont(f);
        p->setPen(QColor(25, 25, 25));
        p->drawText(QRectF(10, 380, 110, 12), Qt::AlignCenter, QCoreApplication::translate("Bench", "MONOPHASE"));
        p->drawText(QRectF(170, 380, 130, 12), Qt::AlignCenter, QCoreApplication::translate("Bench", "TRIPHASE"));
        drawCasters(p, w, h - Cart::kCasterH);
    }
    QPixmap platePixmap() const override {
        QPixmap pm(764, 566);
        pm.fill(body);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const int cm = columnMode(), cp = coupling();
        drawDataPlate(&p, QRectF(10, 12, 300, 262), cm);
        drawCouplingPlate(&p, QRectF(324, 12, 430, 262), cm, cp);
        const QStringList top{"S6", "S2", "S4"}, bot{"E1", "E3", "E5"};
        const char *tt[3] = {QT_TRANSLATE_NOOP("Bench", "ETOILE"), QT_TRANSLATE_NOOP("Bench", "TRIANGLE"), QT_TRANSLATE_NOOP("Bench", "MONO")};
        const char *ss[3] = {QT_TRANSLATE_NOOP("Bench", "barrette S6 - S2 - S4"), QT_TRANSLATE_NOOP("Bench", "barrettes S6-E1, S2-E3, S4-E5"), QT_TRANSLATE_NOOP("Bench", "S6 - S2 - S4 et E1 - E3 - E5")};
        for (int m = 0; m < 3; ++m)
            wiringDiagram(&p, QRectF(10 + 250 * m, 284, 244, 274), m, top, bot, QCoreApplication::translate("Bench", tt[m]), QCoreApplication::translate("Bench", ss[m]), 1, m == cp);
        return pm;
    }
    QString plateHtml() const override {
        const int cm = columnMode();
        return QCoreApplication::translate("Bench", "<h3>Charge inductive reglable (noyau plongeur)</h3>"
            "<p>Chaque colonne porte 2 bobinages : E1-S1 et E2-S2, E3-S3 et E4-S4, E5-S5 et E6-S6 (douilles noires). "
            "On les met d'abord en SERIE ou en PARALLELE, puis on couple les 3 colonnes sur les douilles vertes "
            "(reliees en interne aux douilles noires de meme nom).</p>"
            "<p>Volant : <b>%1 %</b> &nbsp;|&nbsp; L = <b>%2 H</b> par bobinage, soit %3 H en serie et %2 H en parallele "
            "&nbsp;|&nbsp; colonnes : <b>%4</b> &nbsp;|&nbsp; couplage : <b>%5</b> &nbsp;|&nbsp; courant max : %6 A par bobinage</p>")
            .arg(fmt(params[0].value, 0)).arg(fmt(L1(), 3)).arg(fmt(4 * L1(), 3))
            .arg(cm == 0 ? QCoreApplication::translate("Bench", "SERIE") : cm == 1 ? QCoreApplication::translate("Bench", "PARALLELE") : QCoreApplication::translate("Bench", "non pontees"))
            .arg(Cart::couplingName(coupling())).arg(fmt(imax, 2));
    }
protected:
    bool onDial(QPointF p) const { return QLineF(p, dialC()).length() <= 54; }
    void turn(QPointF p) {
        const QPointF d = p - dialC();
        const double a = qBound(-150.0, qRadiansToDegrees(std::atan2(d.x(), -d.y())), 150.0);
        params[0].value = qRound((a + 150.0) / 3.0);
        update();
        if (changed) changed();
    }
    void mousePressEvent(QGraphicsSceneMouseEvent *ev) override {
        if (ev->button() == Qt::LeftButton && onDial(ev->pos())) { drag = true; turn(ev->pos()); ev->accept(); return; }
        BenchModule::mousePressEvent(ev);
    }
    void mouseMoveEvent(QGraphicsSceneMouseEvent *ev) override {
        if (drag) { turn(ev->pos()); ev->accept(); return; }
        BenchModule::mouseMoveEvent(ev);
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *ev) override {
        if (drag) { drag = false; ev->accept(); return; }
        BenchModule::mouseReleaseEvent(ev);
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *ev) override {
        if (onDial(ev->pos())) { ev->accept(); return; }
        BenchModule::mouseDoubleClickEvent(ev);
    }
    void wheelEvent(QGraphicsSceneWheelEvent *ev) override {
        if (!onDial(ev->pos())) { ev->ignore(); return; }
        const double step = (ev->modifiers() & Qt::ShiftModifier) ? 5 : 1;
        params[0].value = qBound(0.0, params[0].value + (ev->delta() > 0 ? step : -step), 100.0);
        update();
        if (changed) changed();
        ev->accept();
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *ev) override {
        const bool d = onDial(ev->pos());
        setToolTip(d ? QCoreApplication::translate("Bench", "Volant : molette de la souris ou glisser pour regler l'inductance.")
                     : QCoreApplication::translate("Bench", "Double-clic : plaques signaletiques et dessins des couplages."));
        setCursor(d ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
public:
    bool drag = false;
    double imax = 0;
    BenchSocket *e[6], *s[6], *spare[6], *pe, *mB, *mR, *tri[3];
};

// ---- Inverseur tripolaire (commutateur a came 0 / 1 / 2) --------------------------------------
// 0 = ouvert ; 1 = direct (1A-2A, 1B-2B, 1C-2C) ; 2 = inverse A/B (1A-2B, 1B-2A, 1C-2C),
// cablage classique pour inverser le sens de marche d'un moteur triphase.
class InverseurTri : public BenchModule {
public:
    InverseurTri() : BenchModule(QCoreApplication::translate("Bench", "Inverseur tripolaire"), 210, 330, QColor(141, 198, 63)) {
        setAcceptHoverEvents(true);
        const QColor col[3] = {cBlack, QColor(150, 108, 70), cRed};
        const char *n1[3] = {"1A", "1B", "1C"}, *n2[3] = {"2A", "2B", "2C"};
        for (int k = 0; k < 3; ++k) {
            a[k] = addSocket(n1[k], col[k], 55, 44 + 38 * k);
            b[k] = addSocket(n2[k], col[k], 155, 44 + 38 * k);
        }
        params = { {QCoreApplication::translate("Bench", "Position (0 = ouvert, 1 = direct, 2 = inverse A/B)"), "", 0, 2, 0, 1, 0} };
    }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        const int pos = (int)params[0].value;
        if (pos == 1) { l.push_back({a[0], b[0]}); l.push_back({a[1], b[1]}); l.push_back({a[2], b[2]}); }
        else if (pos == 2) { l.push_back({a[0], b[1]}); l.push_back({a[1], b[0]}); l.push_back({a[2], b[2]}); }
    }
    QPointF knobC() const { return QPointF(w / 2.0, 258); }
    void paintExtra(QPainter *p) override {
        p->setPen(QPen(QColor(20, 20, 20), 1));
        p->setBrush(QColor(170, 215, 110));
        p->drawRect(QRectF(20, 24, w - 40, 148));
        QFont f = p->font(); f.setBold(true); f.setPixelSize(11); p->setFont(f);
        p->setPen(QColor(15, 15, 15));
        p->drawText(QRectF(0, 178, w, 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "INVERSEUR TRIPOLAIRE"));
        const int pos = (int)params[0].value;
        if (pos != 0)
            for (int k = 0; k < 3; ++k) {
                const QPointF pa = a[k]->pos();
                const QPointF target = (pos == 2 && k < 2) ? b[1 - k]->pos() : b[k]->pos();
                p->setPen(QPen(QColor(40, 40, 40), 1.4, Qt::DashLine));
                p->drawLine(QPointF(pa.x() + 9, pa.y()), QPointF(target.x() - 9, target.y()));
            }
        // commutateur a came : reutilise le style des commutateurs de chariot (3 positions a 90 degres)
        const Cart::Sw sw{knobC(), {"1", "0", "2"}, {}, 0, -90};
        const int visualIdx = pos == 0 ? 1 : (pos == 1 ? 0 : 2);
        Cart::drawSwitch(p, sw, visualIdx, false);
        f.setBold(false); f.setPixelSize(9); p->setFont(f);
        p->drawText(QRectF(0, knobC().y() + 46, w, 14), Qt::AlignCenter, QCoreApplication::translate("Bench", "INTERDIT"));
    }
protected:
    void mousePressEvent(QGraphicsSceneMouseEvent *e) override {
        if ((e->button() == Qt::LeftButton || e->button() == Qt::RightButton)
            && QLineF(e->pos(), knobC()).length() <= 44) {
            params[0].value = std::fmod(params[0].value + (e->button() == Qt::LeftButton ? 1 : 2), 3.0);
            update();
            if (changed) changed();
            e->accept();
            return;
        }
        BenchModule::mousePressEvent(e);
    }
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *e) override {
        if (QLineF(e->pos(), knobC()).length() <= 44) { mousePressEvent(e); return; }
        BenchModule::mouseDoubleClickEvent(e);
    }
    void hoverMoveEvent(QGraphicsSceneHoverEvent *e) override {
        const bool onKnob = QLineF(e->pos(), knobC()).length() <= 44;
        setToolTip(onKnob ? QCoreApplication::translate("Bench", "Came : clic = position suivante, clic droit = position precedente.") : QString());
        setCursor(onKnob ? Qt::PointingHandCursor : Qt::ArrowCursor);
    }
public:
    BenchSocket *a[3], *b[3];
};

// ---- Support de batterie Li-ion (porte-pile + element, comme sur la photo) --------------------
class BatteryHolder : public BenchModule {
public:
    BatteryHolder() : BenchModule(QCoreApplication::translate("Bench", "Support de batterie Li-ion"), 170, 170, QColor(228, 230, 233)) {
        p = addSocket("+", cRed, 55, 128);
        m = addSocket("-", cBlue, 115, 128);
        pIn = new BenchSocket(this, QString(), cRed, QPointF(55, 128));
        pIn->hide();
        sockets.push_back(pIn);                          // noeud interne : f.e.m. - Ri - borne +
        params = { {QCoreApplication::translate("Bench", "Tension a vide"), "V", 2.5, 4.3, 3.7, 0.05, 2},
                   {QCoreApplication::translate("Bench", "Resistance interne"), "ohm", 0.01, 5, 0.08, 0.01, 2},
                   {QCoreApplication::translate("Bench", "Capacite"), "mAh", 100, 5000, 2300, 50, 0} };
    }
    bool isSupply() const override { return true; }
    void sources(std::vector<BenchSrc> &s) override { s.push_back({pIn, m, bcplx(0, 0), params[0].value}); }
    void elements(std::vector<BenchElem> &e) override { e.push_back({pIn, p, 1.0 / std::max(0.001, params[1].value)}); }
    void post(const BenchSolution &sol) override {
        i = (sol.dcAt(pIn) - sol.dcAt(p)) / std::max(0.001, params[1].value);
    }
    void paintExtra(QPainter *p_) override {
        p_->setPen(QPen(QColor(40, 40, 44), 1.3));
        p_->setBrush(QColor(30, 32, 36));
        p_->drawRoundedRect(QRectF(50, 26, 70, 92), 6, 6);
        p_->setBrush(QColor(210, 212, 216));
        p_->drawRect(QRectF(78, 18, 14, 10));                               // plot + de l'element
        QFont f = p_->font(); f.setBold(true); f.setPixelSize(10); p_->setFont(f);
        p_->setPen(Qt::white);
        p_->drawText(QRectF(50, 26, 70, 92), Qt::AlignCenter, QStringLiteral("Li-ion\n20700\n%1 mAh").arg(fmt(params[2].value, 0)));
        f.setBold(false); f.setPixelSize(9); p_->setFont(f);
        p_->setPen(QColor(30, 30, 30));
        p_->drawText(QRectF(0, 134, w, 14), Qt::AlignCenter,
                     QCoreApplication::translate("Bench", "%1 V a vide  -  Ri = %2 ohm").arg(fmt(params[0].value, 2)).arg(fmt(params[1].value, 2)));
    }
    BenchSocket *p, *m, *pIn;
    double i = 0;
};

// ---- Panneau photovoltaique ---------------------------------------------------------------------
// Approximation lineaire (Thevenin Voc / Rs) en attente du modele a diode (cf. courbe I-V a definir) :
// utilisable pour cabler le panneau, pas encore pour tracer la caracteristique I(V) complete.
// Modele a une diode (le "vrai" modele, pas une approximation lineaire) : Iph - I0*(exp(Vd/nVt)-1) - Vd/Rsh,
// Vd = tension de jonction (noeud interne), Rs en serie vers la borne +. Resolu par iterations de Newton
// (methode du modele compagnon : a chaque iteration, la diode est remplacee par une conductance + une source
// de courant, linearisees autour du point de fonctionnement de l'iteration precedente) -- cf. BenchWindow::recompute().
class SolarPanel : public BenchModule {
public:
    static constexpr double kVt = 0.02585;    // kT/q a 25 degC (volts)
    // pas de resistance shunt explicite : a forte charge (R externe grande), une conductance shunt fixe
    // devient plus grande en valeur absolue que la conductance externe et rend la matrice mal conditionnee
    // (pivot quasi nul / signe incoherent). Le garde-fou generique 1e-9 du solveur suffit a eviter les
    // noeuds flottants ; ici Rsh est effectivement infinie (modele a diode simple, sans fuite shunt).
    SolarPanel() : BenchModule(QCoreApplication::translate("Bench", "Panneau photovoltaique"), 200, 220, QColor(40, 42, 46)) {
        p = addSocket("+", cRed, 55, 184);
        m = addSocket("-", QColor(60, 110, 230), 145, 184);
        pIn = new BenchSocket(this, QString(), cRed, QPointF(55, 184));
        pIn->hide();
        sockets.push_back(pIn);                           // noeud interne : jonction (diode + Iph) - Rs - borne +
        // valeurs par defaut : petite cellule du TP « Generateurs continus » eclairee par la lampe
        // (Voc ~ 8,6 V, Icc ~ 22,5 mA, Pmax ~ 0,11 W vers 7,5 V) ; reglables pour un panneau de toiture.
        params = { {QCoreApplication::translate("Bench", "Tension a vide Voc"), "V", 1, 60, 8.6, 0.1, 2},
                   {QCoreApplication::translate("Bench", "Courant de court-circuit Isc"), "A", 0.001, 15, 0.0225, 0.0005, 4},
                   {QCoreApplication::translate("Bench", "Facteur d'idealite"), "", 1.0, 2.0, 1.07, 0.05, 2},
                   {QCoreApplication::translate("Bench", "Resistance serie"), "ohm", 0.0, 50, 2, 0.5, 2},
                   {QCoreApplication::translate("Bench", "Eclairement"), "%", 0, 100, 100, 5, 0},
                   {QCoreApplication::translate("Bench", "Cellules en serie"), "", 1, 120, 36, 1, 0} };
    }
    bool isSupply() const override { return true; }
    bool nonlinear() const override { return true; }
    double voc() const { return params[0].value; }
    double isc() const { return params[1].value; }
    double nIdeal() const { return params[2].value; }
    double rs() const { return std::max(0.0, params[3].value); }
    double eclaire() const { return std::max(0.0, params[4].value / 100.0); }
    double iph() const { return isc() * eclaire(); }
    double ncell() const { return std::max(1.0, params[5].value); }
    // Tension thermique de TOUT le panneau : un panneau est une chaine de Ns cellules en serie, donc
    // l'exponentielle de la diode se fait sur V/(Ns.n.Vt) et non sur V/(n.Vt). C'est ce facteur Ns qui
    // donne au "coude" sa largeur reelle (quelques volts) : sans lui, un panneau 21,6 V se comporterait
    // comme une jonction unique et la caracteristique chuterait a la verticale juste avant Voc, ce qui
    // ne ressemble pas du tout au releve obtenu en TP.
    double vth() const { return ncell() * std::max(0.05, nIdeal()) * kVt; }
    // I0 cale pour que la courbe passe par (Voc, 0) a eclairement nominal : Iph = I0*(exp(Voc/Vth) - 1)
    double i0() const { return isc() / std::max(1e-9, std::expm1(voc() / vth())); }
    double diodeI(double vd) const {                      // courant de jonction (sens Iph : de m vers pIn)
        const double x = qBound(-700.0, vd / vth(), 700.0);
        return iph() - i0() * std::expm1(x);
    }
    double diodeG(double vd) const {                      // dI/dVd au point vd (toujours <= 0)
        const double x = qBound(-700.0, vd / vth(), 700.0);
        return -i0() / vth() * std::exp(x);
    }
    void elements(std::vector<BenchElem> &e) override {
        if (rs() > 1e-6) e.push_back({pIn, p, bcplx(1.0 / rs(), 0), 1.0 / rs()});
        // diodeG(vk) = dI/dVd avec I = diodeI, courant oriente de m vers pIn (cf. diodeI). L'element de
        // conductance stampe ici represente lui le courant oriente de pIn vers m (convention BenchElem{a,b,y}
        // : courant a->b = y*(Va-Vb)) ; il faut donc l'inverse de diodeG, sinon le modele compagnon presente
        // une conductance de signe oppose a la vraie diode (un court-circuit marche malgre tout car la
        // conductance est negligeable a faible Vd, mais pres du "coude" ou du circuit ouvert, le signe
        // errone fait diverger/osciller completement l'iteration de Newton).
        const double g = diodeG(vk);
        e.push_back({pIn, m, bcplx(-g, 0), -g});
    }
    void currents(std::vector<BenchCur> &c) override {
        const double id = diodeI(vk), g = diodeG(vk), ieq = id - g * vk;
        c.push_back({pIn, m, bcplx(ieq, 0), ieq});        // modele compagnon de Newton (entre dans pIn, sort de m)
    }
    void nlStep(const BenchSolution &sol) override {
        // Limitation "a la SPICE" de la tension de jonction (algorithme classique utilise dans tous les
        // simulateurs pour une diode/jonction exponentielle, cf. le "PNjlim" de Berkeley SPICE) : un pas de
        // Newton brut sur une exponentielle peut proposer une tension absurde (des milliers de volts) ou,
        // une fois limite naivement, faire osciller la solution pres du "coude" sans jamais se stabiliser.
        // L'astuce est de ne pas limiter la variation de tension de facon lineaire, mais de rabattre la
        // proposition sur une echelle logarithmique au-dela d'une tension critique vcrit (la tension a
        // partir de laquelle le courant de la diode passe les limites representables) : le pas reste alors
        // toujours de l'ordre de quelques Vt, meme quand le pas de Newton brut est enorme.
        const double vt = vth();
        const double vcrit = vt * std::log(vt / (std::sqrt(2.0) * std::max(1e-300, i0())));
        const double vold = vk;
        double vnew = sol.dcAt(pIn) - sol.dcAt(m);     // estimation brute de Newton
        if (vnew > vcrit && std::fabs(vnew - vold) > 2.0 * vt) {
            if (vold > 0.0) {
                const double arg = (vnew - vold) / vt;
                vnew = (arg > 0.0) ? vold + vt * std::log(arg) : vcrit;
            } else {
                vnew = vt * std::log(std::max(1e-12, vnew) / vt);
            }
        }
        vk = qBound(-5.0, vnew, voc() + 2.0);    // borne physique de secours (jonction d'une diode reelle)
    }
    void post(const BenchSolution &sol) override {
        u = sol.dcAt(p) - sol.dcAt(m);
        i = rs() > 1e-6 ? (sol.dcAt(pIn) - sol.dcAt(p)) / rs() : diodeI(vk);
        warn = (u < -0.5) ? QCoreApplication::translate("Bench", "Tension negative : le panneau est traverse a contre-sens.") : QString();
    }
    void paintExtra(QPainter *p_) override {
        const QRectF cell(26, 24, w - 52, 120);
        p_->setPen(QPen(QColor(160, 160, 165), 2));
        p_->setBrush(QColor(20, 30, 70));
        p_->drawRect(cell);
        p_->setPen(QPen(QColor(120, 150, 220), 1));
        for (int c = 1; c < 6; ++c) p_->drawLine(QPointF(cell.left() + cell.width() * c / 6.0, cell.top()),
                                                  QPointF(cell.left() + cell.width() * c / 6.0, cell.bottom()));
        p_->drawLine(QPointF(cell.left(), cell.center().y()), QPointF(cell.right(), cell.center().y()));
        QFont f = p_->font(); f.setBold(false); f.setPixelSize(9); p_->setFont(f);
        p_->setPen(QColor(230, 230, 230));
        p_->drawText(QRectF(0, 150, w, 14), Qt::AlignCenter,
                     QStringLiteral("Voc = %1 V   Isc = %2 A   (eclairement %3 %)").arg(fmt(voc(), 2)).arg(QString::number(isc(), 'g', 3)).arg(fmt(params[4].value, 0)));
        p_->drawText(QRectF(0, 166, w, 14), Qt::AlignCenter, QStringLiteral("U = %1 V   I = %2 A   P = %3 W").arg(fmt(u, 2)).arg(QString::number(i, 'g', 3)).arg(QString::number(u * i, 'g', 3)));
    }
    QString plateHtml() const override {
        return QCoreApplication::translate("Bench", "<h3>Panneau photovoltaique</h3><p>Modele a une diode (reel, non linearise a la main) : "
            "Iph - I0.(exp(Vd/nVt)-1) - Vd/Rsh, resolu par iterations de Newton a chaque calcul. "
            "Voc = %1 V, Isc = %2 A, facteur d'idealite = %3, Rs = %4 ohm.</p>"
            "<p>Point de fonctionnement actuel : U = %5 V, I = %6 A, P = %7 W.</p>")
            .arg(fmt(voc(), 2)).arg(fmt(isc(), 2)).arg(fmt(nIdeal(), 2)).arg(fmt(rs(), 2))
            .arg(fmt(u, 2)).arg(fmt(i, 2)).arg(fmt(u * i, 1));
    }
    BenchSocket *p, *m, *pIn;
    double u = 0, i = 0;
    double vk = 0;             // point de linearisation de Newton (tension de jonction), persiste entre calculs
};

// ---- Module MPPT (controleur de charge solaire) -------------------------------------------------
// Place-holder de cablage (bornes IN cote panneau, OUT cote batterie) ; la regulation MPPT elle-meme
// (recherche du point de puissance maximale) reste a modeliser avec la courbe I-V du panneau.
// Regule reellement le point de fonctionnement du panneau connecte en IN par "perturbation et
// observation" (P&O), l'algorithme reellement utilise par les regulateurs MPPT du commerce : a chaque
// iteration, on essaie une conductance d'entree legerement differente, on regarde si la puissance
// d'entree a augmente ou diminue par rapport a l'essai precedent, et on continue dans le meme sens (ou
// on inverse) en consequence -- exactement comme le ferait le vrai regulateur en "tatonnant" sa tension
// de reference. La puissance recueillie en IN est retransferee (avec un rendement reglable) en sortie
// sous forme d'une source de courant (la tension de sortie, elle, est imposee par ce qui est branche sur
// OUT -- typiquement une batterie).
class MpptModule : public BenchModule {
public:
    MpptModule() : BenchModule(QCoreApplication::translate("Bench", "Module MPPT"), 180, 150, QColor(235, 236, 238)) {
        inP = addSocket("IN+", cRed, 50, 40);
        inM = addSocket("IN-", QColor(60, 110, 230), 130, 40);
        outP = addSocket("OUT+", cRed, 50, 118);
        outM = addSocket("OUT-", QColor(60, 110, 230), 130, 118);
        params = { {QCoreApplication::translate("Bench", "Rendement"), "%", 50, 100, 95, 1, 0} };
    }
    bool nonlinear() const override { return true; }
    double eta() const { return qBound(0.0, params[0].value / 100.0, 1.0); }
    void elements(std::vector<BenchElem> &e) override {
        // charge vue par le panneau : une simple conductance (le point de fonctionnement que le P&O
        // est en train d'essayer). Pas de source compagnon ici, ce n'est pas une linearisation de
        // Newton d'une courbe connue, juste la resistance d'entree "testee" a cette iteration.
        e.push_back({inP, inM, bcplx(gin, 0), gin});
    }
    void currents(std::vector<BenchCur> &c) override {
        // puissance de sortie = rendement x puissance d'entree de l'iteration precedente, convertie en
        // courant a la tension de sortie mesuree (celle imposee par la batterie/charge branchee sur OUT).
        // Le denominateur en racine (plutot qu'une simple division) evite un courant qui explose si la
        // sortie n'est pas encore chargee (tension de sortie proche de 0, ex. OUT non branche).
        const double vo = voutCached;
        const double iout = eta() * pinCached * vo / (vo * vo + 0.25);
        c.push_back({outP, outM, bcplx(iout, 0), iout});
    }
    void nlStep(const BenchSolution &sol) override {
        const double vin = sol.dcAt(inP) - sol.dcAt(inM);
        const double iin = gin * vin;
        const double pin = vin * iin;
        if (std::abs(vin) < 1e-6 && std::abs(iin) < 1e-6) {
            // entree non cablee (ou circuit pas encore etabli, ex. pendant le cablage a la souris) : une
            // puissance nulle ici ne veut rien dire, et laisser gin deriver sans controle pendant que
            // rien n'est connecte fausserait la recherche le jour ou le panneau est reellement branche.
            // On remet l'etat a zero pour repartir proprement des que l'entree redevient valide.
            gin = 0.3; gstep = 0.05; dir = 1; pPrev = -1e18; settle = 0;
            pinCached = 0.0; voutCached = sol.dcAt(outP) - sol.dcAt(outM); vinM = 0.0; iinM = 0.0;
            return;
        }
        ++settle;
        // Le panneau (modele a diode) a lui-meme besoin de plusieurs iterations de Newton pour se
        // stabiliser sur SA tension au point de charge courant (cf. SolarPanel::nlStep) ; perturber gin
        // avant que cette tension se soit etablie reviendrait a juger une mesure de puissance bruitee /
        // transitoire. On laisse donc les toutes premieres iterations etablir une lecture fiable avant
        // de commencer a chercher le MPP.
        if (settle > 25) {
            // P&O : si la puissance a progresse dans le sens du dernier pas, on continue ; si elle a
            // recule, on a depasse le MPP : on rebrousse chemin ET on reduit le pas (convergence plus
            // fine a chaque demi-tour). Le pas ne s'eteint jamais totalement : un vrai regulateur MPPT
            // continue lui aussi a "papillonner" en permanence autour du point optimal.
            if (pin < pPrev) { dir = -dir; gstep *= 0.6; }
            gin = qBound(1e-6, gin + dir * gstep, 10.0);
            gstep = std::max(2e-4, gstep);
        }
        pPrev = pin;
        pinCached = std::max(0.0, pin);
        voutCached = sol.dcAt(outP) - sol.dcAt(outM);
        vinM = vin; iinM = iin;
    }
    void post(const BenchSolution &sol) override {
        u = sol.dcAt(outP) - sol.dcAt(outM);
        i = eta() * pinCached / std::max(0.5, std::abs(u));
    }
    void paintExtra(QPainter *p) override {
        p->setPen(QPen(QColor(150, 30, 30), 1));
        p->setBrush(QColor(190, 40, 40));
        p->drawRoundedRect(QRectF(40, 56, 100, 46), 4, 4);
        QFont f = p->font(); f.setBold(true); f.setPixelSize(9); p->setFont(f);
        p->setPen(Qt::white);
        p->drawText(QRectF(40, 56, 100, 46), Qt::AlignCenter, QStringLiteral("MPPT"));
        f.setBold(false); f.setPixelSize(8); p->setFont(f);
        p->setPen(QColor(90, 90, 90));
        p->drawText(QRectF(0, 20, w, 12), Qt::AlignCenter, QCoreApplication::translate("Bench", "entree panneau (IN)  /  sortie batterie (OUT)"));
        p->setPen(QColor(230, 230, 230));
        f.setPixelSize(9); p->setFont(f);
        p->drawText(QRectF(0, 106, w, 14), Qt::AlignCenter,
                    QStringLiteral("Vin=%1 V  Iin=%2 A  Pin=%3 W").arg(fmt(vinM, 2)).arg(QString::number(iinM, 'g', 3)).arg(QString::number(pinCached, 'g', 3)));
    }
    QString plateHtml() const override {
        return QCoreApplication::translate("Bench", "<h3>Module MPPT</h3><p>Recherche le point de puissance maximale du panneau "
            "branche en entree par perturbation et observation (P&O), comme un vrai regulateur MPPT, puis "
            "retransfere cette puissance en sortie (rendement reglable) a la tension imposee par la batterie.</p>"
            "<p>Point de fonctionnement actuel : Vin = %1 V, Iin = %2 A, Pin = %3 W, Pout = %4 W.</p>")
            .arg(fmt(vinM, 2)).arg(fmt(iinM, 2)).arg(fmt(pinCached, 1)).arg(fmt(eta() * pinCached, 1));
    }
    BenchSocket *inP, *inM, *outP, *outM;
    double gin = 0.3, gstep = 0.03, pPrev = -1e18, pinCached = 0.0, voutCached = 12.0;
    double vinM = 0.0, iinM = 0.0;
    int dir = 1;
    long settle = 0;
    double u = 0, i = 0;
};

// ---- Repartiteur (plaque plexi a 3 colonnes de douilles) ------------------------------------------
// D'apres les plaques du labo : chaque colonne est une barre commune (toutes ses douilles sont reliees),
// pratique pour distribuer un potentiel (phase, neutre, + ou 0 V) a plusieurs appareils.
class Repartiteur : public BenchModule {
public:
    static constexpr int N = 12;
    Repartiteur() : BenchModule(QCoreApplication::translate("Bench", "Repartiteur 3 x 12 douilles"), 190, 560, QColor(214, 226, 232)) {
        const QColor cols[3] = {cBlack, cBrown, cRed};
        const char *nm[3] = {"A", "B", "C"};
        for (int c = 0; c < 3; ++c)
            for (int r = 0; r < N; ++r)
                s[c][r] = addSocket(QStringLiteral("%1%2").arg(nm[c]).arg(r + 1), cols[c], 45 + 50 * c, 60 + 40 * r);
    }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &l) override {
        for (int c = 0; c < 3; ++c) for (int r = 0; r + 1 < N; ++r) l.push_back({s[c][r], s[c][r + 1]});
    }
    void paintExtra(QPainter *p) override {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(255, 255, 255, 90));
        p->drawRoundedRect(QRectF(10, 30, w - 20, h - 40), 6, 6);
        p->setPen(QPen(QColor(185, 160, 95), 1.5));                              // barre commune de chaque colonne
        p->setBrush(QColor(215, 190, 120, 70));
        for (int c = 0; c < 3; ++c) p->drawRoundedRect(QRectF(45 + 50 * c - 21, 40, 42, 40 * (N - 1) + 44), 8, 8);
        p->setPen(QColor(90, 90, 90));
        for (QPointF q : {QPointF(18, 38), QPointF(w - 18, 38), QPointF(18, h - 18), QPointF(w - 18, h - 18)}) {
            p->setBrush(QColor(200, 200, 205)); p->drawEllipse(q, 4, 4);
        }
    }
    BenchSocket *s[3][N];
};

// ---- Boite de connexion a bornes automatiques (type Wago) -----------------------------------------------------
class BoiteConnexion : public BenchModule {
public:
    BoiteConnexion() : BenchModule(QCoreApplication::translate("Bench", "Boite de connexion 2 x 4 bornes"), 220, 190, QColor(70, 72, 78)) {
        for (int k = 0; k < 4; ++k) {
            l[k] = addSocket(QStringLiteral("L%1").arg(k + 1), cRed, 62, 52 + 34 * k);
            n[k] = addSocket(QStringLiteral("N%1").arg(k + 1), cBlue, 158, 52 + 34 * k);
        }
    }
    bool hasLinks() const override { return true; }
    void links(std::vector<std::pair<BenchSocket *, BenchSocket *>> &lk) override {
        for (int k = 0; k < 3; ++k) { lk.push_back({l[k], l[k + 1]}); lk.push_back({n[k], n[k + 1]}); }
    }
    void paintExtra(QPainter *p) override {
        for (int side = 0; side < 2; ++side) {
            const double x = side ? 130 : 34;
            p->setPen(QPen(QColor(30, 30, 32), 1));
            p->setBrush(QColor(225, 225, 222));
            p->drawRoundedRect(QRectF(x, 32, 56, 142), 4, 4);
            p->setBrush(side ? QColor(40, 90, 210) : QColor(200, 60, 40));          // leviers de couleur
            for (int k = 0; k < 4; ++k) p->drawRect(QRectF(x + 40, 44 + 34 * k, 12, 16));
        }
        p->setPen(QColor(230, 230, 230));
        QFont f = p->font(); f.setPixelSize(10); f.setBold(true); p->setFont(f);
        p->drawText(QRectF(0, 172, w, 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "L  (reliees)          N  (reliees)"));
    }
    BenchSocket *l[4], *n[4];
};

// ---- Resistance du casier (resistances de puissance 1/4 W en boite) --------------------------------------
class ResCasier : public BenchModule {
public:
    static const std::vector<double> &values() {
        static const std::vector<double> v = {10, 22, 47, 100, 220, 270, 470, 680, 1000, 2200, 4700, 10000, 22000, 47000, 100000};
        return v;
    }
    ResCasier() : BenchModule(QCoreApplication::translate("Bench", "Resistance du casier"), 170, 120, QColor(236, 214, 70)) {
        a = addSocket("1", cBlack, 40, 86);
        b = addSocket("2", cBlack, 130, 86);
        params = { {QCoreApplication::translate("Bench", "Valeur (rang dans le casier : 10, 22, 47, 100, 220, 270, 470, 680, 1k...)"), "", 0, double(values().size() - 1), 3, 1, 0},
                   {QCoreApplication::translate("Bench", "Puissance admissible"), "W", 0.125, 10, 0.25, 0.125, 3} };
        wheelParam = 0;
    }
    double r() const { const int i = qBound(0, int(std::lround(params[0].value)), int(values().size()) - 1); return values()[i]; }
    void elements(std::vector<BenchElem> &e) override { e.push_back({a, b, 1.0 / r()}); }
    void post(const BenchSolution &sol) override {
        const double u = std::max(std::abs(sol.at(a) - sol.at(b)), std::abs(sol.dcAt(a) - sol.dcAt(b)));
        pw = u * u / r();
        warn = pw > params[1].value * 1.001 ? QCoreApplication::translate("Bench", "SURCHAUFFE : %1 W > %2 W").arg(QString::number(pw, 'g', 3)).arg(params[1].value) : QString();
    }
    static QString label(double v) {
        if (v >= 1000) return QString::number(v / 1000.0, 'g', 3) + " k";
        return QString::number(v, 'g', 3) + " ";
    }
    void paintExtra(QPainter *p) override {
        // corps de la resistance avec ses anneaux de couleur (code CEI : 2 chiffres + multiplicateur + or)
        static const QColor code[10] = {QColor(20, 20, 20), QColor(120, 70, 30), QColor(210, 30, 30), QColor(240, 130, 20),
                                        QColor(240, 220, 30), QColor(40, 160, 60), QColor(40, 80, 210), QColor(140, 60, 180),
                                        QColor(140, 140, 140), QColor(250, 250, 250)};
        const double v = r();
        const int e = int(std::floor(std::log10(v))) - 1;
        const int d = int(std::lround(v / std::pow(10.0, e)));
        p->setPen(QPen(QColor(150, 150, 150), 2));
        p->drawLine(QPointF(30, 50), QPointF(140, 50));
        p->setPen(QPen(QColor(120, 100, 70), 1));
        p->setBrush(QColor(222, 196, 150));
        p->drawRoundedRect(QRectF(52, 40, 66, 20), 8, 8);
        const QColor bands[4] = {code[(d / 10) % 10], code[d % 10], code[qBound(0, e, 9)], QColor(200, 165, 40)};
        for (int k = 0; k < 4; ++k) {
            p->setPen(Qt::NoPen);
            p->setBrush(bands[k]);
            p->drawRect(QRectF(62 + 11 * k + (k == 3 ? 8 : 0), 40, 5, 20));
        }
        QFont f = p->font(); f.setPixelSize(12); f.setBold(true); p->setFont(f);
        p->setPen(QColor(30, 30, 30));
        p->drawText(QRectF(0, 22, w, 16), Qt::AlignCenter, label(v) + QCoreApplication::translate("Bench", "ohm  -  ") + QString::number(params[1].value) + " W");
    }
    BenchSocket *a, *b;
    double pw = 0;
};

} // namespace

// =====================================================================================
//  Fenetre
// =====================================================================================
QStringList BenchWindow::kinds()
{
    return { QT_TRANSLATE_NOOP("Bench", "Pupitre d'alimentation"), QT_TRANSLATE_NOOP("Bench", "Rheostat 1400 ohm / 1 A"), QT_TRANSLATE_NOOP("Bench", "Rheostat 2000 ohm / 0,2 A"),
             QT_TRANSLATE_NOOP("Bench", "Boite a decades R50"), QT_TRANSLATE_NOOP("Bench", "Charge inductive"), QT_TRANSLATE_NOOP("Bench", "Condensateurs 3 x 5 uF"),
             QT_TRANSLATE_NOOP("Bench", "Lampe a incandescence"), QT_TRANSLATE_NOOP("Bench", "Pince multifonction (serie)"), QT_TRANSLATE_NOOP("Bench", "Oscilloscope 2 voies"), QT_TRANSLATE_NOOP("Bench", "Sonde differentielle"),
             QT_TRANSLATE_NOOP("Bench", "Multimetre numerique"), QT_TRANSLATE_NOOP("Bench", "Alimentation continue 2 x 30 V"), QT_TRANSLATE_NOOP("Bench", "Bornier de distribution"),
             QT_TRANSLATE_NOOP("Bench", "Pince wattmetre 600 A (F205)"), QT_TRANSLATE_NOOP("Bench", "Pince wattmetre 1000 A (F407)"), QT_TRANSLATE_NOOP("Bench", "Pince wattmetre 1000 A (F27)"),
             QT_TRANSLATE_NOOP("Bench", "Pince de courant (sortie oscilloscope)"),
             QT_TRANSLATE_NOOP("Bench", "Charge resistive triphasee"), QT_TRANSLATE_NOOP("Bench", "Charge inductive triphasee"), QT_TRANSLATE_NOOP("Bench", "Charge capacitive triphasee"),
             QT_TRANSLATE_NOOP("Bench", "Transformateur monophase"), QT_TRANSLATE_NOOP("Bench", "Transformateur triphase"), QT_TRANSLATE_NOOP("Bench", "Ampoule LED"),
             QT_TRANSLATE_NOOP("Bench", "Inverseur tripolaire"), QT_TRANSLATE_NOOP("Bench", "Support de batterie Li-ion"), QT_TRANSLATE_NOOP("Bench", "Panneau photovoltaique"), QT_TRANSLATE_NOOP("Bench", "Module MPPT"),
             QT_TRANSLATE_NOOP("Bench", "Repartiteur 3 x 12 douilles"), QT_TRANSLATE_NOOP("Bench", "Boite de connexion 2 x 4 bornes"), QT_TRANSLATE_NOOP("Bench", "Resistance du casier") };
}

BenchModule *BenchWindow::addModule(const QString &kind, QPointF pos)
{
    BenchModule *m = nullptr;
    int i = kinds().indexOf(kind);
    if (i == 0)                                            // un seul pupitre par banc : c'est le meuble lui-meme
        for (BenchModule *o : m_modules)
            if (o->kind == 0) { if (m_label) m_label->setText(QCoreApplication::translate("Bench", "Le pupitre est deja sur le banc.")); return o; }
    switch (i) {
    case 0: m = new Pupitre; break;
    case 1: m = new Rheostat(1400, 1.0); break;
    case 2: m = new Rheostat(2000, 0.2); break;
    case 3: m = new Decades; break;
    case 4: m = new Inductor; break;
    case 5: m = new Capas; break;
    case 6: m = new Lamp; break;
    case 7: m = new Pince; break;
    case 8: m = new Scope; break;
    case 9: m = new Probe; break;
    case 10: m = new Multimeter; break;
    case 11: m = new DcSupply; break;
    case 12: m = new Bornier; break;
    case 13: m = new PowerClamp(0); break;
    case 14: m = new PowerClamp(1); break;
    case 15: m = new PowerClamp(2); break;
    case 16: m = new CurrentProbe; break;
    case 17: m = new ResCart; break;
    case 18: m = new IndCart; break;
    case 19: m = new CapCart; break;
    case 20: m = new Trafo; break;
    case 21: m = new TrafoTri; break;
    case 22: m = new LedLamp; break;
    case 23: m = new InverseurTri; break;
    case 24: m = new BatteryHolder; break;
    case 25: m = new SolarPanel; break;
    case 26: m = new MpptModule; break;
    case 27: m = new Repartiteur; break;
    case 28: m = new BoiteConnexion; break;
    case 29: m = new ResCasier; break;
    default: return nullptr;
    }
    m->kind = i;
    pos = (pos.x() < -1e8) ? findSlot(m) : pos;
    m->setPos(pos);
    m->changed = [this] { recompute(); };
    m_scene->addItem(m);
    m_modules.push_back(m);
    recompute();
    return m;
}

bool BenchWindow::connectSockets(BenchSocket *a, BenchSocket *b, const QColor &col)
{
    if (!a || !b || a == b) return false;
    auto *w = new BenchWire(a, b, col);
    m_scene->addItem(w);
    m_wires.push_back(w);
    recompute();
    return true;
}

void BenchWindow::removeWire(BenchWire *w)
{
    m_wires.erase(std::remove(m_wires.begin(), m_wires.end(), w), m_wires.end());
    m_scene->removeItem(w);
    delete w;
    recompute();
}

void BenchWindow::removeModule(BenchModule *m)
{
    for (BenchSocket *s : m->sockets) {
        std::vector<BenchWire *> ws = s->wires;
        for (BenchWire *w : ws) {
            m_wires.erase(std::remove(m_wires.begin(), m_wires.end(), w), m_wires.end());
            m_scene->removeItem(w);
            delete w;
        }
    }
    m_modules.erase(std::remove(m_modules.begin(), m_modules.end(), m), m_modules.end());
    m_scene->removeItem(m);
    delete m;
    recompute();
}

void BenchWindow::clearAll()
{
    while (!m_wires.empty()) { BenchWire *w = m_wires.back(); m_wires.pop_back(); m_scene->removeItem(w); delete w; }
    while (!m_modules.empty()) { BenchModule *m = m_modules.back(); m_modules.pop_back(); m_scene->removeItem(m); delete m; }
    recompute();
}

QPointF BenchWindow::findSlot(BenchModule *m) const
{
    // pupitre : place fixe ; appareils : sur la tablette de la console ; charges a gauche, transformateurs a droite
    if (m->kind == 0) return kBenchPos;
    const bool trafo = (m->kind == 20 || m->kind == 21);
    std::vector<QRectF> zones;
    if (m->instrument) zones = {kZoneTop, kZoneUnder};
    else if (trafo) zones = {kZoneRight, kZoneUnder, kZoneLeft};
    else zones = {kZoneLeft, kZoneUnder, kZoneRight};
    for (const QRectF &z : zones) {
        const bool onShelf = (z == kZoneTop);              // les appareils sont poses sur la tablette : on remplit par le bas
        const double span = z.height() - m->h;
        for (double k = 0; k <= span; k += 10) {
            const double y = onShelf ? z.bottom() - m->h - k : z.top() + k;
            for (double x = z.left(); x + m->w <= z.right(); x += 10) {
                const QRectF r(x, y, m->w, m->h);
                bool free = true;
                for (BenchModule *o : m_modules)
                    if (o != m && o->kind != 0 && o->sceneBoundingRect().adjusted(-14, -14, 14, 14).intersects(r)) { free = false; break; }
                if (free) return QPointF(x, y);
            }
        }
    }
    const QRectF &z = zones[0];                            // plus de place : on pose quand meme le module dans sa zone
    return QPointF(z.left() + 20 * (m_modules.size() % 10), z == kZoneTop ? z.bottom() - m->h : z.top());
}

void BenchWindow::arrange()
{
    std::vector<BenchModule *> ms = m_modules;
    std::stable_sort(ms.begin(), ms.end(), [](BenchModule *a, BenchModule *b) { return a->kind < b->kind; });
    for (BenchModule *m : ms) m->setPos(-5000, -5000);
    for (BenchModule *m : ms) m->setPos(findSlot(m));
}

void BenchWindow::drawTable()
{
    auto rect = [this](const QRectF &r, const QPen &pen, const QBrush &br, double z) {
        auto *it = m_scene->addRect(r, pen, br); it->setZValue(z); return it;
    };
    auto label = [this](const QString &t, double x, double y, const QColor &col) {
        auto *it = m_scene->addSimpleText(t); it->setPos(x, y); it->setBrush(col); it->setZValue(-12);
    };
    rect(QRectF(0, 0, kTableW, kFloorY), Qt::NoPen, QColor(236, 232, 214), -30);                     // mur
    rect(QRectF(0, kFloorY, kTableW, kTableH - kFloorY), Qt::NoPen, QColor(150, 170, 120), -30);     // sol
    // emplacements au sol, de part et d'autre du banc
    const QPen dash(QColor(150, 150, 140), 2, Qt::DashLine);
    rect(kZoneLeft.adjusted(-8, -8, 8, 8), dash, Qt::NoBrush, -25);
    rect(kZoneRight.adjusted(-8, -8, 8, 8), dash, Qt::NoBrush, -25);
    label(QCoreApplication::translate("Bench", "CHARGES (resistive, inductive, capacitive, rheostats...)"), kZoneLeft.left() + 4, kZoneLeft.top() - 28, QColor(120, 120, 110));
    label(QCoreApplication::translate("Bench", "TRANSFORMATEURS (monophase, triphase)"), kZoneRight.left() + 4, kZoneRight.top() - 28, QColor(120, 120, 110));
    label(QCoreApplication::translate("Bench", "APPAREILS DE MESURE (poses sur la tablette du pupitre)"), kZoneTop.left(), 4, QColor(120, 120, 110));
}

bool BenchWindow::saveToFile(const QString &path) const
{
    QJsonArray ms, ws;
    for (BenchModule *m : m_modules) {
        QJsonArray pv;
        for (const BenchParam &p : m->params) pv.append(p.value);
        const int wi = m->clampedWire() ? (int)(std::find(m_wires.begin(), m_wires.end(), m->clampedWire()) - m_wires.begin()) : -1;
        ms.append(QJsonObject{{"kind", kinds().value(m->kind)}, {"x", m->pos().x()}, {"y", m->pos().y()}, {"params", pv},
                              {"clamp", wi >= (int)m_wires.size() ? -1 : wi}});
    }
    auto ref = [&](BenchSocket *s) {
        int mi = (int)(std::find(m_modules.begin(), m_modules.end(), s->module) - m_modules.begin());
        int si = (int)(std::find(s->module->sockets.begin(), s->module->sockets.end(), s) - s->module->sockets.begin());
        return QJsonArray{mi, si};
    };
    for (BenchWire *w : m_wires)
        ws.append(QJsonObject{{"a", ref(w->a)}, {"b", ref(w->b)}, {"color", w->color().name()}});
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(QJsonObject{{"voltix_bench", 1}, {"modules", ms}, {"wires", ws}}).toJson());
    return true;
}

bool BenchWindow::loadFromFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject() || !doc.object().contains("voltix_bench")) return false;
    clearAll();
    std::vector<BenchModule *> made;
    std::vector<int> clampIdx;
    for (const QJsonValue &v : doc.object().value("modules").toArray()) {
        const QJsonObject o = v.toObject();
        BenchModule *m = addModule(o.value("kind").toString(), QPointF(o.value("x").toDouble(), o.value("y").toDouble()));
        if (!m) {                                   // appareil inconnu (retire d'une version a l'autre) :
            made.push_back(nullptr);                // on garde la place pour ne pas decaler les fils
            clampIdx.push_back(-1);                 // des autres appareils, et on continue le chargement
            continue;
        }
        const QJsonArray pv = o.value("params").toArray();
        for (int i = 0; i < pv.size() && i < (int)m->params.size(); ++i)
            m->params[i].value = qBound(m->params[i].min, pv[i].toDouble(), m->params[i].max);
        made.push_back(m);
        clampIdx.push_back(o.value("clamp").toInt(-1));
    }
    auto sock = [&](const QJsonValue &r) -> BenchSocket * {
        const QJsonArray a = r.toArray();
        const int mi = a.at(0).toInt(-1), si = a.at(1).toInt(-1);
        if (mi < 0 || mi >= (int)made.size() || !made[mi]) return nullptr;
        if (si < 0 || si >= (int)made[mi]->sockets.size()) return nullptr;
        return made[mi]->sockets[si];
    };
    for (const QJsonValue &v : doc.object().value("wires").toArray()) {
        const QJsonObject o = v.toObject();
        connectSockets(sock(o.value("a")), sock(o.value("b")), QColor(o.value("color").toString()));
    }
    for (size_t i = 0; i < made.size(); ++i)
        if (made[i] && clampIdx[i] >= 0 && clampIdx[i] < (int)m_wires.size()) made[i]->clampTo(m_wires[clampIdx[i]]);
    recompute();
    return true;
}

void BenchWindow::showEvent(QShowEvent *e)
{
    QMainWindow::showEvent(e);
    if (!m_fitted) { m_fitted = true; m_view->fitInView(kViewBench, Qt::KeepAspectRatio); }
}

bool BenchWindow::recompute()
{
    // 1) reseaux = douilles reliees par des fils (union-find)
    std::vector<BenchSocket *> all;
    for (BenchModule *m : m_modules) for (BenchSocket *s : m->sockets) { s->net = (int)all.size(); all.push_back(s); }
    int N = (int)all.size();
    std::vector<int> par(N);
    for (int i = 0; i < N; ++i) par[i] = i;
    std::function<int(int)> find = [&](int x) { while (par[x] != x) { par[x] = par[par[x]]; x = par[x]; } return x; };
    for (BenchWire *w : m_wires) par[find(w->a->net)] = find(w->b->net);
    for (BenchModule *m : m_modules) {                       // liaisons internes (bornier...)
        std::vector<std::pair<BenchSocket *, BenchSocket *>> lk;
        m->links(lk);
        for (auto &pr : lk) par[find(pr.first->net)] = find(pr.second->net);
    }

    // 2) masse = neutre du pupitre (sinon premiere douille)
    int groundRoot = N ? find(0) : 0;
    for (BenchModule *m : m_modules)
        if (m->isSupply())
            for (BenchSocket *s : m->sockets) if (s->name == "N") groundRoot = find(s->net);

    std::vector<int> idOf(N, -1);
    int nets = 0;
    if (N) { idOf[groundRoot] = 0; nets = 1; }
    std::vector<int> netOf(N);
    for (int i = 0; i < N; ++i) {
        int r = find(i);
        if (idOf[r] < 0) idOf[r] = nets++;
        netOf[i] = idOf[r];
    }
    for (int i = 0; i < N; ++i) all[i]->net = netOf[i];

    // 3) elements, sources et courants. Les elements non lineaires (diode du panneau solaire...) sont
    // resolus par iterations de Newton sur le point de fonctionnement continu : a chaque iteration on
    // reconstruit elements()/currents() (qui dependent du point de linearisation interne du module, mis a
    // jour par nlStep()) et on reresout, jusqu'a convergence des tensions continues.
    std::vector<BenchElem> el; std::vector<BenchSrc> src; std::vector<BenchCur> cur;
    const bool anyNL = std::any_of(m_modules.begin(), m_modules.end(), [](BenchModule *m) { return m->nonlinear(); });

    int nn = std::max(0, nets - 1), ns = 0, D = 0;
    BenchSolution sol;
    sol.all = all;
    for (BenchModule *m : m_modules) m->links(sol.links);

    auto gather = [&] {
        el.clear(); src.clear(); cur.clear();
        for (BenchModule *m : m_modules) { m->elements(el); m->sources(src); m->currents(cur); }
        ns = (int)src.size();
        D = nn + ns;
    };
    gather();

    // resolution (MNA) en alternatif (phaseurs, 50 Hz) puis en continu (bobines = resistance, condensateurs = ouverts)
    auto solveSys = [&](bool dc, std::vector<bcplx> &out, std::vector<bcplx> *xs = nullptr) -> bool {
        out.assign(std::max(nets, 1), bcplx(0, 0));
        if (D <= 0) return true;
        std::vector<bcplx> A((size_t)D * D, bcplx(0, 0)), b(D, bcplx(0, 0));
        auto at = [&](int r, int c) -> bcplx & { return A[(size_t)r * D + c]; };
        for (int k = 0; k < nn; ++k) at(k, k) += 1e-9;                        // evite les noeuds flottants
        for (const BenchElem &e : el) {
            int i = e.a->net - 1, j = e.b->net - 1;
            if (e.a->net == e.b->net) continue;
            bcplx y = dc ? bcplx(e.ydc >= 0 ? e.ydc : e.y.real(), 0) : e.y;
            if (i >= 0) at(i, i) += y;
            if (j >= 0) at(j, j) += y;
            if (i >= 0 && j >= 0) { at(i, j) -= y; at(j, i) -= y; }
        }
        for (const BenchCur &cu : cur) {                                      // courants imposes (modele compagnon)
            const bcplx ii = dc ? bcplx(cu.idc, 0) : cu.i;
            const int ia = cu.a->net - 1, ib = cu.b->net - 1;
            if (ia >= 0) b[ia] += ii;
            if (ib >= 0) b[ib] -= ii;
        }
        for (int k = 0; k < ns; ++k) {
            int row = nn + k, ip = src[k].p->net - 1, in = src[k].n->net - 1;
            if (ip >= 0) { at(ip, row) += 1.0; at(row, ip) += 1.0; }
            if (in >= 0) { at(in, row) -= 1.0; at(row, in) -= 1.0; }
            b[row] = dc ? bcplx(src[k].vdc, 0) : src[k].v;
        }
        for (int c = 0; c < D; ++c) {                                          // elimination de Gauss (pivot partiel)
            int piv = c;
            for (int r = c + 1; r < D; ++r) if (std::abs(at(r, c)) > std::abs(at(piv, c))) piv = r;
            if (std::abs(at(piv, c)) < 1e-12) return false;
            if (piv != c) { for (int k = 0; k < D; ++k) std::swap(at(c, k), at(piv, k)); std::swap(b[c], b[piv]); }
            for (int r = c + 1; r < D; ++r) {
                bcplx f = at(r, c) / at(c, c);
                if (f == bcplx(0, 0)) continue;
                for (int k = c; k < D; ++k) at(r, k) -= f * at(c, k);
                b[r] -= f * b[c];
            }
        }
        std::vector<bcplx> x(D);
        for (int r = D - 1; r >= 0; --r) {
            bcplx s = b[r];
            for (int k = r + 1; k < D; ++k) s -= at(r, k) * x[k];
            x[r] = s / at(r, r);
        }
        for (int k = 0; k < nn; ++k) out[k + 1] = x[k];
        if (xs) xs->assign(x.begin() + nn, x.end());
        return true;
    };
    std::vector<bcplx> dcv, xac, xdc;
    bool ok = false;
    // les elements non lineaires (diode) peuvent rester tres longtemps "plats" (conductance quasi nulle)
    // avant de s'activer brusquement pres de leur point de coude : comparer les tensions d'une iteration a
    // l'autre pour decider d'arreter plus tot serait trompeur (le systeme peut sembler stable alors que le
    // point de linearisation interne est encore loin de son reglage final). On fait donc un nombre fixe
    // d'iterations, largement suffisant pour une marche de Newton amortie (pas limite dans nlStep()).
    const int maxIter = anyNL ? 250 : 1;
    for (int iter = 0; iter < maxIter; ++iter) {
        if (iter > 0) gather();
        ok = solveSys(false, sol.v, &xac) && solveSys(true, dcv, &xdc);
        if (!ok) break;
        sol.vdc.assign(std::max(nets, 1), 0.0);
        for (size_t k = 0; k < dcv.size() && k < sol.vdc.size(); ++k) sol.vdc[k] = dcv[k].real();
        if (!anyNL) break;
        for (BenchModule *m : m_modules) if (m->nonlinear()) m->nlStep(sol);
    }
    sol.el = el;
    sol.src = src;
    for (int i = 0; i < N; ++i) all[i]->idx = i;
    {   // ohmmetre : resistance vue entre deux douilles, circuit hors tension (sources = courts-circuits)
        struct R { int a, b; double g; };
        auto rs = std::make_shared<std::vector<R>>();
        for (const BenchElem &e : el) rs->push_back({e.a->net, e.b->net, e.ydc >= 0 ? e.ydc : e.y.real()});
        for (const BenchSrc &s : src) rs->push_back({s.p->net, s.n->net, 1e6});
        const int nets_ = nets;
        sol.rdc = [rs, nets_](const BenchSocket *p, const BenchSocket *q) -> double {
            const int n = nets_ - 1;
            if (p->net == q->net) return 0.0;
            if (n <= 0) return 1e12;
            std::vector<double> A((size_t)n * n, 0.0), b(n, 0.0);
            auto at = [&](int r, int k) -> double & { return A[(size_t)r * n + k]; };
            for (int k = 0; k < n; ++k) at(k, k) += 1e-9;
            for (const R &e : *rs) {
                int i = e.a - 1, j = e.b - 1;
                if (e.a == e.b) continue;
                if (i >= 0) at(i, i) += e.g;
                if (j >= 0) at(j, j) += e.g;
                if (i >= 0 && j >= 0) { at(i, j) -= e.g; at(j, i) -= e.g; }
            }
            if (p->net > 0) b[p->net - 1] += 1.0;
            if (q->net > 0) b[q->net - 1] -= 1.0;
            for (int cc = 0; cc < n; ++cc) {
                int piv = cc;
                for (int r = cc + 1; r < n; ++r) if (std::abs(at(r, cc)) > std::abs(at(piv, cc))) piv = r;
                if (std::abs(at(piv, cc)) < 1e-15) return 1e12;
                if (piv != cc) { for (int k = 0; k < n; ++k) std::swap(at(cc, k), at(piv, k)); std::swap(b[cc], b[piv]); }
                for (int r = cc + 1; r < n; ++r) {
                    const double f = at(r, cc) / at(cc, cc);
                    if (f == 0.0) continue;
                    for (int k = cc; k < n; ++k) at(r, k) -= f * at(cc, k);
                    b[r] -= f * b[cc];
                }
            }
            std::vector<double> x(n);
            for (int r = n - 1; r >= 0; --r) {
                double s = b[r];
                for (int k = r + 1; k < n; ++k) s -= at(r, k) * x[k];
                x[r] = s / at(r, r);
            }
            const double vp = p->net > 0 ? x[p->net - 1] : 0.0, vq = q->net > 0 ? x[q->net - 1] : 0.0;
            return std::abs(vp - vq);
        };
    }
    sol.iin.assign(N, bcplx(0, 0));
    sol.iindc.assign(N, 0.0);
    if (ok) {
        auto vAt = [&](const std::vector<bcplx> &v, int net) { return net < (int)v.size() ? v[net] : bcplx(0, 0); };
        for (const BenchElem &e : el) {
            if (e.a->net == e.b->net) continue;
            const bcplx i = (vAt(sol.v, e.a->net) - vAt(sol.v, e.b->net)) * e.y;
            const double yd = e.ydc >= 0 ? e.ydc : e.y.real();
            const double id = (vAt(dcv, e.a->net) - vAt(dcv, e.b->net)).real() * yd;
            sol.iin[e.a->idx] += i;  sol.iin[e.b->idx] -= i;
            sol.iindc[e.a->idx] += id; sol.iindc[e.b->idx] -= id;
        }
        for (int k = 0; k < ns && k < (int)xac.size() && k < (int)xdc.size(); ++k) {
            sol.iin[src[k].p->idx] += xac[k];  sol.iin[src[k].n->idx] -= xac[k];
            sol.iindc[src[k].p->idx] += xdc[k].real(); sol.iindc[src[k].n->idx] -= xdc[k].real();
        }
        // courants imposes (modele compagnon des elements non lineaires, ex. diode, sortie MPPT...) :
        // meme convention que les sources ideales ci-dessus ("entre dans a, sort de b"), sinon un
        // ampermetre/multimetre branche directement sur une douille reliee uniquement a un BenchCur
        // (ex. la borne "-" du panneau, ou la sortie du module MPPT) lirait toujours zero.
        for (const BenchCur &cu : cur) {
            sol.iin[cu.a->idx] += cu.i;  sol.iin[cu.b->idx] -= cu.i;
            sol.iindc[cu.a->idx] += cu.idc; sol.iindc[cu.b->idx] -= cu.idc;
        }
    }
    sol.vdc.assign(std::max(nets, 1), 0.0);
    for (size_t k = 0; k < dcv.size() && k < sol.vdc.size(); ++k) sol.vdc[k] = dcv[k].real();

    // 4) affichage
    for (BenchSocket *s : all) {
        bcplx v = sol.at(s);
        QString tip = QCoreApplication::translate("Bench", "%1 : %2 V  %3 deg (par rapport au neutre)")
                          .arg(s->name).arg(fmt(std::abs(v), 1)).arg(fmt(std::arg(v) * 180.0 / 3.141592653589793, 0));
        if (std::abs(sol.dcAt(s)) > 1e-3) tip += QCoreApplication::translate("Bench", "   |   continu : %1 V").arg(fmt(sol.dcAt(s), 3));
        s->setToolTip(tip);
    }
    QStringList msgs;
    for (BenchModule *m : m_modules) { m->warn.clear(); m->post(sol); m->update(); }
    if (!ok) msgs << QCoreApplication::translate("Bench", "Court-circuit ou circuit non resoluble : calcul impossible.");
    for (BenchModule *m : m_modules) if (!m->warn.isEmpty()) msgs << (m->title + " : " + m->warn);
    m_status = msgs.isEmpty() ? QCoreApplication::translate("Bench", "Circuit OK - 50 Hz") : msgs.join("   |   ");
    if (m_label) m_label->setText(m_status);
    m_sol = sol;
    return ok;
}

// =====================================================================================
//  Diagramme de Fresnel (outil, uniquement depuis le banc d'electrotechnique)
// =====================================================================================
namespace {

class FresnelPlot : public QWidget {
public:
    struct Phasor { bool active = false; bool current = false; QString label; bcplx v; QColor col; int from = -1;
                    std::vector<int> sumOf; };     // somme vectorielle : construction bout a bout en pointilles
    std::vector<Phasor> items;
    double refAng = 0.0;                   // phase de la reference (radians) : ramenee sur l'axe horizontal
    QString refName;
    QSize sizeHint() const override { return QSize(620, 600); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        const QPointF c(width() / 2.0, height() / 2.0 + 42);          // place pour la legende en haut
        // deux echelles independantes : sans cela, 230 V et 0,5 A sur le meme dessin rendent le courant
        // invisible. C'est exactement ce que fait l'etudiant sur son papier millimetre (une echelle pour
        // les tensions, une autre pour les courants), et les deux sont rappelees sous le diagramme.
        double umax = 0, imax = 0;
        for (const Phasor &ph : items)
            if (ph.active) (ph.current ? imax : umax) = std::max(ph.current ? imax : umax, std::abs(ph.v));
        const double R = std::max(40.0, std::min(width() - 20.0, height() - 150.0) / 2.0 - 30);
        // courants a une echelle plus petite que les tensions (comme sur le papier du TP) pour ne pas les confondre
        double ku = umax > 1e-9 ? R / umax : 0.0, ki = imax > 1e-9 ? (umax > 1e-9 ? 0.55 : 1.0) * R / imax : 0.0;
        p.setPen(QPen(QColor(230, 230, 230), 1));
        p.setBrush(Qt::NoBrush);
        for (int k = 1; k <= 4; ++k) p.drawEllipse(c, R * k / 4.0, R * k / 4.0);
        for (int k = 0; k < 12; ++k) {
            const double a = k * M_PI / 6.0;
            p.drawLine(c, c + QPointF(R * std::cos(a), -R * std::sin(a)));
        }
        p.setPen(QPen(QColor(170, 170, 170), 1));
        p.drawLine(QPointF(c.x() - R - 14, c.y()), QPointF(c.x() + R + 14, c.y()));
        p.drawLine(QPointF(c.x(), c.y() - R - 14), QPointF(c.x(), c.y() + R + 14));
        QFont f = p.font(); f.setPixelSize(9); p.setFont(f);
        p.setPen(QColor(150, 150, 150));
        for (int k = 0; k < 12; ++k) {                    // graduations d'angle, comme le papier polaire
            const double a = k * M_PI / 6.0;
            const QPointF q = c + QPointF((R + 17) * std::cos(a), -(R + 17) * std::sin(a));
            p.drawText(QRectF(q.x() - 18, q.y() - 8, 36, 16), Qt::AlignCenter, QStringLiteral("%1").arg(k * 30));
        }
        // origine de chaque vecteur : le centre, ou l'extremite d'un autre vecteur (construction
        // « bout a bout » des diagrammes du cours : U = UR + UL, V20 = V2 + R.I2 + jX.I2...)
        std::function<QPointF(int, int)> startOf = [&](int idx, int depth) -> QPointF {
            if (idx < 0 || idx >= (int)items.size() || depth > 6) return c;
            const Phasor &ph = items[idx];
            if (ph.from < 0 || ph.from == idx) return c;
            const Phasor &pr = items[ph.from];
            if (!pr.active || pr.current != ph.current) return c;
            const double k = pr.current ? ki : ku;
            const double ang = std::arg(pr.v) - refAng, len = std::abs(pr.v) * k;
            return startOf(ph.from, depth + 1) + QPointF(len * std::cos(ang), -len * std::sin(ang));
        };
        // agrandit l'echelle si une construction bout a bout sort du cadre
        for (int pass = 0; pass < 2; ++pass) {
            double over = 1.0;
            for (size_t n = 0; n < items.size(); ++n) {
                const Phasor &ph = items[n];
                if (!ph.active || ph.from < 0) continue;
                const double k = ph.current ? ki : ku;
                const double ang = std::arg(ph.v) - refAng, len = std::abs(ph.v) * k;
                const QPointF e = startOf(int(n), 0) + QPointF(len * std::cos(ang), -len * std::sin(ang));
                over = std::max(over, QLineF(c, e).length() / R);
            }
            if (over <= 1.0001) break;
            ku /= over; ki /= over;
        }
        // construction de la somme (ex. IN = I1 + I2 + I3) : les termes recopies bout a bout, en pointilles
        for (const Phasor &ph : items) {
            if (!ph.active || ph.sumOf.size() < 2) continue;
            const double k = ph.current ? ki : ku;
            QPointF q = c;
            for (size_t n = 0; n < ph.sumOf.size(); ++n) {
                const Phasor &t = items[ph.sumOf[n]];
                const double ang = std::arg(t.v) - refAng, len = std::abs(t.v) * k;
                const QPointF e = q + QPointF(len * std::cos(ang), -len * std::sin(ang));
                if (n > 0) {
                    p.setPen(QPen(t.col.lighter(130), 1.4, Qt::DashLine));
                    p.drawLine(q, e);
                }
                q = e;
            }
        }
        for (const Phasor &ph : items) {
            if (!ph.active || std::abs(ph.v) < 1e-12) continue;
            const double k = ph.current ? ki : ku;
            if (k <= 0) continue;
            const double ang = std::arg(ph.v) - refAng, len = std::abs(ph.v) * k;
            const QPointF c0 = startOf(int(&ph - items.data()), 0);
            const QPointF end = c0 + QPointF(len * std::cos(ang), -len * std::sin(ang));
            p.setPen(QPen(ph.col, ph.current ? 2.0 : 2.6, ph.current ? Qt::DashLine : Qt::SolidLine));
            p.drawLine(c0, end);
            const double a2 = std::atan2(end.y() - c.y(), end.x() - c.x()), al = 10.0;
            p.setBrush(ph.col); p.setPen(Qt::NoPen);
            p.drawPolygon(QPolygonF({end,
                                     end - QPointF(al * std::cos(a2 - 0.4), al * std::sin(a2 - 0.4)),
                                     end - QPointF(al * std::cos(a2 + 0.4), al * std::sin(a2 + 0.4))}));
            // seul le nom est pose sur la fleche (les valeurs sont dans la legende) : un libelle long
            // deborderait du cadre des que le vecteur pointe vers un bord.
            p.setPen(ph.col);
            QFont fb = p.font(); fb.setBold(true); fb.setPixelSize(11); p.setFont(fb);
            // decalage alterne : deux vecteurs colineaires (ex. V et I sur charge resistive) auraient
            // sinon leurs etiquettes exactement au meme endroit.
            const double lr = len + 14 + 13.0 * (&ph - items.data()) / std::max<size_t>(1, items.size()) * 2.0;
            const QPointF lq = (ph.from >= 0 ? c0 + QPointF((len / 2 + 4) * std::cos(ang), -(len / 2 + 4) * std::sin(ang))
                                                      + QPointF(-14 * std::sin(ang), -14 * std::cos(ang))
                                              : c + QPointF(lr * std::cos(ang), -lr * std::sin(ang)));
            p.drawText(QRectF(lq.x() - 24, lq.y() - 8, 48, 16), Qt::AlignCenter, ph.label);
            p.setFont(f);
        }
        // loupe : les chutes de tension (Kapp) ne font que quelques % de V2 ; on agrandit la zone ou elles
        // se raccordent, comme le dessin agrandi du cours.
        {
            std::vector<std::pair<QPointF, QPointF>> segs;      // segments des tensions (debut, fin)
            std::vector<QColor> cols;
            std::vector<QString> labs;
            QRectF box;
            bool small = false;
            for (size_t n = 0; n < items.size(); ++n) {
                const Phasor &ph = items[n];
                if (!ph.active || ph.current || std::abs(ph.v) < 1e-12 || ku <= 0) continue;
                const double ang = std::arg(ph.v) - refAng, len = std::abs(ph.v) * ku;
                const QPointF a = startOf(int(n), 0), e = a + QPointF(len * std::cos(ang), -len * std::sin(ang));
                segs.push_back({a, e}); cols.push_back(ph.col); labs.push_back(ph.label);
                if (ph.from >= 0) {
                    if (len < 0.1 * R) small = true;
                    box = box.isNull() ? QRectF(a, e).normalized() : box.united(QRectF(a, e).normalized());
                }
            }
            if (small && !box.isNull()) {
                const double side = std::max({box.width(), box.height(), 2.0}) * 1.5;
                const QPointF bc = box.center();
                const QRectF inset(width() - 250, height() - 290, 236, 236);
                const double k = inset.width() / side;
                auto T = [&](QPointF q) { return inset.center() + (q - bc) * k; };
                p.save();
                p.setPen(QPen(QColor(120, 120, 120), 1));
                p.setBrush(QColor(252, 252, 248));
                p.drawRect(inset);
                p.setClipRect(inset.adjusted(1, 1, -1, -1));
                for (size_t n = 0; n < segs.size(); ++n) {
                    const QPointF a = T(segs[n].first), e = T(segs[n].second);
                    p.setPen(QPen(cols[n], 2.2));
                    p.drawLine(a, e);
                    const double a2 = std::atan2(e.y() - a.y(), e.x() - a.x());
                    p.setBrush(cols[n]); p.setPen(Qt::NoPen);
                    p.drawPolygon(QPolygonF({e, e - QPointF(9 * std::cos(a2 - 0.4), 9 * std::sin(a2 - 0.4)),
                                             e - QPointF(9 * std::cos(a2 + 0.4), 9 * std::sin(a2 + 0.4))}));
                    QFont fb = p.font(); fb.setBold(true); fb.setPixelSize(10); p.setFont(fb);
                    p.setPen(cols[n]);
                    const QPointF m = (a + e) / 2 + QPointF(-12 * std::sin(a2), 12 * std::cos(a2)) * -1;
                    if (inset.contains(m)) p.drawText(QRectF(m.x() - 30, m.y() - 8, 60, 16), Qt::AlignCenter, labs[n]);
                }
                p.setClipping(false);
                p.setPen(QColor(90, 90, 90));
                QFont fl2 = p.font(); fl2.setPixelSize(10); fl2.setBold(false); p.setFont(fl2);
                p.drawText(QRectF(inset.left(), inset.top() - 15, inset.width(), 14), Qt::AlignLeft,
                           QCoreApplication::translate("Bench", "Loupe x %1 (chutes de tension)").arg(fmt(k, 0)));
                p.restore();
            }
        }
        // legende : valeurs efficaces et phases, + les deux echelles
        QFont fl = p.font(); fl.setPixelSize(10); p.setFont(fl);
        double y = 8;
        for (const Phasor &ph : items) {
            if (!ph.active) continue;
            p.setPen(ph.col);
            if (std::abs(ph.v) < 1e-6) {
                p.drawText(QRectF(8, y, 420, 14), Qt::AlignLeft,
                           ph.sumOf.empty() ? QCoreApplication::translate("Bench", "%1 = 0 (point non alimente ou mal choisi)").arg(ph.label)
                                            : QCoreApplication::translate("Bench", "%1 = 0 : la somme est nulle (systeme equilibre)").arg(ph.label));
                y += 14;
                continue;
            }
            double d = qRadiansToDegrees(std::arg(ph.v) - refAng);
            while (d > 180.0) d -= 360.0;
            while (d <= -180.0) d += 360.0;
            QString extra;
            // courant : dephasage et facteur de puissance par rapport a la tension de meme numero (I1 / V1)
            if (ph.current && !ph.label.isEmpty() && ph.label.back().isDigit()) {
                for (const Phasor &vv : items)
                    if (vv.active && !vv.current && !vv.label.isEmpty() && vv.label.back() == ph.label.back() && std::abs(vv.v) > 1e-9) {
                        double phi = qRadiansToDegrees(std::arg(vv.v) - std::arg(ph.v));
                        while (phi > 180.0) phi -= 360.0;
                        while (phi <= -180.0) phi += 360.0;
                        extra = QCoreApplication::translate("Bench", "   phi(%1/%2) = %3 deg   Fp = %4").arg(vv.label, ph.label, fmt(phi, 0), fmt(std::cos(qDegreesToRadians(phi)), 2));
                        break;
                    }
            }
            p.drawText(QRectF(8, y, width() - 16, 14), Qt::AlignLeft,
                       QCoreApplication::translate("Bench", "%1 = %2 %3  a  %4 deg%5").arg(ph.label, fmt(std::abs(ph.v), ph.current ? 3 : 1),
                                                                   ph.current ? QStringLiteral("A") : QStringLiteral("V"), fmt(d, 1), extra));
            y += 14;
        }
        p.setPen(QColor(110, 110, 110));
        QString sc;
        if (ku > 0) sc += QCoreApplication::translate("Bench", "echelle tensions : rayon = %1 V").arg(fmt(umax, 1));
        if (ki > 0) sc += (sc.isEmpty() ? QString() : QStringLiteral("      ")) + QCoreApplication::translate("Bench", "echelle courants : rayon = %1 A").arg(fmt(ki > 0 ? R / ki : 0, 3));
        if (!refName.isEmpty()) sc += QCoreApplication::translate("Bench", "      origine des phases : %1").arg(refName);
        p.drawText(QRectF(8, height() - 18, width() - 16, 14), Qt::AlignLeft, sc);
    }
};

class FresnelDialog : public QDialog {
public:
    FresnelDialog(BenchWindow *bench, QWidget *parent) : QDialog(parent), m_bench(bench) {
        setWindowTitle(QCoreApplication::translate("Bench", "Diagramme de Fresnel"));
        resize(1180, 680);
        auto *root = new QHBoxLayout(this);
        m_plot = new FresnelPlot;
        m_plot->setMinimumWidth(560);
        root->addWidget(m_plot, 1);
        auto *side = new QVBoxLayout;
        root->addLayout(side);
        auto *info = new QLabel(QCoreApplication::translate("Bench", "<b>Points mesures</b><br>Tension = difference de potentiel entre les 2 douilles choisies "
            "(laisser &laquo; neutre / masse &raquo; pour une tension simple).<br>Courant = courant "
            "entrant dans la 1ere douille choisie, depuis son fil.<br>"
            "<i>Le pupitre a plusieurs sorties de meme nom (fixe, variable, continue...) : elles sont "
            "numerotees (1), (2)... Si un vecteur reste a zero, essayez l'autre numero.</i>"));
        info->setWordWrap(true);
        side->addWidget(info);
        auto *grid = new QGridLayout;
        side->addLayout(grid);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>actif</b>")), 0, 0);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>nom</b>")), 0, 1);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>grandeur</b>")), 0, 2);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>point +</b>")), 0, 3);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>point -</b>")), 0, 4);
        grid->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>depart</b>")), 0, 5);
        for (int r = 0; r < kRows; ++r) {
            Row row;
            row.active = new QCheckBox; row.active->setChecked(false);
            row.label = new QLineEdit(QStringLiteral("V%1").arg(r + 1)); row.label->setMaximumWidth(50);
            row.type = new QComboBox;
            row.type->addItems({QCoreApplication::translate("Bench", "Tension"), QCoreApplication::translate("Bench", "Courant"), QCoreApplication::translate("Bench", "Somme des courants"),
                                QCoreApplication::translate("Bench", "Rs.I2 (Kapp)"), QCoreApplication::translate("Bench", "jXs.I2 (Kapp)"), QCoreApplication::translate("Bench", "E20 = V2 + Rs.I2 + jXs.I2")});
            row.type->setToolTip(QCoreApplication::translate("Bench", "Somme des courants : somme vectorielle des courants actifs (ex. IN = I1 + I2 + I3), "
                                                "construite bout a bout comme dans le cours."));
            row.pt1 = new QComboBox; row.pt1->setMinimumWidth(190); row.pt1->setMaxVisibleItems(25);
            row.pt2 = new QComboBox; row.pt2->setMinimumWidth(190); row.pt2->setMaxVisibleItems(25);
            row.from = new QComboBox;
            row.from->addItem(QStringLiteral("origine"));
            for (int k = 0; k < kRows; ++k) row.from->addItem(QCoreApplication::translate("Bench", "bout de la ligne %1").arg(k + 1));
            row.from->setToolTip(QCoreApplication::translate("Bench", "Construction bout a bout : le vecteur part de l'extremite d'un autre "
                                                "(ex. U = UR + UL, ou V20 = V2 + R.I2 + jX.I2)."));
            grid->addWidget(row.from, r + 1, 5);
            connect(row.from, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
            const int gr = r + 1;
            grid->addWidget(row.active, gr, 0);
            grid->addWidget(row.label, gr, 1);
            grid->addWidget(row.type, gr, 2);
            grid->addWidget(row.pt1, gr, 3);
            grid->addWidget(row.pt2, gr, 4);
            connect(row.active, &QCheckBox::toggled, this, [this] { refresh(); });
            connect(row.label, &QLineEdit::textChanged, this, [this] { refresh(); });
            connect(row.type, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
            connect(row.pt1, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
            connect(row.pt2, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
            m_rows.push_back(row);
        }
        auto *pre = new QHBoxLayout;
        auto *bTri = new QPushButton(QCoreApplication::translate("Bench", "Systeme triphase : V1 V2 V3, I1 I2 I3, IN"));
        auto *bMono = new QPushButton(QCoreApplication::translate("Bench", "Monophase : V, I"));
        bTri->setToolTip(QCoreApplication::translate("Bench", "Remplit automatiquement les lignes a partir des sorties PH1 PH2 PH3 / N cablees du pupitre "
                                        "et des courants dans les fils qui en partent (comme le diagramme du TP charges triphasees)."));
        auto *bKapp = new QPushButton(QCoreApplication::translate("Bench", "Transformateur (Kapp)"));
        bKapp->setToolTip(QCoreApplication::translate("Bench", "Diagramme de Kapp du transformateur monophase en charge, V2 en reference : "
                                         "V2, I2, Rs.I2 et jXs.I2 bout a bout, E20 (modele ramene au secondaire)."));
        pre->addWidget(bTri); pre->addWidget(bMono); pre->addWidget(bKapp); pre->addStretch(1);
        connect(bKapp, &QPushButton::clicked, this, [this] { presetKapp(); });
        side->addLayout(pre);
        connect(bTri, &QPushButton::clicked, this, [this] { preset(3); });
        connect(bMono, &QPushButton::clicked, this, [this] { preset(1); });
        auto *refLine = new QHBoxLayout;
        refLine->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>Origine des phases</b>")));
        m_ref = new QComboBox; m_ref->setMinimumWidth(180);
        m_ref->addItem(QCoreApplication::translate("Bench", "(aucune : phases absolues)"));
        connect(m_ref, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        refLine->addWidget(m_ref);
        refLine->addStretch(1);
        side->addLayout(refLine);
        side->addStretch(1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::close);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::close);
        side->addWidget(bb);
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this] { refresh(); });
        m_timer->start(500);
        rebuildPoints(true);
        if (!preset(3, true)) preset(1, true);           // premier affichage : systeme deja cable sur le pupitre
        refresh();
    }
private:
    static constexpr int kRows = 8;
    struct Row { QCheckBox *active; QLineEdit *label; QComboBox *type, *pt1, *pt2, *from; };
    int indexOf(BenchSocket *s) const {
        for (size_t i = 0; i < m_sockets.size(); ++i) if (m_sockets[i] == s) return int(i);
        return 0;
    }
    // douille cablee de nom donne sur un module (la plus proche de « near » si plusieurs)
    static BenchSocket *wiredNamed(BenchModule *m, const QString &name, BenchSocket *near) {
        BenchSocket *best = nullptr; double bd = 1e18;
        for (BenchSocket *s : m->sockets) {
            if (s->name != name) continue;
            const double d = near ? std::abs(s->pos().x() - near->pos().x()) + (s->wires.empty() ? 5000 : 0) : (s->wires.empty() ? 1 : 0);
            if (d < bd) { bd = d; best = s; }
        }
        return best;
    }
    void presetKapp() {
        rebuildPoints(false);
        for (BenchModule *m : m_bench->modules()) {
            auto *tf = dynamic_cast<Trafo *>(m);
            if (!tf) continue;
            int r = 0;
            auto set = [&](const QString &lab, int type, BenchSocket *a, BenchSocket *b, int from) {
                Row &row = m_rows[r++];
                QSignalBlocker b1(row.active), b2(row.label), b3(row.type), b4(row.pt1), b5(row.pt2), b6(row.from);
                row.active->setChecked(true);
                row.label->setText(lab);
                row.type->setCurrentIndex(type);
                row.pt1->setCurrentIndex(indexOf(a));
                row.pt2->setCurrentIndex(indexOf(b));
                row.from->setCurrentIndex(from + 1);
            };
            BenchSocket *dst = !tf->s1->wires.empty() ? (tf->s1->wires.front()->a == tf->s1 ? tf->s1->wires.front()->b : tf->s1->wires.front()->a) : nullptr;
            set(QStringLiteral("V2"), 0, tf->s1, tf->s2, -1);
            set(QStringLiteral("I2"), 1, dst ? dst : tf->s1, nullptr, -1);
            set(QStringLiteral("Rs.I2"), 3, tf->s1, nullptr, 0);
            set(QCoreApplication::translate("Bench", "jXs.I2"), 4, tf->s1, nullptr, 2);
            set(QStringLiteral("E20"), 5, tf->s1, nullptr, -1);
            for (; r < kRows; ++r) { QSignalBlocker b(m_rows[r].active); m_rows[r].active->setChecked(false); }
            {
                QSignalBlocker b(m_ref);
                m_ref->clear();
                m_ref->addItem(QCoreApplication::translate("Bench", "(aucune : phases absolues)"));
                for (const Row &row : m_rows) m_ref->addItem(row.label->text());
                m_ref->setCurrentIndex(1);
            }
            refresh();
            return;
        }
        QMessageBox::information(this, QCoreApplication::translate("Bench", "Diagramme de Fresnel"), QCoreApplication::translate("Bench", "Posez un transformateur monophase sur le banc."));
    }
    // preremplissage : n = 3 (triphase) ou 1 (monophase). Faux si rien de cable.
    bool preset(int n, bool quiet = false) {
        rebuildPoints(false);
        for (BenchModule *m : m_bench->modules()) {
            if (m->kind != 0) continue;                       // pupitre seulement
            BenchSocket *ph1 = nullptr;
            for (BenchSocket *s : m->sockets)
                if (s->name == QStringLiteral("PH1") && !s->wires.empty()) {
                    // en triphase il faut aussi PH2 et PH3 cables a cote
                    if (n == 3) {
                        BenchSocket *p2 = wiredNamed(m, QStringLiteral("PH2"), s);
                        if (!p2 || p2->wires.empty() || std::abs(p2->pos().x() - s->pos().x()) > 100) continue;
                    }
                    ph1 = s; break;
                }
            if (!ph1) continue;
            BenchSocket *nN = wiredNamed(m, QStringLiteral("N"), ph1);
            int r = 0;
            auto set = [&](const QString &lab, int type, BenchSocket *a, BenchSocket *b, int from = -1) {
                if (r >= kRows) return;
                Row &row = m_rows[r++];
                QSignalBlocker b1(row.active), b2(row.label), b3(row.type), b4(row.pt1), b5(row.pt2), b6(row.from);
                row.active->setChecked(true);
                row.label->setText(lab);
                row.type->setCurrentIndex(type);
                row.pt1->setCurrentIndex(indexOf(a));
                row.pt2->setCurrentIndex(indexOf(b));
                row.from->setCurrentIndex(from + 1);
            };
            QList<BenchSocket *> ph{ph1};
            if (n == 3) { ph << wiredNamed(m, QStringLiteral("PH2"), ph1) << wiredNamed(m, QStringLiteral("PH3"), ph1); }
            for (int k = 0; k < ph.size(); ++k)
                set(n == 3 ? QStringLiteral("V%1").arg(k + 1) : QStringLiteral("V"), 0, ph[k], nN);
            // courants : courant entrant dans l'appareil au bout du premier fil qui part de chaque sortie
            for (int k = 0; k < ph.size(); ++k) {
                BenchSocket *s = ph[k];
                BenchSocket *dst = (s && !s->wires.empty()) ? (s->wires.front()->a == s ? s->wires.front()->b : s->wires.front()->a) : nullptr;
                set(n == 3 ? QStringLiteral("I%1").arg(k + 1) : QStringLiteral("I"), 1, dst, nullptr);
            }
            if (n == 3) set(QStringLiteral("IN"), 2, nullptr, nullptr);
            for (; r < kRows; ++r) { QSignalBlocker b(m_rows[r].active); m_rows[r].active->setChecked(false); }
            {
                QSignalBlocker b(m_ref);
                m_ref->clear();
                m_ref->addItem(QCoreApplication::translate("Bench", "(aucune : phases absolues)"));
                for (const Row &row : m_rows) m_ref->addItem(row.label->text());
                m_ref->setCurrentIndex(1);                // V1 a l'origine des phases
            }
            refresh();
            return true;
        }
        if (!quiet)
            QMessageBox::information(this, QCoreApplication::translate("Bench", "Diagramme de Fresnel"),
                QCoreApplication::translate("Bench", "Aucune sortie %1 du pupitre n'est cablee.").arg(n == 3 ? QCoreApplication::translate("Bench", "triphasee (PH1, PH2, PH3)") : QStringLiteral("PH1")));
        return false;
    }
    static QColor rowColor(int r) {
        static const QColor c[6] = {QColor(205, 35, 35), QColor(35, 100, 205), QColor(40, 150, 70),
                                     QColor(225, 150, 15), QColor(150, 60, 180), QColor(50, 50, 54)};
        return c[r % 6];
    }
    // reconstruit la liste des douilles disponibles (le banc peut changer pendant que la fenetre est ouverte)
    void rebuildPoints(bool first) {
        QStringList pts; pts << QCoreApplication::translate("Bench", "(neutre / masse)");
        m_sockets.clear(); m_sockets.push_back(nullptr);
        for (BenchModule *m : m_bench->modules()) {
            // un meme appareil (pupitre...) peut porter plusieurs groupes de douilles de meme nom
            // (ex. PH1/PH2/PH3 fixe et variable) : on numerote les doublons pour les distinguer.
            QHash<QString, int> seen;
            for (BenchSocket *s : m->sockets) if (!s->name.isEmpty()) seen[s->name]++;
            QHash<QString, int> rank;
            for (BenchSocket *s : m->sockets) {
                if (s->name.isEmpty()) continue;
                QString label = s->name;
                if (seen[s->name] > 1) label += QStringLiteral(" (%1)").arg(++rank[s->name]);
                QString t = m->title;
                if (m->kind == 0) t = QCoreApplication::translate("Bench", "Pupitre");
                pts << QStringLiteral("%1 : %2").arg(t, label);
                m_sockets.push_back(s);
            }
        }
        for (size_t r = 0; r < m_rows.size(); ++r) {
            for (QComboBox *cb : {m_rows[r].pt1, m_rows[r].pt2}) {
                const QString cur = cb->currentText();
                QSignalBlocker b(cb);
                cb->clear();
                cb->addItems(pts);
                int idx = cur.isEmpty() ? -1 : cb->findText(cur);
                if (idx < 0 && first && cb == m_rows[r].pt1 && (int)r + 1 < pts.size()) idx = (int)r + 1;
                cb->setCurrentIndex(idx >= 0 ? idx : 0);
            }
        }
    }
    BenchSocket *socketAt(int idx) const { return (idx >= 0 && idx < (int)m_sockets.size()) ? m_sockets[idx] : nullptr; }
    void refresh() {
        rebuildPoints(false);
        const BenchSolution &sol = m_bench->solution();
        std::vector<FresnelPlot::Phasor> items;
        for (size_t r = 0; r < m_rows.size(); ++r) {
            Row &row = m_rows[r];
            FresnelPlot::Phasor ph;
            ph.active = row.active->isChecked();
            ph.label = row.label->text();
            ph.col = rowColor((int)r);
            ph.current = (row.type->currentIndex() >= 1);
            ph.from = row.from->currentIndex() - 1;
            if (row.type->currentIndex() == 2) {                 // somme des courants actifs des autres lignes
                ph.v = bcplx(0, 0);
                for (size_t q = 0; q < items.size(); ++q)
                    if (items[q].active && items[q].current && items[q].sumOf.empty()) { ph.v += items[q].v; ph.sumOf.push_back(int(q)); }
                ph.from = -1;
                items.push_back(ph);
                continue;
            }
            BenchSocket *s1 = socketAt(row.pt1->currentIndex());
            BenchSocket *s2 = socketAt(row.pt2->currentIndex());
            if (row.type->currentIndex() >= 3) {                 // diagramme de Kapp : chutes de tension du modele
                ph.current = false;
                Trafo *tf = s1 ? dynamic_cast<Trafo *>(s1->module) : nullptr;
                bcplx I2(0, 0), V2(0, 0);
                for (const FresnelPlot::Phasor &q : items) {
                    if (q.active && q.current && q.sumOf.empty() && std::abs(I2) < 1e-12) I2 = q.v;
                    if (q.active && !q.current && std::abs(V2) < 1e-12 && q.label.startsWith(QStringLiteral("V"))) V2 = q.v;
                }
                double rs = 0, xs = 0;
                if (tf) {
                    const TrafoModel m = tf->model();
                    const double n = m.u2 / m.u1, zb = m.u1 * m.u1 / m.sn;
                    const double xcc = std::sqrt(std::max(0.0, std::pow(m.ucc / 100.0 * zb, 2) - std::pow(m.ur / 100.0 * zb, 2)));
                    rs = m.r1 * n * n + m.r2;
                    xs = xcc * n * n;
                }
                const int t = row.type->currentIndex();
                ph.v = t == 3 ? rs * I2 : t == 4 ? bcplx(0, xs) * I2 : V2 + bcplx(rs, xs) * I2;
                items.push_back(ph);
                continue;
            }
            if (!ph.current) {
                ph.v = (s1 ? sol.at(s1) : bcplx(0, 0)) - (s2 ? sol.at(s2) : bcplx(0, 0));
            } else if (s1 && !s1->wires.empty()) {
                // courant qui arrive dans la douille par ses fils (vrai aussi pour les douilles reliees
                // en interne a l'element, ou le courant de l'element ne passe pas par la douille elle-meme)
                bcplx sum(0, 0);
                bool ok = true;
                for (BenchWire *bw : s1->wires) {
                    bcplx I; double Idc = 0;
                    if (!wireCurrent(sol, bw, I, Idc)) { ok = false; break; }
                    sum += (bw->b == s1) ? I : -I;
                }
                ph.v = ok ? sum : sol.iinAt(s1);
            } else {
                ph.v = s1 ? sol.iinAt(s1) : bcplx(0, 0);
            }
            items.push_back(ph);
        }
        // origine des phases : le TP demande de tracer "avec V2 comme reference", c'est-a-dire de poser
        // le vecteur choisi sur l'axe horizontal et de mesurer tous les autres par rapport a lui.
        {
            QSignalBlocker b(m_ref);
            const QString cur = m_ref->currentText();
            m_ref->clear();
            m_ref->addItem(QCoreApplication::translate("Bench", "(aucune : phases absolues)"));
            for (const FresnelPlot::Phasor &ph : items) m_ref->addItem(ph.label);
            const int idx = m_ref->findText(cur);
            m_ref->setCurrentIndex(idx >= 0 ? idx : 0);
        }
        const int ri = m_ref->currentIndex() - 1;
        m_plot->refAng = (ri >= 0 && ri < (int)items.size() && std::abs(items[ri].v) > 1e-12) ? std::arg(items[ri].v) : 0.0;
        m_plot->refName = (ri >= 0 && ri < (int)items.size()) ? items[ri].label : QString();
        m_plot->items = items;
        m_plot->update();
    }
    BenchWindow *m_bench;
    FresnelPlot *m_plot;
    QComboBox *m_ref;
    std::vector<Row> m_rows;
    std::vector<BenchSocket *> m_sockets;
    QTimer *m_timer;
};

} // namespace

// =====================================================================================
//  Courbe caracteristique I(V) du panneau photovoltaique (avec/sans MPPT)
// =====================================================================================
namespace {

class IVCurvePlot : public QWidget {
public:
    struct Pt { double u, i; };
    std::vector<Pt> curve;
    double mppU = 0, mppI = 0, mppP = 0;
    bool haveLive = false; double liveU = 0, liveI = 0; QString liveLabel;
    struct Mark { bool active = false; double u = 0, i = 0; QString label; QColor col; };
    Mark markA, markB;   // points memorises ("sans MPPT" / "avec MPPT")
    QSize sizeHint() const override { return QSize(680, 480); }
    // graduation "ronde" : pas de 1, 2 ou 5 x 10^n
    static double niceStep(double range, int n) {
        const double raw = range / std::max(1, n);
        const double e = std::pow(10.0, std::floor(std::log10(std::max(1e-12, raw))));
        for (double m : {1.0, 2.0, 2.5, 5.0, 10.0}) if (m * e >= raw) return m * e;
        return 10 * e;
    }
    static QString num(double v, double step) {
        const int d = std::max(0, std::min(4, int(std::ceil(-std::log10(std::max(1e-12, step))) + (step < 1 ? 0 : 0))));
        return QString::number(v, 'f', d).replace('.', ',');
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        double umax = 1e-6, imax = 1e-9, pmax = 1e-9;
        for (const Pt &pt : curve) { umax = std::max(umax, pt.u); imax = std::max(imax, pt.i); pmax = std::max(pmax, pt.u * pt.i); }
        const double su = niceStep(umax * 1.05, 10), si = niceStep(imax * 1.1, 8), sp = niceStep(pmax * 1.15, 8);
        umax = su * std::ceil(umax * 1.05 / su); imax = si * std::ceil(imax * 1.1 / si); pmax = sp * std::ceil(pmax * 1.15 / sp);
        const double mL = 64, mB = 46, mT = 26, mR = 64;
        const double W = width() - mL - mR, H = height() - mT - mB;
        if (W < 10 || H < 10) return;
        auto X = [&](double u) { return mL + u / umax * W; };
        auto Y = [&](double i) { return mT + H - i / imax * H; };
        auto YP = [&](double pw) { return mT + H - pw / pmax * H; };
        // quadrillage facon papier millimetre
        p.setPen(QPen(QColor(240, 226, 210), 1));
        for (double u = 0; u <= umax + 1e-9; u += su / 5) p.drawLine(QPointF(X(u), mT), QPointF(X(u), mT + H));
        for (double i = 0; i <= imax + 1e-12; i += si / 5) p.drawLine(QPointF(mL, Y(i)), QPointF(mL + W, Y(i)));
        p.setPen(QPen(QColor(215, 180, 150), 1));
        for (double u = 0; u <= umax + 1e-9; u += su) p.drawLine(QPointF(X(u), mT), QPointF(X(u), mT + H));
        for (double i = 0; i <= imax + 1e-12; i += si) p.drawLine(QPointF(mL, Y(i)), QPointF(mL + W, Y(i)));
        p.setPen(QPen(Qt::black, 1.2));
        p.drawLine(QPointF(mL, mT + H), QPointF(mL + W, mT + H));
        p.drawLine(QPointF(mL, mT), QPointF(mL, mT + H));
        p.drawLine(QPointF(mL + W, mT), QPointF(mL + W, mT + H));
        QFont f = p.font(); f.setPixelSize(10); p.setFont(f);
        const QColor cI(30, 70, 200), cP(190, 30, 40);
        p.setPen(QColor(60, 60, 60));
        for (double u = 0; u <= umax + 1e-9; u += su)
            p.drawText(QRectF(X(u) - 25, mT + H + 4, 50, 14), Qt::AlignCenter, num(u, su));
        p.setPen(cI);
        for (double i = 0; i <= imax + 1e-12; i += si)
            p.drawText(QRectF(2, Y(i) - 7, mL - 8, 14), Qt::AlignRight | Qt::AlignVCenter, num(i, si));
        p.setPen(cP);
        for (double pw = 0; pw <= pmax + 1e-12; pw += sp)
            p.drawText(QRectF(mL + W + 6, YP(pw) - 7, mR - 8, 14), Qt::AlignLeft | Qt::AlignVCenter, num(pw, sp));
        QFont fb = f; fb.setBold(true); fb.setPixelSize(12); p.setFont(fb);
        p.setPen(QColor(30, 30, 30));
        p.drawText(QRectF(mL + W - 120, mT + H + 22, 120, 16), Qt::AlignRight, QStringLiteral("U (V)"));
        p.setPen(cI);
        p.drawText(QRectF(4, 4, 120, 18), Qt::AlignLeft, QStringLiteral("I (A)"));
        p.setPen(cP);
        p.drawText(QRectF(width() - 124, 4, 120, 18), Qt::AlignRight, QStringLiteral("P (W)"));
        p.setFont(f);
        if (curve.size() > 1) {
            QPolygonF pi, pp;
            for (const Pt &pt : curve) {
                if (pt.u < -1e-9) continue;
                pi << QPointF(X(pt.u), Y(pt.i));
                pp << QPointF(X(pt.u), YP(pt.u * pt.i));
            }
            p.setPen(QPen(cI, 2.2));
            p.drawPolyline(pi);
            p.setPen(QPen(cP, 2.2));
            p.drawPolyline(pp);
            p.setFont(fb);
            p.setPen(cI);
            if (!pi.isEmpty()) p.drawText(QPointF(X(umax * 0.08), Y(curve.front().i) - 8), QStringLiteral("I = f(U)"));
            p.setPen(cP);
            p.drawText(QPointF(X(mppU * 0.55) , YP(mppP * 0.55) - 10), QStringLiteral("P = f(U)"));
            p.setFont(f);
        }
        auto labelAt = [&](QPointF pos, const QString &text, double dy) {
            const bool rightSide = pos.x() <= mL + W * 0.55;
            QRectF r = rightSide ? QRectF(pos.x() + 8, pos.y() + dy, 240, 16)
                                  : QRectF(pos.x() - 248, pos.y() + dy, 240, 16);
            p.drawText(r, rightSide ? Qt::AlignLeft : Qt::AlignRight, text);
        };
        // point de puissance maximale (sommet de P = f(U)) et point correspondant sur I = f(U)
        p.setPen(QPen(QColor(90, 90, 90), 1, Qt::DashLine));
        p.drawLine(QPointF(X(mppU), mT + H), QPointF(X(mppU), YP(mppP)));
        p.setBrush(cP); p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(X(mppU), YP(mppP)), 4.5, 4.5);
        p.setBrush(cI);
        p.drawEllipse(QPointF(X(mppU), Y(mppI)), 4, 4);
        p.setPen(QColor(20, 20, 20));
        labelAt(QPointF(X(mppU), YP(mppP)), QCoreApplication::translate("Bench", "Pmax = %1 W  (U = %2 V, I = %3 A)")
                .arg(QString::number(mppP, 'g', 3), QString::number(mppU, 'f', 2), QString::number(mppI, 'g', 3)), -18);
        auto drawMark = [&](const Mark &m) {
            if (!m.active) return;
            p.setPen(QPen(m.col, 1.4, Qt::DotLine));
            p.drawLine(QPointF(X(m.u), mT + H), QPointF(X(m.u), std::min(Y(m.i), YP(m.u * m.i))));
            p.setBrush(m.col); p.setPen(Qt::NoPen);
            p.drawEllipse(QPointF(X(m.u), Y(m.i)), 5, 5);
            p.drawRect(QRectF(X(m.u) - 4, YP(m.u * m.i) - 4, 8, 8));
            p.setPen(m.col);
            QFont fm = p.font(); fm.setBold(true); p.setFont(fm);
            labelAt(QPointF(X(m.u), Y(m.i)), QStringLiteral("%1 : %2 V, %3 A, %4 W").arg(m.label, QString::number(m.u, 'f', 2),
                    QString::number(m.i, 'g', 3), QString::number(m.u * m.i, 'g', 3)), 6);
            p.setFont(f);
        };
        drawMark(markA); drawMark(markB);
        if (haveLive) {
            p.setBrush(QColor(30, 160, 60)); p.setPen(QPen(Qt::white, 1));
            p.drawEllipse(QPointF(X(liveU), Y(liveI)), 6, 6);
            p.drawEllipse(QPointF(X(liveU), YP(liveU * liveI)), 5, 5);
            p.setPen(QColor(30, 160, 60));
            QFont fm = p.font(); fm.setBold(true); p.setFont(fm);
            labelAt(QPointF(X(liveU), Y(liveI)), liveLabel + QStringLiteral(" : %1 W").arg(QString::number(liveU * liveI, 'g', 3)), -30);
            p.setFont(f);
        }
    }
};

class IVCurveDialog : public QDialog {
public:
    IVCurveDialog(BenchWindow *bench, QWidget *parent) : QDialog(parent), m_bench(bench) {
        setWindowTitle(QCoreApplication::translate("Bench", "Caracteristiques I = f(U) et P = f(U) du panneau photovoltaique"));
        resize(1120, 600);
        auto *root = new QHBoxLayout(this);
        m_plot = new IVCurvePlot;
        m_plot->setMinimumWidth(600);
        root->addWidget(m_plot, 1);
        auto *side = new QVBoxLayout;
        root->addLayout(side);
        side->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>Panneau</b>")));
        m_combo = new QComboBox; m_combo->setMinimumWidth(220);
        side->addWidget(m_combo);
        auto *info = new QLabel(QCoreApplication::translate("Bench", "Courbe tracee a partir des parametres actuels du panneau (Voc, Isc, facteur d'idealite, "
            "Rs). Le point vert est le point de fonctionnement reel du panneau tel qu'il est cable sur "
            "le banc en ce moment (avec ou sans module MPPT). Utilisez les boutons ci-dessous pour "
            "figer ce point et comparer les deux cablages sur le meme graphique."));
        info->setWordWrap(true);
        side->addWidget(info);
        m_btnA = new QPushButton(QCoreApplication::translate("Bench", "Memoriser le point actuel (sans MPPT)"));
        m_btnB = new QPushButton(QCoreApplication::translate("Bench", "Memoriser le point actuel (avec MPPT)"));
        auto *btnClear = new QPushButton(QCoreApplication::translate("Bench", "Effacer les points memorises"));
        side->addWidget(m_btnA);
        side->addWidget(m_btnB);
        side->addWidget(btnClear);
        connect(m_btnA, &QPushButton::clicked, this, [this] { captureMark(m_plot->markA, QCoreApplication::translate("Bench", "sans MPPT"), QColor(190, 40, 190)); });
        connect(m_btnB, &QPushButton::clicked, this, [this] { captureMark(m_plot->markB, QCoreApplication::translate("Bench", "avec MPPT"), QColor(230, 140, 20)); });
        connect(btnClear, &QPushButton::clicked, this, [this] { m_plot->markA.active = false; m_plot->markB.active = false; m_plot->update(); });
        connect(m_combo, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        side->addStretch(1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::close);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::close);
        side->addWidget(bb);
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this] { refresh(); });
        m_timer->start(500);
        refresh();
    }
private:
    void captureMark(IVCurvePlot::Mark &m, const QString &label, QColor col) {
        if (!m_plot->haveLive) return;
        m.active = true; m.u = m_plot->liveU; m.i = m_plot->liveI; m.label = label; m.col = col;
        m_plot->update();
    }
    void rebuildCombo() {
        const QString cur = m_combo->currentText();
        m_panels.clear();
        QSignalBlocker b(m_combo);
        m_combo->clear();
        int n = 0;
        for (BenchModule *mod : m_bench->modules())
            if (auto *sp = dynamic_cast<SolarPanel *>(mod)) {
                m_panels.push_back(sp);
                m_combo->addItem(QCoreApplication::translate("Bench", "Panneau #%1").arg(++n));
            }
        if (m_panels.empty()) m_combo->addItem(QCoreApplication::translate("Bench", "(aucun panneau sur le banc)"));
        int idx = cur.isEmpty() ? -1 : m_combo->findText(cur);
        m_combo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    void refresh() {
        rebuildCombo();
        SolarPanel *sp = (m_combo->currentIndex() >= 0 && m_combo->currentIndex() < (int)m_panels.size())
                             ? m_panels[m_combo->currentIndex()] : nullptr;
        if (!sp) { m_plot->curve.clear(); m_plot->haveLive = false; m_plot->update(); return; }
        // Courbe theorique, par inversion analytique de I = Iph - I0.(exp(Vd/Vth)-1) : on balaye le
        // courant (pas la tension), ce qui donne directement Vd = Vth.ln((Iph-I)/I0 + 1), sans aucune
        // iteration -- bien plus simple et robuste que de rejouer le solveur de circuit point par point.
        const double voc = sp->voc(), isc = sp->isc();
        const double rs = sp->rs(), iph = isc * sp->eclaire();
        const double nVt = sp->vth();                     // Ns.n.Vt : tension thermique de la chaine
        const double i0 = isc / std::max(1e-300, std::expm1(voc / nVt));
        auto uOf = [&](double i) {
            const double ratio = std::max(1e-300, (iph - i) / std::max(1e-300, i0) + 1.0);
            return nVt * std::log(ratio) - i * rs;
        };
        std::vector<IVCurvePlot::Pt> curve;
        const int N = 600;
        for (int k = 0; k <= N; ++k) {
            const double i = iph * k / double(N);
            curve.push_back({uOf(i), i});
        }
        // ne garder que le quadrant generateur (U >= 0) : avec Rs, les plus forts courants donnent U < 0
        curve.erase(std::remove_if(curve.begin(), curve.end(), [](const IVCurvePlot::Pt &q) { return q.u < 0; }), curve.end());
        if (!curve.empty() && curve.back().u > 1e-9) {          // point de court-circuit exact (U = 0)
            double lo = 0, hi = iph;
            for (int it = 0; it < 80; ++it) { const double mid = 0.5 * (lo + hi); (uOf(mid) > 0 ? lo : hi) = mid; }
            curve.push_back({0.0, lo});
        }
        int mppIdx = 0; double mppP = -1e18;
        for (size_t k = 0; k < curve.size(); ++k) { double pw = curve[k].u * curve[k].i; if (pw > mppP) { mppP = pw; mppIdx = (int)k; } }
        m_plot->curve = curve;
        if (curve.empty()) { m_plot->update(); return; }
        m_plot->mppU = curve[mppIdx].u; m_plot->mppI = curve[mppIdx].i; m_plot->mppP = mppP;
        // point de fonctionnement reel : lu directement sur le circuit cable (si le panneau est relie a
        // quelque chose). On detecte si ce cablage passe par un module MPPT (meme reseau electrique que
        // l'entree d'un module MPPT present sur le banc) pour etiqueter le point en consequence.
        const BenchSolution &sol = m_bench->solution();
        const double u = sol.dcAt(sp->p) - sol.dcAt(sp->m);
        const double i = -sol.iinDcAt(sp->p);
        bool wired = std::abs(u) > 1e-6 || std::abs(i) > 1e-6;
        bool viaMppt = false;
        for (BenchModule *mod : m_bench->modules())
            if (auto *mp = dynamic_cast<MpptModule *>(mod))
                if (mp->inP->net == sp->p->net && mp->inM->net == sp->m->net) viaMppt = true;
        m_plot->haveLive = wired;
        m_plot->liveU = u; m_plot->liveI = i;
        m_plot->liveLabel = QCoreApplication::translate("Bench", "Point actuel (%1)").arg(viaMppt ? QCoreApplication::translate("Bench", "avec MPPT") : QCoreApplication::translate("Bench", "sans MPPT"));
        m_plot->update();
    }
    BenchWindow *m_bench;
    IVCurvePlot *m_plot;
    QComboBox *m_combo;
    QPushButton *m_btnA, *m_btnB;
    std::vector<SolarPanel *> m_panels;
    QTimer *m_timer;
};

} // namespace

// =====================================================================================
//  Indice horaire : diagramme vectoriel sur cadran d'horloge (comme dans le cours)
// =====================================================================================
namespace {

class ClockPlot : public QWidget {
public:
    // ang : position angulaire en radians, comptee dans le sens trigonometrique par rapport a la verticale
    struct Vec { double ang; double len; QString label; QColor col; double width = 1.8; bool key = false; };
    std::vector<Vec> vecs;
    int index = -1;                       // -1 : pas mesurable
    double shiftDeg = 0, ratio = 0;
    double angUAB = 0, angUab = 0;        // pour l'arc de dephasage et l'horloge
    bool refVA = true;                    // reference verticale : V_A (methode du cours) ou U_AB a 12 h
    QString coupling, relation;
    QSize sizeHint() const override { return QSize(640, 600); }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), Qt::white);
        const double cx = width() / 2.0 - 40, cy = height() / 2.0 - 10;
        const double R = std::max(40.0, std::min(width() - 160.0, height() - 40.0) / 2.0 - 30);
        auto pt = [&](double ang, double len) { return QPointF(cx - len * std::sin(ang), cy - len * std::cos(ang)); };
        // papier polaire du TP : cercles concentriques + rayons tous les 30 deg
        QFont f = p.font(); f.setPixelSize(10); p.setFont(f);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(215, 215, 215), 1));
        for (int k = 1; k <= 8; ++k) p.drawEllipse(QPointF(cx, cy), R * k / 8.0, R * k / 8.0);
        p.setPen(QPen(QColor(200, 200, 200), 1, Qt::DashLine));
        for (int h = 0; h < 12; ++h) p.drawLine(QPointF(cx, cy), pt(-h * M_PI / 6.0, R));
        p.setPen(QPen(QColor(120, 120, 120), 1.2, Qt::SolidLine));
        p.drawLine(pt(0, R), pt(M_PI, R));
        p.drawLine(pt(M_PI / 2, R), pt(-M_PI / 2, R));
        p.setPen(QColor(110, 110, 110));
        for (int h = 0; h < 12; ++h) {
            const QPointF q = pt(-h * M_PI / 6.0, R + 16);
            p.drawText(QRectF(q.x() - 16, q.y() - 8, 32, 16), Qt::AlignCenter, QStringLiteral("%1h").arg(h == 0 ? 12 : h));
        }
        auto arrow = [&](QPointF from, QPointF to, const QColor &col, double w) {
            p.setPen(QPen(col, w, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(from, to);
            const double a = std::atan2(to.y() - from.y(), to.x() - from.x());
            const QPointF h1 = to - QPointF(10 * std::cos(a - 0.35), 10 * std::sin(a - 0.35));
            const QPointF h2 = to - QPointF(10 * std::cos(a + 0.35), 10 * std::sin(a + 0.35));
            p.setBrush(col); p.setPen(Qt::NoPen);
            p.drawPolygon(QPolygonF({to, h1, h2}));
            p.setBrush(Qt::NoBrush);
        };
        // arc du dephasage U_AB -> U_ab (sens horaire = retard du secondaire)
        if (index >= 0) {
            double lag = angUAB - angUab;
            while (lag < 0) lag += 2 * M_PI;
            while (lag >= 2 * M_PI) lag -= 2 * M_PI;
            const double r = R * 0.30;
            p.setPen(QPen(QColor(230, 140, 20), 2));
            const double startDeg = qRadiansToDegrees(angUAB) + 90;   // Qt : 0 deg = 3 h, sens trigo
            p.drawArc(QRectF(cx - r, cy - r, 2 * r, 2 * r), int(startDeg * 16), int(-qRadiansToDegrees(lag) * 16));
            const QPointF lq = pt(angUAB - lag / 2, r + 14);
            QFont fb = f; fb.setBold(true); fb.setPixelSize(11); p.setFont(fb);
            p.setPen(QColor(200, 110, 0));
            p.drawText(QRectF(lq.x() - 40, lq.y() - 8, 80, 16), Qt::AlignCenter, QCoreApplication::translate("Bench", "%1 deg").arg(fmt(qRadiansToDegrees(lag), 0)));
            p.setFont(f);
        }
        for (const Vec &v : vecs) {
            const QPointF q = pt(v.ang, v.len * R);
            arrow(QPointF(cx, cy), q, v.col, v.key ? 2.8 : v.width);
            QFont fb = p.font(); fb.setBold(true); fb.setItalic(true); fb.setPixelSize(v.key ? 12 : 10); p.setFont(fb);
            p.setPen(v.col);
            const QPointF lq = pt(v.ang + 0.09, v.len * R + 2);
            p.drawText(QRectF(lq.x() - 30, lq.y() - 9, 60, 18), Qt::AlignCenter, v.label);
            p.setFont(f);
        }
        // petite horloge : U_AB = grande aiguille sur 12 h, U_ab = petite aiguille sur l'indice
        const double hr = 52;
        const QPointF hc(width() - hr - 22, hr + 30);
        p.setPen(QPen(QColor(60, 60, 60), 2));
        p.setBrush(QColor(252, 250, 240));
        p.drawEllipse(hc, hr, hr);
        QFont fs = f; fs.setPixelSize(9); p.setFont(fs);
        p.setPen(QColor(60, 60, 60));
        for (int h = 0; h < 12; ++h) {
            const double a = -h * M_PI / 6.0;
            const QPointF q(hc.x() - (hr - 10) * std::sin(a), hc.y() - (hr - 10) * std::cos(a));
            p.drawText(QRectF(q.x() - 9, q.y() - 7, 18, 14), Qt::AlignCenter, QString::number(h == 0 ? 12 : h));
        }
        p.setPen(QColor(40, 40, 40));
        p.drawText(QRectF(hc.x() - 70, hc.y() + hr + 4, 140, 14), Qt::AlignCenter, QCoreApplication::translate("Bench", "U AB = minutes, U ab = heures"));
        if (index >= 0) {
            arrow(hc, QPointF(hc.x(), hc.y() - (hr - 16)), QColor(35, 70, 190), 2.4);
            const double a = -index * M_PI / 6.0;
            arrow(hc, QPointF(hc.x() - (hr - 26) * std::sin(a), hc.y() - (hr - 26) * std::cos(a)), QColor(20, 140, 60), 3.5);
        }
        p.setBrush(QColor(40, 40, 40)); p.setPen(Qt::NoPen);
        p.drawEllipse(hc, 3, 3);
        // encadre du resultat (comme la case « Indice horaire » du TP)
        const QRectF box(10, height() - 62, 250, 52);
        p.setPen(QPen(QColor(60, 60, 60), 1.2));
        p.setBrush(QColor(248, 248, 244));
        p.drawRect(box);
        QFont fb = p.font(); fb.setPixelSize(11); p.setFont(fb);
        p.setPen(QColor(40, 40, 40));
        p.drawText(QRectF(box.left(), box.top() + 3, box.width(), 15), Qt::AlignCenter, QCoreApplication::translate("Bench", "Indice horaire"));
        fb.setPixelSize(19); fb.setBold(true); p.setFont(fb);
        p.drawText(QRectF(box.left(), box.top() + 18, box.width(), 28), Qt::AlignCenter,
                   index >= 0 ? (coupling.isEmpty() ? QStringLiteral("%1 h").arg(index) : QStringLiteral("%1 h   (%2%3)").arg(index).arg(coupling).arg(index))
                              : QCoreApplication::translate("Bench", "non mesurable"));
        if (!relation.isEmpty()) {
            QFont fr = f; fr.setPixelSize(11); fr.setBold(true); p.setFont(fr);
            p.setPen(QColor(20, 120, 50));
            p.drawText(QRectF(10, 8, width() - 160, 18), Qt::AlignLeft | Qt::AlignVCenter, relation);
        }
    }
};

class ClockDialog : public QDialog {
public:
    ClockDialog(BenchWindow *bench, QWidget *parent) : QDialog(parent), m_bench(bench) {
        setWindowTitle(QCoreApplication::translate("Bench", "Indice horaire du transformateur triphase"));
        resize(1060, 620);
        auto *root = new QHBoxLayout(this);
        m_plot = new ClockPlot;
        m_plot->setMinimumWidth(560);
        root->addWidget(m_plot, 1);
        auto *side = new QVBoxLayout;
        root->addLayout(side);
        side->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>Transformateur</b>")));
        m_combo = new QComboBox; m_combo->setMinimumWidth(250);
        side->addWidget(m_combo);
        m_ref = new QComboBox;
        m_ref->addItem(QCoreApplication::translate("Bench", "Reference verticale : V A (methode du cours)"));
        m_ref->addItem(QCoreApplication::translate("Bench", "Reference a 12 h : U AB (lecture directe)"));
        side->addWidget(m_ref);
        connect(m_ref, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        // bornes de ligne : automatique (fil vers l'exterieur) ou imposees, comme les sorties a', b', c' du schema
        auto *lg = new QGridLayout;
        lg->addWidget(new QLabel(QCoreApplication::translate("Bench", "<b>Bornes de ligne</b>")), 0, 0, 1, 4);
        const char *cols[2][3] = {{"A", "B", "C"}, {"a", "b", "c"}};
        for (int sd = 0; sd < 2; ++sd) {
            lg->addWidget(new QLabel(sd == 0 ? QStringLiteral("primaire") : QStringLiteral("secondaire")), sd + 1, 0);
            for (int k = 0; k < 3; ++k) {
                auto *cb = new QComboBox;
                cb->addItem(QCoreApplication::translate("Bench", "%1 : auto").arg(cols[sd][k]));
                for (int t = 0; t < 4; ++t)
                    cb->addItem(QStringLiteral("%1%2").arg(cols[sd][k]).arg(sd == 0 ? t : t + 1));
                lg->addWidget(cb, sd + 1, k + 1);
                m_sel[sd][k] = cb;
                connect(cb, &QComboBox::currentIndexChanged, this, [this, sd, k](int i) {
                    if (m_syncing) return;
                    TrafoTri *tr = currentTrafo();
                    if (!tr) return;
                    tr->lineSel[sd][k] = i - 1;
                    m_bench->recompute();
                    refresh();
                });
            }
        }
        side->addLayout(lg);
        m_cbU = new QCheckBox(QCoreApplication::translate("Bench", "Tensions composees (U)")); m_cbU->setChecked(true);
        m_cbV = new QCheckBox(QCoreApplication::translate("Bench", "Tensions simples (V)")); m_cbV->setChecked(true);
        side->addWidget(m_cbU);
        side->addWidget(m_cbV);
        m_info = new QLabel; m_info->setWordWrap(true); m_info->setTextFormat(Qt::RichText);
        side->addWidget(m_info);
        auto *help = new QLabel(QCoreApplication::translate("Bench", "Methode du cours : on place <b>V A, V B, V C</b> (V A verticale), on repere sur le cablage "
            "quelle tension secondaire est en phase avec quelle tension primaire (meme colonne), puis on "
            "trace <b>U AB</b> et <b>U ab</b>. L'indice horaire est le retard de U ab sur U AB, "
            "en heures de 30 deg (U AB = grande aiguille sur 12 h, U ab = petite aiguille).<br><br>"
            "<b>Bornes de ligne</b> : en triangle chaque sommet porte deux prises (ex. a1 et c4). La borne a' "
            "est celle d'ou part le fil vers la charge ou l'appareil de mesure ; si rien n'est encore branche, "
            "choisissez-la ci-dessus comme sur votre schema de cablage (sinon : debut d'enroulement).<br><br>"
            "Le diagramme est deduit du <b>cablage reel</b> du banc : changez les fils entre les prises "
            "(etoile, triangle, zigzag, sens des enroulements) et l'indice suit, comme avec un "
            "dephasemetre sur le vrai transformateur.<br><br>"
            "Primaire en bleu, secondaire en vert. Les deux systemes sont dessines a des echelles "
            "differentes pour rester lisibles : seules les <i>directions</i> donnent l'indice."));
        help->setWordWrap(true);
        side->addWidget(help);
        side->addStretch(1);
        auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::close);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::close);
        side->addWidget(bb);
        connect(m_combo, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
        connect(m_cbU, &QCheckBox::toggled, this, [this] { refresh(); });
        connect(m_cbV, &QCheckBox::toggled, this, [this] { refresh(); });
        m_timer = new QTimer(this);
        connect(m_timer, &QTimer::timeout, this, [this] { refresh(); });
        m_timer->start(500);
        refresh();
    }
private:
    // Reperage automatique des bornes de ligne d'un cote : pour chaque colonne, la prise reellement
    // cablee la plus "exterieure" (la plus eloignee du centre du systeme). En etoile ce sont les
    // extremites, en triangle les sommets, en zigzag les sorties -- exactement les bornes sur
    // lesquelles on mesurerait les tensions a l'oscilloscope.
    struct Side { bool ok = false; BenchSocket *line[3] = {nullptr, nullptr, nullptr}; bcplx v[3]; bcplx centre; };
    static Side detect(BenchSocket *taps[3][4], const BenchSolution &sol, const int sel[3]) {
        Side s;
        // les trois colonnes doivent etre reliees entre elles (point etoile, sommets du triangle...)
        int grp[3] = {0, 1, 2};
        for (int k = 0; k < 3; ++k) for (int l = k + 1; l < 3; ++l)
            for (int t = 0; t < 4; ++t) for (int u = 0; u < 4; ++u)
                if (taps[k][t]->net >= 0 && taps[k][t]->net == taps[l][u]->net) {
                    const int a = grp[k], b = grp[l];
                    if (a != b) for (int m = 0; m < 3; ++m) if (grp[m] == b) grp[m] = a;
                }
        if (grp[0] != grp[1] || grp[1] != grp[2]) return s;
        if (!triLineTerminals(taps, sol, s.line, s.v, sel)) return s;
        s.centre = (s.v[0] + s.v[1] + s.v[2]) / 3.0;
        s.ok = true;
        return s;
    }
    void rebuildCombo() {
        const QString cur = m_combo->currentText();
        m_trafos.clear();
        QSignalBlocker b(m_combo);
        m_combo->clear();
        int n = 0;
        for (BenchModule *mod : m_bench->modules())
            if (auto *tr = dynamic_cast<TrafoTri *>(mod)) {
                m_trafos.push_back(tr);
                m_combo->addItem(QCoreApplication::translate("Bench", "Transformateur triphase #%1").arg(++n));
            }
        if (m_trafos.empty()) m_combo->addItem(QCoreApplication::translate("Bench", "(aucun transformateur triphase sur le banc)"));
        const int idx = cur.isEmpty() ? -1 : m_combo->findText(cur);
        m_combo->setCurrentIndex(idx >= 0 ? idx : 0);
    }
    void refresh() {
        rebuildCombo();
        TrafoTri *tr = (m_combo->currentIndex() >= 0 && m_combo->currentIndex() < (int)m_trafos.size())
                           ? m_trafos[m_combo->currentIndex()] : nullptr;
        m_plot->vecs.clear();
        m_plot->index = -1;
        if (!tr) { m_info->setText(QCoreApplication::translate("Bench", "Posez un transformateur triphase sur le banc.")); m_plot->update(); return; }
        const BenchSolution &sol = m_bench->solution();
        syncSel(tr);
        const Side sp = detect(tr->nP, sol, tr->lineSel[0]), ss = detect(tr->nS, sol, tr->lineSel[1]);
        if (!sp.ok || !ss.ok) { m_info->setText(QCoreApplication::translate("Bench", "Cablage incomplet.")); m_plot->update(); return; }
        const bcplx Uab_p = sp.v[0] - sp.v[1], Ubc_p = sp.v[1] - sp.v[2], Uca_p = sp.v[2] - sp.v[0];
        const bcplx Uab_s = ss.v[0] - ss.v[1], Ubc_s = ss.v[1] - ss.v[2], Uca_s = ss.v[2] - ss.v[0];
        if (std::abs(Uab_p) < 1.0) {
            m_info->setText(QCoreApplication::translate("Bench", "<b>Primaire non alimente.</b><br>Reliez le pupitre aux prises "
                                           "du primaire pour relever l'indice horaire."));
            m_plot->update(); return;
        }
        const bcplx VA = sp.v[0] - sp.centre, VB = sp.v[1] - sp.centre, VC = sp.v[2] - sp.centre;
        const bcplx Va = ss.v[0] - ss.centre, Vb = ss.v[1] - ss.centre, Vc = ss.v[2] - ss.centre;
        m_plot->refVA = m_ref->currentIndex() == 0;
        const double ref = m_plot->refVA ? std::arg(VA) : std::arg(Uab_p);     // vecteur place a la verticale
        double adv = qRadiansToDegrees(std::arg(Uab_s) - std::arg(Uab_p));    // avance du secondaire (deg)
        while (adv > 180.0) adv -= 360.0;
        while (adv <= -180.0) adv += 360.0;
        double lag = -adv; if (lag < 0) lag += 360.0;              // l'indice compte le retard
        const bool meas = std::abs(Uab_s) > 0.2;
        m_plot->index = meas ? int(std::lround(lag / 30.0)) % 12 : -1;
        m_plot->shiftDeg = adv;
        m_plot->ratio = std::abs(Uab_s) / std::abs(Uab_p);
        m_plot->angUAB = std::arg(Uab_p) - ref;
        m_plot->angUab = std::arg(Uab_s) - ref;
        // couplage deduit du cablage : etoile si un meme reseau relie une prise de chaque colonne
        // (point neutre) en dehors des bornes de ligne, triangle sinon
        auto isStar = [](BenchSocket *taps[3][4], const Side &sd) {
            for (int t = 0; t < 4; ++t) {
                const int n = taps[0][t]->net;
                if (n < 0 || n == sd.line[0]->net || n == sd.line[1]->net || n == sd.line[2]->net) continue;
                bool all = true;
                for (int k = 1; k < 3; ++k) {
                    bool found = false;
                    for (int u = 0; u < 4; ++u) if (taps[k][u]->net == n) found = true;
                    all = all && found;
                }
                if (all) return true;
            }
            return false;
        };
        m_plot->coupling = meas ? QString(isStar(tr->nP, sp) ? "Y" : "D") + QString(isStar(tr->nS, ss) ? "y" : "d") : QString();
        // relation de phase « comme dans le cours » : quelle tension secondaire est en phase avec V A ?
        m_plot->relation.clear();
        if (meas) {
            const std::pair<bcplx, QString> sec[] = {{Uab_s, "U ab"}, {Ubc_s, "U bc"}, {Uca_s, "U ca"}, {-Uab_s, "U ba"}, {-Ubc_s, "U cb"}, {-Uca_s, "U ac"},
                                                    {Va, "V a"}, {Vb, "V b"}, {Vc, "V c"}};
            for (const auto &x : sec) {
                double d = std::abs(qRadiansToDegrees(std::arg(x.first) - std::arg(VA)));
                while (d > 180) d = std::abs(d - 360);
                if (std::abs(x.first) > 0.2 && d < 8) { m_plot->relation = QCoreApplication::translate("Bench", "V A est en phase avec %1").arg(x.second); break; }
            }
        }
        // echelles independantes : le primaire occupe le grand cercle, le secondaire un cercle interieur
        const double kp = 0.95 / std::max({std::abs(Uab_p), std::abs(Ubc_p), std::abs(Uca_p)});
        const double ks = meas ? 0.70 / std::max({std::abs(Uab_s), std::abs(Ubc_s), std::abs(Uca_s)}) : 0.0;
        const QColor bluU(25, 60, 185), bluV(90, 130, 225), grnU(15, 135, 55), grnV(90, 185, 110);
        auto add = [&](const bcplx &z, double k, const QString &lab, const QColor &col, bool key = false) {
            if (k <= 0 || std::abs(z) < 1e-9) return;
            ClockPlot::Vec v;
            v.ang = std::arg(z) - ref; v.len = std::abs(z) * k; v.label = lab; v.col = col; v.key = key;
            m_plot->vecs.push_back(v);
        };
        if (m_cbV->isChecked()) {
            add(VA, kp, QStringLiteral("V A"), bluV); add(VB, kp, QStringLiteral("V B"), bluV); add(VC, kp, QStringLiteral("V C"), bluV);
            add(Va, ks, QStringLiteral("V a"), grnV); add(Vb, ks, QStringLiteral("V b"), grnV); add(Vc, ks, QStringLiteral("V c"), grnV);
        }
        if (m_cbU->isChecked()) {
            add(Uab_p, kp, QStringLiteral("U AB"), bluU, true); add(Ubc_p, kp, QStringLiteral("U BC"), bluU); add(Uca_p, kp, QStringLiteral("U CA"), bluU);
            add(Uab_s, ks, QStringLiteral("U ab"), grnU, true); add(Ubc_s, ks, QStringLiteral("U bc"), grnU); add(Uca_s, ks, QStringLiteral("U ca"), grnU);
        }
        m_info->setText(QCoreApplication::translate("Bench", "<table cellspacing='0' cellpadding='3'>"
            "<tr><td>Bornes primaire</td><td><b>%1 / %2 / %3</b></td></tr>"
            "<tr><td>Bornes secondaire</td><td><b>%4 / %5 / %6</b></td></tr>"
            "<tr><td>U(AB) primaire</td><td><b>%7 V</b></td></tr>"
            "<tr><td>U(ab) secondaire</td><td><b>%8 V</b></td></tr>"
            "<tr><td>Dephasage</td><td><b>%9 deg</b></td></tr>"
            "<tr><td>Rapport m = U20/U1</td><td><b>%10</b></td></tr></table>")
            .arg(sp.line[0]->name, sp.line[1]->name, sp.line[2]->name,
                 ss.line[0]->name, ss.line[1]->name, ss.line[2]->name,
                 fmt(std::abs(Uab_p), 1), fmt(std::abs(Uab_s), 1), fmt(adv, 0), fmt(m_plot->ratio, 3)));
        m_plot->update();
    }
    BenchWindow *m_bench;
    ClockPlot *m_plot;
    QComboBox *m_combo;
    QCheckBox *m_cbU, *m_cbV;
    QComboBox *m_ref = nullptr;
    QComboBox *m_sel[2][3] = {};
    bool m_syncing = false;
    TrafoTri *currentTrafo() const {
        return (m_combo->currentIndex() >= 0 && m_combo->currentIndex() < (int)m_trafos.size()) ? m_trafos[m_combo->currentIndex()] : nullptr;
    }
    void syncSel(TrafoTri *tr) {
        m_syncing = true;
        for (int sd = 0; sd < 2; ++sd) for (int k = 0; k < 3; ++k)
            if (m_sel[sd][k]) m_sel[sd][k]->setCurrentIndex(tr->lineSel[sd][k] + 1);
        m_syncing = false;
    }
    QLabel *m_info;
    std::vector<TrafoTri *> m_trafos;
    QTimer *m_timer;
};

} // namespace

BenchWindow::BenchWindow(QWidget *parent) : QMainWindow(parent)
{
    setWindowTitle(QCoreApplication::translate("Bench", "Voltix - Banc virtuel d'electrotechnique"));
    resize(1280, 760);
    setAttribute(Qt::WA_DeleteOnClose);

    m_scene = new BenchScene;
    m_scene->setSceneRect(-40, -40, kTableW + 80, kTableH + 80);
    m_scene->setBackgroundBrush(QColor(60, 62, 66));
    drawTable();
    m_view = new BenchView(m_scene);
    m_view->setRenderHint(QPainter::Antialiasing);
    m_view->setDragMode(QGraphicsView::RubberBandDrag);
    setCentralWidget(m_view);

    m_label = new QLabel;
    statusBar()->addWidget(m_label, 1);

    auto *tb = addToolBar(QCoreApplication::translate("Bench", "Banc"));
    tb->setMovable(false);
    tb->addWidget(new QLabel(QCoreApplication::translate("Bench", "  Couleur du fil : ")));
    m_wireColor = new QComboBox;
    const std::pair<const char *, QColor> cols[] = {
        {QT_TRANSLATE_NOOP("Bench", "Rouge"), QColor(205, 35, 35)}, {QT_TRANSLATE_NOOP("Bench", "Noir"), QColor(35, 35, 38)}, {QT_TRANSLATE_NOOP("Bench", "Bleu"), QColor(40, 90, 210)},
        {QT_TRANSLATE_NOOP("Bench", "Vert"), QColor(40, 160, 70)}, {QT_TRANSLATE_NOOP("Bench", "Jaune"), QColor(230, 200, 20)}, {QT_TRANSLATE_NOOP("Bench", "Marron"), QColor(125, 75, 40)},
        {QT_TRANSLATE_NOOP("Bench", "Gris"), QColor(140, 140, 145)}, {QT_TRANSLATE_NOOP("Bench", "Cavalier (shunt rigide)"), kShuntColor}};
    for (auto &c : cols) m_wireColor->addItem(QCoreApplication::translate("Bench", c.first), c.second);
    tb->addWidget(m_wireColor);

    QMenu *add = menuBar()->addMenu(QCoreApplication::translate("Bench", "&Ajouter un module"));
    for (const QString &k : kinds()) add->addAction(QCoreApplication::translate("Bench", k.toUtf8().constData()), this, [this, k] { addModule(k); });
    QMenu *edit = menuBar()->addMenu(QCoreApplication::translate("Bench", "&Banc"));
    edit->addAction(QCoreApplication::translate("Bench", "Supprimer la selection (Suppr)"), this, [this] { m_scene->onDeleteSelection(); });
    edit->addAction(QCoreApplication::translate("Bench", "Ouvrir un banc..."), this, [this] {
        const QString p = QFileDialog::getOpenFileName(this, QCoreApplication::translate("Bench", "Ouvrir un banc"), QString(), QCoreApplication::translate("Bench", "Banc Voltix (*.banc)"));
        if (!p.isEmpty() && !loadFromFile(p)) QMessageBox::warning(this, QStringLiteral("Voltix"), QCoreApplication::translate("Bench", "Impossible de lire ce banc."));
    });
    edit->addAction(QCoreApplication::translate("Bench", "Enregistrer le banc..."), this, [this] {
        QString p = QFileDialog::getSaveFileName(this, QCoreApplication::translate("Bench", "Enregistrer le banc"), QString(), QCoreApplication::translate("Bench", "Banc Voltix (*.banc)"));
        if (p.isEmpty()) return;
        if (!p.endsWith(".banc")) p += ".banc";
        if (!saveToFile(p)) QMessageBox::warning(this, QStringLiteral("Voltix"), QCoreApplication::translate("Bench", "Impossible d'ecrire le fichier."));
    });
    edit->addSeparator();
    edit->addAction(QCoreApplication::translate("Bench", "Ranger les modules sur la table"), this, [this] { arrange(); });
    edit->addAction(QCoreApplication::translate("Bench", "Nouveau banc (tout effacer)"), this, [this] { clearAll(); });
    edit->addSeparator();
    edit->addAction(QCoreApplication::translate("Bench", "Vue : pupitre"), this, [this] { m_view->fitInView(kViewBench, Qt::KeepAspectRatio); });
    edit->addAction(QCoreApplication::translate("Bench", "Vue : console (gros plan)"), this, [this] {
        m_view->fitInView(QRectF(kBenchPos.x() + 40, kBenchPos.y() - 20, 2120, 360), Qt::KeepAspectRatio); });
    edit->addAction(QCoreApplication::translate("Bench", "Vue : banc entier"), this, [this] { m_view->fitInView(QRectF(0, 0, kTableW, kTableH), Qt::KeepAspectRatio); });
    QAction *zin = edit->addAction(QCoreApplication::translate("Bench", "Zoom +"));
    zin->setShortcut(QKeySequence::ZoomIn);
    connect(zin, &QAction::triggered, this, [this] { m_view->scale(1.2, 1.2); });
    QAction *zout = edit->addAction(QCoreApplication::translate("Bench", "Zoom -"));
    zout->setShortcut(QKeySequence::ZoomOut);
    connect(zout, &QAction::triggered, this, [this] { m_view->scale(1 / 1.2, 1 / 1.2); });

    QMenu *tools = menuBar()->addMenu(QCoreApplication::translate("Bench", "&Outils"));
    tools->addAction(QCoreApplication::translate("Bench", "Diagramme de Fresnel..."), this, [this] {
        auto *dlg = new FresnelDialog(this, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });
    tools->addAction(QCoreApplication::translate("Bench", "Courbe I-V du panneau photovoltaique..."), this, [this] {
        auto *dlg = new IVCurveDialog(this, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });
    tools->addAction(QCoreApplication::translate("Bench", "Indice horaire du transformateur..."), this, [this] {
        auto *dlg = new ClockDialog(this, this);
        dlg->setAttribute(Qt::WA_DeleteOnClose);
        dlg->show();
    });

    menuBar()->addMenu(QCoreApplication::translate("Bench", "&Aide"))->addAction(QCoreApplication::translate("Bench", "Mode d'emploi"), this, [this] {
        m_label->setText(QCoreApplication::translate("Bench", "Glisser d'une douille a une autre = fil. Clic droit sur un fil = le retirer. "
                                        "Double-clic sur un module = reglages. Molette = reglage principal. "
                                        "Pupitre : cliquer sur le sectionneur, les boutons et les commutateurs ; "
                                        "tourner les molettes a la molette de la souris ou en les faisant glisser. "
                                        "Pince wattmetre : cliquer sur HOLD, 1F/3F, Hz, l'afficheur (W, VA, var, PF) et la gachette (sens). "
                                        "Charges : cliquer sur les commutateurs, double-clic = plaques et dessins des couplages."));
    });

    m_scene->onConnect = [this](BenchSocket *a, BenchSocket *b) {
        connectSockets(a, b, m_wireColor->currentData().value<QColor>());
    };
    m_scene->onDeleteWire = [this](BenchWire *w) { removeWire(w); };
    m_scene->onClampChanged = [this] { recompute(); };
    m_scene->onHint = [this](const QString &t) { m_label->setText(t); };
    m_scene->onDeleteSelection = [this] {
        std::vector<BenchWire *> ws; std::vector<BenchModule *> ms;
        for (QGraphicsItem *it : m_scene->selectedItems()) {
            if (auto *w = dynamic_cast<BenchWire *>(it)) ws.push_back(w);
            else if (auto *m = dynamic_cast<BenchModule *>(it)) ms.push_back(m);
        }
        for (BenchModule *m : ms) removeModule(m);
        for (BenchWire *w : ws)
            if (std::find(m_wires.begin(), m_wires.end(), w) != m_wires.end()) removeWire(w);
    };

    // banc de depart : pupitre + rheostat + pince
    addModule("Pupitre d'alimentation");
    addModule("Pince wattmetre 600 A (F205)");
    addModule("Oscilloscope 2 voies");
    addModule("Sonde differentielle");
    addModule("Rheostat 1400 ohm / 1 A");
    recompute();
}
