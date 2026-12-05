#include "plceditor.h"
#include "plcitem.h"

#include <QCoreApplication>
#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QToolButton>
#include <QSlider>
#include <QSignalBlocker>
#include <QContextMenuEvent>
#include <QEnterEvent>
#include <QActionGroup>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QIcon>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTabWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace {
const QColor kGreen(40, 190, 80), kGreenBg(60, 205, 95), kLiveFill(120, 235, 140);

QString typeName(int t)
{
    switch (t) {
    case LdNO: return QCoreApplication::translate("Plc", "Contact à fermeture");
    case LdNC: return QCoreApplication::translate("Plc", "Contact à ouverture");
    case LdRise: return QCoreApplication::translate("Plc", "Front montant");
    case LdFall: return QCoreApplication::translate("Plc", "Front descendant");
    case LdCoil: return QCoreApplication::translate("Plc", "Bobine");
    case LdCoilNeg: return QCoreApplication::translate("Plc", "Bobine inverse");
    case LdSet: return QCoreApplication::translate("Plc", "Bobine Set (mise à 1)");
    case LdReset: return QCoreApplication::translate("Plc", "Bobine Reset (mise à 0)");
    case LdTon: return QCoreApplication::translate("Plc", "Temporisateur TON");
    default: return QString();
    }
}

// icônes de la barre Ladder (dessinées, trait sombre sur bouton clair)
QIcon ldIcon(const QString &n)
{
    QPixmap pm(60, 44);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);                                   // grille 30 x 22
    const QColor ink(25, 25, 30), blue(80, 110, 150), green(40, 160, 70), red(200, 40, 40);
    QPen pen(ink, 1.6);
    p.setPen(pen);
    QFont f;
    f.setPixelSize(9);
    f.setBold(true);
    p.setFont(f);
    auto contact = [&](const QString &mid, bool slash) {
        p.setPen(pen);
        p.drawLine(QPointF(2, 11), QPointF(10, 11));
        p.drawLine(QPointF(20, 11), QPointF(28, 11));
        p.setBrush(blue);
        p.setPen(QPen(ink, 0.8));
        p.drawRect(QRectF(9, 5, 2.6, 12));
        p.drawRect(QRectF(18.4, 5, 2.6, 12));
        p.setPen(pen);
        if (slash) p.drawLine(QPointF(12.5, 16), QPointF(17.5, 6));
        if (!mid.isEmpty()) p.drawText(QRectF(11, 4, 8, 14), Qt::AlignCenter, mid);
    };
    auto coil = [&](const QString &mid) {
        p.setPen(pen);
        p.drawLine(QPointF(2, 11), QPointF(8, 11));
        p.drawLine(QPointF(22, 11), QPointF(28, 11));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(8, 4, 8, 14), 100 * 16, 160 * 16);
        p.drawArc(QRectF(14, 4, 8, 14), -80 * 16, 160 * 16);
        if (!mid.isEmpty()) p.drawText(QRectF(10, 4, 10, 14), Qt::AlignCenter, mid);
    };
    auto lines = [&](QColor c) {
        p.setPen(QPen(ink, 1.6));
        p.drawLine(QPointF(4, 3), QPointF(4, 19));
        for (int i = 0; i < 3; ++i) p.drawLine(QPointF(4, 5 + 6 * i), QPointF(18, 5 + 6 * i));
        p.setPen(QPen(c, 2.2));
    };
    if (n == "no") contact(QString(), false);
    else if (n == "nc") contact(QString(), true);
    else if (n == "p") contact("P", false);
    else if (n == "n") contact("N", false);
    else if (n == "coil") coil(QString());
    else if (n == "coilneg") coil("/");
    else if (n == "set") coil("S");
    else if (n == "reset") coil("R");
    else if (n == "ton") {
        p.drawLine(QPointF(2, 11), QPointF(7, 11));
        p.setBrush(Qt::white);
        p.drawRect(QRectF(7, 3, 16, 16));
        f.setPixelSize(6); p.setFont(f);
        p.drawText(QRectF(7, 3, 16, 16), Qt::AlignCenter, "TON");
        p.drawLine(QPointF(23, 11), QPointF(28, 11));
    } else if (n == "rung_add") {
        lines(green);
        p.drawLine(QPointF(24, 6), QPointF(24, 16)); p.drawLine(QPointF(19, 11), QPointF(29, 11));
    } else if (n == "rung_ins") {
        lines(QColor(0, 110, 210));
        p.drawLine(QPointF(24, 6), QPointF(24, 16)); p.drawLine(QPointF(19, 11), QPointF(29, 11));
    } else if (n == "rung_del") {
        lines(red);
        p.drawLine(QPointF(19, 11), QPointF(29, 11));
    } else if (n == "rung_copy" || n == "rung_paste") {
        lines(QColor(0, 110, 210));
        p.setPen(QPen(ink, 1));
        p.setBrush(Qt::white);
        p.drawRect(QRectF(18, 6, 8, 10));
        p.drawRect(QRectF(21, 9, 8, 10));
        if (n == "rung_paste") { p.setBrush(QColor(200, 150, 80)); p.drawRect(QRectF(17, 4, 6, 3)); }
    } else if (n == "cut") {
        p.setPen(QPen(ink, 1.4));
        p.drawLine(QPointF(11, 3), QPointF(18, 13));
        p.drawLine(QPointF(19, 3), QPointF(12, 13));
        p.setPen(QPen(red, 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(11, 16), 3, 3);
        p.drawEllipse(QPointF(19, 16), 3, 3);
    } else if (n == "copy") {
        p.setPen(QPen(ink, 1));
        p.setBrush(QColor(230, 236, 248));
        p.drawRect(QRectF(8, 3, 10, 12));
        p.setBrush(Qt::white);
        p.drawRect(QRectF(12, 7, 10, 12));
    } else if (n == "paste") {
        p.setPen(QPen(ink, 1));
        p.setBrush(QColor(200, 150, 80));
        p.drawRoundedRect(QRectF(8, 4, 12, 15), 1.5, 1.5);
        p.setBrush(QColor(170, 170, 175));
        p.drawRect(QRectF(11, 2.5, 6, 3));
        p.setBrush(Qt::white);
        p.drawRect(QRectF(14, 9, 9, 11));
    } else if (n == "select") {
        p.setBrush(Qt::white);
        p.setPen(QPen(ink, 1.2));
        p.drawPolygon(QPolygonF() << QPointF(11, 2) << QPointF(11, 18) << QPointF(15, 14) << QPointF(18, 20)
                                  << QPointF(20, 19) << QPointF(17, 13) << QPointF(22, 13));
    } else if (n == "pencil") {
        p.save();
        p.translate(15, 11);
        p.rotate(-45);
        p.setPen(QPen(ink, 0.8));
        p.setBrush(QColor(245, 190, 40));
        p.drawRect(QRectF(-8, -3, 13, 6));
        p.setBrush(QColor(240, 210, 170));
        p.drawPolygon(QPolygonF() << QPointF(5, -3) << QPointF(10, 0) << QPointF(5, 3));
        p.setBrush(QColor(230, 120, 120));
        p.drawRect(QRectF(-11, -3, 3, 6));
        p.restore();
    } else if (n == "eraser") {
        p.save();
        p.translate(15, 11);
        p.rotate(-35);
        p.setPen(QPen(ink, 0.8));
        p.setBrush(QColor(240, 150, 160));
        p.drawRoundedRect(QRectF(-9, -4, 18, 8), 2, 2);
        p.setBrush(Qt::white);
        p.drawRoundedRect(QRectF(-9, -4, 6, 8), 2, 2);
        p.restore();
    } else if (n == "vlink") {
        p.drawLine(QPointF(4, 6), QPointF(15, 6));
        p.drawLine(QPointF(15, 6), QPointF(15, 17));
        p.drawLine(QPointF(15, 17), QPointF(26, 17));
        p.drawLine(QPointF(15, 6), QPointF(26, 6));
    } else if (n == "row_add" || n == "row_del") {
        p.drawLine(QPointF(4, 3), QPointF(4, 19));
        p.drawLine(QPointF(4, 6), QPointF(20, 6));
        p.setPen(QPen(ink, 1.2, Qt::DashLine));
        p.drawLine(QPointF(4, 15), QPointF(20, 15));
        p.setPen(QPen(n == "row_add" ? green : red, 2.2));
        p.drawLine(QPointF(22, 15), QPointF(29, 15));
        if (n == "row_add") p.drawLine(QPointF(25.5, 11.5), QPointF(25.5, 18.5));
    } else if (n == "clear") {
        p.setPen(QPen(red, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(10, 5), QPointF(20, 17));
        p.drawLine(QPointF(20, 5), QPointF(10, 17));
    }
    p.end();
    return QIcon(pm);
}

QList<int> parseSteps(const QString &s)
{
    QList<int> out;
    for (const QString &p : s.split(QRegularExpression("[,; ]+"), Qt::SkipEmptyParts)) {
        bool ok = false;
        const int v = p.toInt(&ok);
        if (ok && !out.contains(v)) out << v;
    }
    return out;
}
QString joinSteps(const QList<int> &l)
{
    QStringList s;
    for (int v : l) s << QString::number(v);
    return s.join(", ");
}
} // namespace

// =====================================================================================
//  LadderEditor
// =====================================================================================
LadderEditor::LadderEditor(PlcProgram *prog, LdRung *rung, bool transition, QWidget *parent)
    : QWidget(parent), m_prog(prog), m_rung(rung), m_trans(transition)
{
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    if (m_trans) {
        LdCell &e = m_rung->at(0, LdRung::Cols - 1);
        if (e.type != LdEndT) { e.type = LdEndT; e.var.clear(); }
    }
}

QSize LadderEditor::sizeHint() const
{
    return QSize(int((X0 * 2 + CW * LdRung::Cols + 8) * s_zoom), int((Y0 * 2 + CH * m_rung->rows + 4) * s_zoom));
}

QRectF LadderEditor::cellRect(int r, int c) const
{
    return QRectF(X0 + c * CW, Y0 + r * CH, CW, CH);
}

QPoint LadderEditor::cellAt(const QPointF &p) const
{
    const int c = int((p.x() - X0) / CW), r = int((p.y() - Y0) / CH);
    if (c < 0 || c >= LdRung::Cols || r < 0 || r >= m_rung->rows) return QPoint(-1, -1);
    return QPoint(c, r);
}

bool LadderEditor::cellLive(const LdCell &x) const
{
    if (!m_live) return false;
    switch (x.type) {
    case LdNO: case LdRise: return m_live->get(*m_prog, x.var);
    case LdNC: case LdFall: return !m_live->get(*m_prog, x.var);
    case LdCoil: case LdSet: case LdTon: return m_live->get(*m_prog, x.type == LdTon ? x.var : x.var);
    case LdCoilNeg: return !m_live->get(*m_prog, x.var);
    case LdReset: return !m_live->get(*m_prog, x.var);
    default: return false;
    }
}

void LadderEditor::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), Qt::white);
    p.scale(s_zoom, s_zoom);                         // zoom commun à tous les réseaux
    const int R = m_rung->rows, C = LdRung::Cols;
    const double ymid = CH * 0.62;

    // points de la grille
    p.setPen(QPen(QColor(150, 150, 150), 1.4));
    for (int r = 0; r <= R; ++r)
        for (int c = 0; c <= C; ++c)
            p.drawPoint(QPointF(X0 + c * CW, Y0 + r * CH + 6));
    // rails
    p.setPen(QPen(QColor(50, 50, 55), 4));
    p.drawLine(QPointF(X0 - 4, Y0), QPointF(X0 - 4, Y0 + R * CH));
    p.setPen(QPen(QColor(160, 160, 160), 2));
    p.drawLine(QPointF(X0 + C * CW + 4, Y0), QPointF(X0 + C * CW + 4, Y0 + R * CH));

    QFont fSmall = font(); fSmall.setPixelSize(10);
    QFont fBold = font(); fBold.setPixelSize(11); fBold.setBold(true);
    QFont fAddr = font(); fAddr.setPixelSize(10);

    for (int r = 0; r < R; ++r) {
        for (int c = 0; c < C; ++c) {
            const QRectF cr = cellRect(r, c);
            const LdCell &x = m_rung->at(r, c);
            const double y = cr.top() + ymid, xl = cr.left(), xr = cr.right(), xm = cr.center().x();
            const bool live = cellLive(x);
            QPen line(QColor(20, 20, 20), 1.6);
            p.setPen(line);
            p.setBrush(Qt::NoBrush);

            if (x.type != LdEmpty && ldHasVar(x.type)) {
                const QString addr = m_prog->resolve(x.var);
                QString sym = m_prog->symbolOf(addr);
                if (sym.isEmpty() && !x.var.startsWith('%')) sym = x.var;
                const QString com = m_prog->commentOf(addr);
                p.setFont(fSmall);
                p.setPen(QColor(60, 160, 60));
                p.drawText(QRectF(xl + 2, cr.top() + 2, CW - 4, 13), Qt::AlignLeft | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(com, Qt::ElideRight, CW - 6));
                p.setFont(fBold);
                p.setPen(Qt::black);
                p.drawText(QRectF(xl + 2, cr.top() + 15, CW - 4, 14), Qt::AlignLeft | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(sym.toUpper(), Qt::ElideRight, CW - 6));
                p.setFont(fAddr);
                QString a = addr;
                if (x.type == LdTon) a += QString("  %1 ms").arg(x.param);
                p.drawText(QRectF(xl + 2, cr.top() + 29, CW - 4, 13), Qt::AlignLeft | Qt::AlignVCenter, a);
                p.setPen(line);
            }

            switch (x.type) {
            case LdWire:
                p.drawLine(QPointF(xl, y), QPointF(xr, y));
                break;
            case LdNO: case LdNC: case LdRise: case LdFall: {
                p.drawLine(QPointF(xl, y), QPointF(xm - 9, y));
                p.drawLine(QPointF(xm + 9, y), QPointF(xr, y));
                const QRectF b1(xm - 12, y - 11, 5, 22), b2(xm + 7, y - 11, 5, 22);
                p.setBrush(live ? kLiveFill : QColor(80, 110, 150));
                p.setPen(QPen(QColor(30, 40, 60), 1));
                p.drawRect(b1);
                p.drawRect(b2);
                p.setPen(line);
                if (x.type == LdNC) p.drawLine(QPointF(xm - 5, y + 10), QPointF(xm + 5, y - 10));
                if (x.type == LdRise || x.type == LdFall) {
                    p.setFont(fBold);
                    p.drawText(QRectF(xm - 6, y - 9, 12, 18), Qt::AlignCenter, x.type == LdRise ? "P" : "N");
                }
                break;
            }
            case LdCoil: case LdCoilNeg: case LdSet: case LdReset: {
                p.drawLine(QPointF(xl, y), QPointF(xm - 12, y));
                p.drawLine(QPointF(xm + 12, y), QPointF(xr, y));
                if (live) { p.setPen(Qt::NoPen); p.setBrush(kLiveFill); p.drawEllipse(QPointF(xm, y), 12, 12); }
                p.setPen(QPen(QColor(20, 20, 20), 2));
                p.setBrush(Qt::NoBrush);
                p.drawArc(QRectF(xm - 14, y - 12, 14, 24), 100 * 16, 160 * 16);
                p.drawArc(QRectF(xm, y - 12, 14, 24), -80 * 16, 160 * 16);
                p.setFont(fBold);
                const QString t = x.type == LdSet ? "S" : x.type == LdReset ? "R" : x.type == LdCoilNeg ? "/" : "";
                p.drawText(QRectF(xm - 6, y - 9, 12, 18), Qt::AlignCenter, t);
                break;
            }
            case LdTon: {
                p.drawLine(QPointF(xl, y), QPointF(xm - 20, y));
                p.setBrush(live ? kLiveFill : QColor(245, 245, 245));
                p.drawRect(QRectF(xm - 20, y - 13, 40, 26));
                p.setFont(fBold);
                p.drawText(QRectF(xm - 20, y - 13, 40, 26), Qt::AlignCenter, "TON");
                break;
            }
            case LdEndT: {
                p.drawLine(QPointF(xl, y), QPointF(xm - 18, y));
                p.fillRect(QRectF(xl + 12, cr.top() + 2, CW - 14, CH - 4), QColor(232, 232, 232));
                p.setPen(QPen(QColor(110, 110, 110), 2));
                p.drawRect(QRectF(xm - 18, y - 8, 36, 16));
                p.setFont(fBold);
                p.drawText(QRectF(xm - 30, y + 9, 60, 16), Qt::AlignCenter, "ENDT");
                p.setPen(line);
                break;
            }
            default:
                break;
            }
            // liaison verticale à droite de la case
            if (m_rung->link(r, c)) {
                p.setPen(line);
                p.drawLine(QPointF(xr, y), QPointF(xr, y + CH));
            }
            // ligne alimentée depuis le rail gauche : petit trait de raccord
            if (c == 0 && x.type != LdEmpty) p.drawLine(QPointF(X0 - 4, y), QPointF(xl, y));
        }
    }
    // sélection
    if (hasFocus() || !m_live) {
        p.setPen(QPen(QColor(0, 120, 215), 2, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        const QRect sr = selRect();
        const QRectF a = cellRect(qMin(sr.top(), m_rung->rows - 1), sr.left()), b = cellRect(qMin(sr.bottom(), m_rung->rows - 1), sr.right());
        if (sr.size() != QSize(1, 1)) {
            p.fillRect(a.united(b), QColor(0, 120, 215, 28));
        }
        p.drawRect(a.united(b).adjusted(2, 2, -2, -2));
    }
}

void LadderEditor::focusInEvent(QFocusEvent *e)
{
    QWidget::focusInEvent(e);
    emit focused(this);
    update();
}

void LadderEditor::applyToolCursor()
{
    setCursor(m_live || s_tool == ToolSelect ? Qt::ArrowCursor : s_tool == ToolPencil ? Qt::CrossCursor : Qt::PointingHandCursor);
}

void LadderEditor::enterEvent(QEnterEvent *e)
{
    QWidget::enterEvent(e);
    applyToolCursor();
}

// crayon : un clic dans une case trace un fil horizontal, un clic sur le bord droit d'une case
// trace (ou enlève) la liaison verticale vers la ligne du dessous ; gomme : efface ce qui est cliqué
void LadderEditor::drawOrErase(const QPointF &pos, bool erase)
{
    const QPoint c = cellAt(pos);
    if (c.x() < 0) return;
    const QRectF cr = cellRect(c.y(), c.x());
    const int r = c.y();
    int lc = -1;
    if (pos.x() > cr.right() - 14) lc = c.x();
    else if (pos.x() < cr.left() + 14 && c.x() > 0) lc = c.x() - 1;
    // bord inférieur d'une case : liaison de la case vers le bas
    LdCell &x = m_rung->at(r, c.x());
    if (erase) {
        if (lc >= 0 && (m_rung->link(r, lc) || (r > 0 && m_rung->link(r - 1, lc)))) {
            if (m_rung->link(r, lc)) m_rung->setLink(r, lc, false);
            else m_rung->setLink(r - 1, lc, false);
        } else if (x.type != LdEndT) {
            x = LdCell();
        }
    } else {
        if (lc >= 0) {
            if (r + 1 >= m_rung->rows) {
                m_rung->resize(m_rung->rows + 1);
                updateGeometry();
                resize(sizeHint());
            }
            m_rung->setLink(r, lc, !m_rung->link(r, lc));
        } else if (x.type == LdEmpty) {
            x.type = LdWire;
        }
    }
    m_sel = c;
    update();
    emit edited();
}

void LadderEditor::mousePressEvent(QMouseEvent *e)
{
    const QPoint c = cellAt(zpos(e));
    if (c.x() >= 0 && s_tool != ToolSelect) m_sel = m_selEnd = c;
    setFocus();
    emit focused(this);
    if (!m_live && e->button() == Qt::LeftButton && s_tool != ToolSelect) {
        drawOrErase(zpos(e), s_tool == ToolEraser);
        m_dragCell = c;
        return;
    }
    if (c.x() >= 0 && e->button() == Qt::LeftButton) {
        if (e->modifiers() & Qt::ShiftModifier) m_selEnd = c;      // Maj + clic : étend la sélection
        else m_sel = m_selEnd = c;
        m_dragCell = c;
    } else if (c.x() >= 0 && e->button() == Qt::RightButton && !selRect().contains(c)) {
        m_sel = m_selEnd = c;
    }
    update();
}

QRect LadderEditor::selRect() const
{
    return QRect(m_sel, m_selEnd).normalized();
}

void LadderEditor::contextMenuEvent(QContextMenuEvent *e)
{
    emit contextRequested(this, e->globalPos());
}

// copie des cases sélectionnées (et des liaisons verticales entre elles)
bool LadderEditor::copySel()
{
    const QRect r = selRect();
    Block b;
    b.w = r.width();
    b.h = r.height();
    for (int y = r.top(); y <= r.bottom(); ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
            LdCell c = (y < m_rung->rows) ? m_rung->at(y, x) : LdCell();
            if (c.type == LdEndT) c = LdCell();
            b.cells << c;
            b.links << (y < r.bottom() && m_rung->link(y, x));
        }
    s_clip = b;
    s_hasClip = true;
    return true;
}

void LadderEditor::deleteSel()
{
    if (m_live) return;
    const QRect r = selRect();
    for (int y = r.top(); y <= r.bottom() && y < m_rung->rows; ++y)
        for (int x = r.left(); x <= r.right(); ++x) {
            LdCell &c = m_rung->at(y, x);
            if (c.type != LdEndT) c = LdCell();
            if (y < r.bottom() || r.height() == 1) m_rung->setLink(y, x, false);
        }
    autoWire(*m_rung, m_trans);
    update();
    emit edited();
}

void LadderEditor::cutSel()
{
    if (m_live) return;
    copySel();
    deleteSel();
}

// collage : le coin haut-gauche du bloc va sur la case sélectionnée ; les bobines restent dans la
// dernière colonne, la sortie ENDT d'une réceptivité n'est jamais écrasée
void LadderEditor::pasteSel()
{
    if (m_live || !s_hasClip) return;
    const QRect r = selRect();
    const int last = LdRung::Cols - 1;
    if (r.top() + s_clip.h > m_rung->rows) {
        m_rung->resize(r.top() + s_clip.h);
        updateGeometry();
        resize(sizeHint());
    }
    for (int y = 0; y < s_clip.h; ++y)
        for (int x = 0; x < s_clip.w; ++x) {
            const int rr = r.top() + y, cc = r.left() + x;
            if (cc > last || rr >= m_rung->rows) continue;
            LdCell c = s_clip.cells.value(y * s_clip.w + x);
            LdCell &dst = m_rung->at(rr, cc);
            if (dst.type == LdEndT) continue;
            if (ldIsOutput(c.type) && (m_trans || cc != last)) c = LdCell();       // bobine hors de sa colonne
            if (!ldIsOutput(c.type) && c.type != LdEmpty && c.type != LdWire && cc == last) c = LdCell();
            dst = c;
            if (s_clip.links.value(y * s_clip.w + x)) m_rung->setLink(rr, cc, true);
        }
    m_selEnd = QPoint(qMin(last, r.left() + s_clip.w - 1), qMin(m_rung->rows - 1, r.top() + s_clip.h - 1));
    autoWire(*m_rung, m_trans);
    update();
    emit edited();
}

void LadderEditor::mouseMoveEvent(QMouseEvent *e)
{
    // crayon ou gomme maintenus : on continue sur les cases survolées (lignes horizontales)
    if (!(e->buttons() & Qt::LeftButton)) return;
    if (s_tool == ToolSelect) {                       // glisser : sélection rectangulaire de cases
        const QPoint c = cellAt(zpos(e));
        if (c.x() >= 0 && c != m_selEnd) { m_selEnd = c; update(); }
        return;
    }
    if (m_live) return;
    const QPoint c = cellAt(zpos(e));
    if (c.x() < 0 || c == m_dragCell) return;
    m_dragCell = c;
    const QRectF cr = cellRect(c.y(), c.x());
    drawOrErase(cr.center(), s_tool == ToolEraser);
}

void LadderEditor::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QPoint c = cellAt(zpos(e));
    if (c.x() < 0 || m_live) return;
    m_sel = c;
    LdCell &x = m_rung->at(c.y(), c.x());
    if (ldHasVar(x.type) && askVar(x)) {
        update();
        emit edited();
    }
}

void LadderEditor::keyPressEvent(QKeyEvent *e)
{
    if (m_live) return;
    if (e->matches(QKeySequence::Copy)) { copySel(); return; }
    if (e->matches(QKeySequence::Cut)) { cutSel(); return; }
    if (e->matches(QKeySequence::Paste)) { pasteSel(); return; }
    if ((e->key() == Qt::Key_Delete || e->key() == Qt::Key_Backspace) && selRect().size() != QSize(1, 1)) { deleteSel(); return; }
    if (e->modifiers() & Qt::ControlModifier) {       // Ctrl + flèches : dessiner une ligne au clavier
        m_selEnd = m_sel;
        const int r = m_sel.y(), c = m_sel.x();
        if (e->key() == Qt::Key_Right) {
            if (m_rung->at(r, c).type == LdEmpty) m_rung->at(r, c).type = LdWire;
            m_sel.rx() = qMin(LdRung::Cols - 1, c + 1);
        } else if (e->key() == Qt::Key_Left) {
            if (m_rung->at(r, c).type == LdEmpty) m_rung->at(r, c).type = LdWire;
            m_sel.rx() = qMax(0, c - 1);
        } else if (e->key() == Qt::Key_Down) {
            if (r + 1 >= m_rung->rows) { m_rung->resize(m_rung->rows + 1); updateGeometry(); resize(sizeHint()); }
            m_rung->setLink(r, c, true);
            m_sel.ry() = r + 1;
        } else if (e->key() == Qt::Key_Up && r > 0) {
            m_rung->setLink(r - 1, c, true);
            m_sel.ry() = r - 1;
        } else {
            QWidget::keyPressEvent(e);
            return;
        }
        update();
        emit edited();
        return;
    }
    if (e->modifiers() & Qt::ShiftModifier) {         // Maj + flèches : étend la sélection
        QPoint &q = m_selEnd;
        if (e->key() == Qt::Key_Left) q.rx() = qMax(0, q.x() - 1);
        else if (e->key() == Qt::Key_Right) q.rx() = qMin(LdRung::Cols - 1, q.x() + 1);
        else if (e->key() == Qt::Key_Up) q.ry() = qMax(0, q.y() - 1);
        else if (e->key() == Qt::Key_Down) q.ry() = qMin(m_rung->rows - 1, q.y() + 1);
        else { QWidget::keyPressEvent(e); return; }
        update();
        return;
    }
    switch (e->key()) {
    case Qt::Key_Left: m_sel.rx() = qMax(0, m_sel.x() - 1); break;
    case Qt::Key_Right: m_sel.rx() = qMin(LdRung::Cols - 1, m_sel.x() + 1); break;
    case Qt::Key_Up: m_sel.ry() = qMax(0, m_sel.y() - 1); break;
    case Qt::Key_Down: m_sel.ry() = qMin(m_rung->rows - 1, m_sel.y() + 1); break;
    case Qt::Key_Delete: case Qt::Key_Backspace: clearCell(); return;
    case Qt::Key_Return: case Qt::Key_Enter: {
        LdCell &x = m_rung->at(m_sel.y(), m_sel.x());
        if (ldHasVar(x.type) && askVar(x)) emit edited();
        break;
    }
    default: QWidget::keyPressEvent(e); return;
    }
    if (!(e->modifiers() & Qt::ShiftModifier)) m_selEnd = m_sel;
    update();
}

bool LadderEditor::askVar(LdCell &x)
{
    QDialog d(this);
    d.setWindowTitle(typeName(x.type));
    auto *f = new QFormLayout(&d);
    auto *cb = new QComboBox;
    cb->setEditable(true);
    QStringList vars = variableList ? variableList() : QStringList();
    if (x.type == LdTon) {
        QStringList t;
        for (int i = 0; i < 16; ++i) t << QString("%TM%1").arg(i);
        vars = t;
    }
    cb->addItems(vars);
    cb->setCurrentText(x.var.isEmpty() ? (vars.isEmpty() ? QString() : vars.first()) : x.var);
    cb->setMinimumWidth(260);
    f->addRow(QCoreApplication::translate("Plc", "Variable (mnémonique ou adresse) :"), cb);
    QSpinBox *sp = nullptr;
    if (x.type == LdTon) {
        sp = new QSpinBox;
        sp->setRange(0, 3600000);
        sp->setSingleStep(100);
        sp->setSuffix(" ms");
        sp->setValue(x.param > 0 ? x.param : 1000);
        f->addRow(QCoreApplication::translate("Plc", "Consigne (temps) :"), sp);
        f->addRow(new QLabel(QCoreApplication::translate("Plc", "La sortie du temporisateur se lit avec un contact « %TMn.Q ».")));
    }
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted) return false;
    QString v = cb->currentText().trimmed();
    const int sp2 = v.indexOf("  ");                   // « SYMBOLE  (%I0.1) » -> SYMBOLE
    if (sp2 > 0) v = v.left(sp2);
    if (v.isEmpty()) return false;
    x.var = v;
    if (sp) x.param = sp->value();
    return true;
}

void LadderEditor::autoWire(LdRung &g, bool transition)
{
    // remplit de liaisons horizontales les cases vides d'une ligne, entre son début (rail gauche ou
    // liaison verticale venant d'au-dessus) et sa fin (dernier élément ou liaison verticale)
    const int C = LdRung::Cols;
    if (transition) {
        LdCell &e = g.at(0, C - 1);
        e.type = LdEndT;
        e.var.clear();
    }
    for (int r = 0; r < g.rows; ++r) {
        int firstEl = -1, lastEl = -1;
        for (int c = 0; c < C; ++c)
            if (g.at(r, c).type != LdEmpty && g.at(r, c).type != LdWire) {
                if (firstEl < 0) firstEl = c;
                lastEl = c;
            }
        int minLink = -1, maxLink = -1, fromAbove = -1;
        for (int c = 0; c < C; ++c) {
            const bool down = g.link(r, c), up = r > 0 && g.link(r - 1, c);
            if (down || up) {
                if (minLink < 0) minLink = c;
                maxLink = c;
            }
            if (up && (fromAbove < 0)) fromAbove = c;
        }
        int first, last;
        if (firstEl >= 0) {
            first = (r > 0 && fromAbove >= 0 && fromAbove < firstEl) ? fromAbove + 1 : 0;
            last = qMax(lastEl, maxLink);
        } else {
            // ligne sans contact : pas de fil automatique (il court-circuiterait la branche du dessus) ;
            // un fil volontaire se trace avec l'outil « Dessiner une ligne »
            continue;
        }
        if (r == 0) first = 0;
        for (int c = first; c <= last && c < C; ++c)
            if (g.at(r, c).type == LdEmpty) g.at(r, c).type = LdWire;
    }
}

void LadderEditor::place(int type)
{
    if (m_live) return;
    int r = m_sel.y(), c = m_sel.x();
    const int last = LdRung::Cols - 1;
    if (ldIsOutput(type)) c = last;                    // les bobines vont dans la dernière colonne
    else if (c == last) c = last - 1;                  // et les contacts avant
    if (m_trans && ldIsOutput(type)) return;           // réceptivité : seule la sortie ENDT existe
    if (m_trans && r == 0 && c == last) return;
    LdCell &x = m_rung->at(r, c);
    LdCell old = x;
    x.type = type;
    if (!ldHasVar(type)) x.var.clear();
    if (ldHasVar(type) && !askVar(x)) { x = old; update(); return; }
    m_sel = QPoint(qMin(c + 1, last), r);
    autoWire(*m_rung, m_trans);
    update();
    emit edited();
}

void LadderEditor::toggleLink()
{
    if (m_live) return;
    const int r = m_sel.y(), c = m_sel.x();
    if (r + 1 >= m_rung->rows) addRow();
    m_rung->setLink(r, c, !m_rung->link(r, c));
    autoWire(*m_rung, m_trans);
    update();
    emit edited();
}

void LadderEditor::addRow()
{
    if (m_live) return;
    m_rung->resize(m_rung->rows + 1);
    updateGeometry();
    resize(sizeHint());
    update();
    emit edited();
}

void LadderEditor::removeRow()
{
    if (m_live || m_rung->rows <= 1) return;
    m_rung->resize(m_rung->rows - 1);
    m_sel.ry() = qMin(m_sel.y(), m_rung->rows - 1);
    m_selEnd.ry() = qMin(m_selEnd.y(), m_rung->rows - 1);
    autoWire(*m_rung, m_trans);
    updateGeometry();
    resize(sizeHint());
    update();
    emit edited();
}

void LadderEditor::clearCell()
{
    if (m_live) return;
    LdCell &x = m_rung->at(m_sel.y(), m_sel.x());
    if (x.type == LdEndT) return;
    x = LdCell();
    // les fils automatiques devenus inutiles disparaissent
    for (int c = 0; c < LdRung::Cols; ++c)
        if (m_rung->at(m_sel.y(), c).type == LdWire) m_rung->at(m_sel.y(), c).type = LdEmpty;
    autoWire(*m_rung, m_trans);
    update();
    emit edited();
}

// =====================================================================================
//  GrafcetView
// =====================================================================================
GrafcetView::GrafcetView(PlcProgram *prog, QWidget *parent) : QWidget(parent), m_prog(prog)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    relayout();
}

void GrafcetView::relayout()
{
    m_sp.clear();
    m_tp.clear();
    const QList<GStep> &steps = m_prog->steps;
    if (steps.isEmpty()) { m_size = QSize(400, 200); updateGeometry(); update(); return; }

    const double colW = 190;
    QList<int> queue;
    for (const GStep &s : steps) if (s.initial) queue << s.num;
    if (queue.isEmpty()) queue << steps.first().num;
    double nextX = 0;
    for (int s : queue) { m_sp[s] = {nextX, 0}; nextX += colW; }
    double maxX = nextX - colW;

    // parcours en largeur : étapes, puis transitions sous chaque étape
    for (int qi = 0; qi < queue.size(); ++qi) {
        const int s = queue[qi];
        const SPos sp = m_sp[s];
        QList<const GTrans *> outs;
        for (const GTrans &t : m_prog->trans) if (t.from.contains(s) && !m_tp.contains(t.num)) outs << &t;
        std::sort(outs.begin(), outs.end(), [](const GTrans *a, const GTrans *b) { return a->num < b->num; });
        for (int k = 0; k < outs.size(); ++k) {
            const GTrans *t = outs[k];
            bool ready = true;                        // convergence en ET : toutes les étapes amont placées
            int row = 0;
            double xs = 0;
            for (int f : t->from) {
                if (!m_sp.contains(f)) { ready = false; break; }
                row = qMax(row, m_sp[f].row);
                xs += m_sp[f].x;
            }
            if (!ready) continue;
            double tx = (t->from.size() > 1) ? xs / t->from.size() : sp.x;
            if (outs.size() > 1 && t->from.size() == 1) {           // divergence en OU : transitions côte à côte
                if (k > 0) { maxX += colW; tx = maxX; }
            }
            m_tp[t->num] = {tx, 0, row};
            QList<int> news;
            for (int d : t->to) if (!m_sp.contains(d)) news << d;
            for (int i = 0; i < news.size(); ++i) {
                double x = tx;
                if (t->to.size() > 1 && i > 0) { maxX += colW; x = maxX; }
                if (t->to.size() > 1 && i == 0) x = tx;
                m_sp[news[i]] = {x, row + 1};
                queue << news[i];
            }
        }
    }
    // étapes jamais atteintes : à droite
    int extraRow = 0;
    for (const GStep &s : steps)
        if (!m_sp.contains(s.num)) { maxX += colW; m_sp[s.num] = {maxX, extraRow}; }
    for (const GTrans &t : m_prog->trans)
        if (!m_tp.contains(t.num)) {
            int row = 0; double x = 0; int n = 0;
            for (int f : t.from) if (m_sp.contains(f)) { row = qMax(row, m_sp[f].row); x += m_sp[f].x; ++n; }
            m_tp[t.num] = {n ? x / n : 0, 0, row};
        }
    // convergence en OU : l'étape se centre sous ses transitions amont (liaisons descendantes)
    for (auto it = m_sp.begin(); it != m_sp.end(); ++it) {
        double sx = 0; int n = 0;
        for (const GTrans &t : m_prog->trans)
            if (t.to.contains(it.key()) && m_tp.contains(t.num) && m_tp[t.num].row < it->row && t.to.size() == 1) {
                sx += m_tp[t.num].x; ++n;
            }
        if (n > 1) it->x = sx / n;
    }
    // placement à la main (étapes glissées dans la grille) : chaque étape occupe sa case
    bool manual = false;
    for (const GStep &s : steps) if (s.gx >= 0) manual = true;
    if (manual) {
        QSet<QPair<int, int>> used;
        for (const GStep &s : steps) if (s.gx >= 0) used.insert({s.gx, s.gy});
        int maxGy = 0;
        for (const GStep &s : steps) maxGy = qMax(maxGy, s.gy);
        for (GStep &s : m_prog->steps) {
            if (s.gx >= 0) continue;
            // nouvelle étape : sous son étape amont si la case est libre, sinon la première case libre à droite
            int gx = 0, gy = maxGy + 1;
            for (const GTrans &t : m_prog->trans)
                if (t.to.contains(s.num))
                    for (int f : t.from)
                        if (GStep *src = m_prog->step(f); src && src->gx >= 0) { gx = src->gx; gy = src->gy + 1; }
            while (used.contains({gx, gy})) ++gx;
            s.gx = gx;
            s.gy = gy;
            used.insert({gx, gy});
        }
        m_sp.clear();
        for (const GStep &s : m_prog->steps) m_sp[s.num] = {s.gx * ColW, s.gy};
        m_tp.clear();
        for (const GTrans &t : m_prog->trans) {
            int row = 0;
            double x = 0;
            int n = 0;
            for (int f : t.from) if (m_sp.contains(f)) { row = qMax(row, m_sp[f].row); x += m_sp[f].x; ++n; }
            int outs = 0;                             // transitions qui partent de la même étape (divergence en OU)
            if (n == 1)
                for (const GTrans &o : m_prog->trans) if (o.from == t.from) ++outs;
            if (n == 1 && outs > 1 && t.to.size() == 1 && m_sp.contains(t.to[0]) && m_sp[t.to[0]].row > row)
                x = m_sp[t.to[0]].x;                  // branche d'une divergence : la transition se met au-dessus de sa cible
            else if (n > 0)
                x /= n;
            m_tp[t.num] = {x, 0, row};
        }
        // deux transitions au même endroit : la plus récente se décale d'une colonne à droite
        QList<int> order = m_tp.keys();
        std::sort(order.begin(), order.end());
        QSet<QPair<int, int>> taken;
        for (int n : order) {
            TPos &tp = m_tp[n];
            QPair<int, int> key{qRound(tp.x / ColW * 2), tp.row};
            while (taken.contains(key)) { tp.x += ColW; key.first += 2; }
            taken.insert(key);
        }
    }
    double minX = 1e9, mx = -1e9;
    int maxRow = 0;
    for (const SPos &p : m_sp) { minX = qMin(minX, p.x); mx = qMax(mx, p.x); maxRow = qMax(maxRow, p.row); }
    for (const TPos &p : m_tp) { minX = qMin(minX, p.x); mx = qMax(mx, p.x); }
    int loops = 0;
    for (const GTrans &t : m_prog->trans)
        for (int d : t.to) if (m_sp.contains(d) && m_tp.contains(t.num) && m_sp[d].row <= m_tp[t.num].row) ++loops;
    if (manual) minX = qMin(minX, 0.0);                 // origine fixe : les cases ne bougent pas
    m_left = 90 + 26 * loops - minX;
    for (auto it = m_tp.begin(); it != m_tp.end(); ++it) it->y = stepY(it->row) + 105;
    m_size = QSize(int(m_left + mx + 260 + 22 * loops), int(stepY(maxRow) + 140));
    updateGeometry();
    resize(sizeHint());
    update();
}

void GrafcetView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillRect(rect(), Qt::white);
    p.scale(m_zoom, m_zoom);
    // grille légère
    p.setPen(QColor(238, 238, 238));
    const int lw = int(width() / m_zoom) + 1, lh = int(height() / m_zoom) + 1;
    for (int x = 0; x < lw; x += 60) p.drawLine(x, 0, x, lh);
    for (int y = 0; y < lh; y += 60) p.drawLine(0, y, lw, y);

    m_bars.clear();
    const QPen line(QColor(20, 20, 20), 1.6), green(QColor(40, 170, 70), 1.6);
    QFont f = font(); f.setPixelSize(12);
    QFont fs = font(); fs.setPixelSize(11);
    auto SX = [&](double x) { return m_left + x; };
    const double SW = 54;
    // liaison en ligne brisée, sans segment de longueur nulle (qui laissait de petits points)
    auto link = [&](std::initializer_list<QPointF> pts) {
        QPainterPath path;
        bool first = true;
        QPointF last;
        for (const QPointF &q : pts) {
            if (first) { path.moveTo(q); last = q; first = false; continue; }
            if (QLineF(last, q).length() < 0.5) continue;
            path.lineTo(q);
            last = q;
        }
        QPen pen = p.pen();
        pen.setCapStyle(Qt::FlatCap);
        pen.setJoinStyle(Qt::MiterJoin);
        p.save();
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
        p.restore();
    };

    // liaisons et transitions
    int loopLane = 0;
    for (const GTrans &t : m_prog->trans) {
        if (!m_tp.contains(t.num)) continue;
        const TPos tp = m_tp[t.num];
        const double tx = SX(tp.x), ty = tp.y;
        // amont
        if (t.from.size() > 1) {                    // convergence en ET : double trait
            double a = tx, b = tx;
            for (int s : t.from) if (m_sp.contains(s)) { a = qMin(a, SX(m_sp[s].x)); b = qMax(b, SX(m_sp[s].x)); }
            const double yb = ty - 28;
            m_bars << Bar{QRectF(a - 10, yb - 8, b - a + 20, 14), -1, t.num, false, true};
            p.setPen(line);
            for (int s : t.from) if (m_sp.contains(s)) p.drawLine(QPointF(SX(m_sp[s].x), stepY(m_sp[s].row) + SW), QPointF(SX(m_sp[s].x), yb - 3));
            p.drawLine(QPointF(a - 10, yb - 3), QPointF(b + 10, yb - 3));
            p.drawLine(QPointF(a - 10, yb + 2), QPointF(b + 10, yb + 2));
            p.drawLine(QPointF(tx, yb + 2), QPointF(tx, ty));
        } else if (t.from.size() == 1 && m_sp.contains(t.from[0])) {
            const int s = t.from[0];
            const double sx = SX(m_sp[s].x), sy = stepY(m_sp[s].row) + SW;
            int outs = 0;
            double a = sx, b = sx;
            for (const GTrans &o : m_prog->trans)
                if (o.from.contains(s) && m_tp.contains(o.num)) { ++outs; a = qMin(a, SX(m_tp[o.num].x)); b = qMax(b, SX(m_tp[o.num].x)); }
            p.setPen(line);
            if (outs > 1) {                         // divergence en OU : trait simple
                const double yb = sy + 22;
                m_bars << Bar{QRectF(a - 6, yb - 7, b - a + 12, 14), s, -1, true, false};
                p.drawLine(QPointF(sx, sy), QPointF(sx, yb));
                p.setPen(QPen(QColor(20, 20, 20), 3, Qt::SolidLine, Qt::FlatCap));
                if (b - a > 1) p.drawLine(QPointF(a, yb), QPointF(b, yb));
                p.setPen(line);
                p.drawLine(QPointF(tx, yb), QPointF(tx, ty));
            } else {
                link({QPointF(sx, sy), QPointF(sx, ty - 20), QPointF(tx, ty - 20), QPointF(tx, ty)});
            }
        }
        // aval
        QList<int> fwd, back;
        for (int d : t.to) if (m_sp.contains(d)) (m_sp[d].row > tp.row ? fwd : back) << d;
        p.setPen(line);
        if (fwd.size() > 1) {                       // divergence en ET : double trait
            double a = tx, b = tx;
            for (int d : fwd) { a = qMin(a, SX(m_sp[d].x)); b = qMax(b, SX(m_sp[d].x)); }
            const double yb = ty + 28;
            m_bars << Bar{QRectF(a - 10, yb - 8, b - a + 20, 14), -1, t.num, true, true};
            p.drawLine(QPointF(tx, ty), QPointF(tx, yb - 3));
            p.drawLine(QPointF(a - 10, yb - 3), QPointF(b + 10, yb - 3));
            p.drawLine(QPointF(a - 10, yb + 2), QPointF(b + 10, yb + 2));
            for (int d : fwd) p.drawLine(QPointF(SX(m_sp[d].x), yb + 2), QPointF(SX(m_sp[d].x), stepY(m_sp[d].row)));
        } else if (fwd.size() == 1) {
            const int d = fwd[0];
            const double dx = SX(m_sp[d].x), dy = stepY(m_sp[d].row);
            // convergence en OU vers d ?
            int ins = 0;
            double a = dx, b = dx;
            for (const GTrans &o : m_prog->trans)
                if (o.to.contains(d) && m_tp.contains(o.num) && m_tp[o.num].row < m_sp[d].row && o.to.size() == 1) {
                    ++ins; a = qMin(a, SX(m_tp[o.num].x)); b = qMax(b, SX(m_tp[o.num].x));
                }
            if (ins > 1) {
                const double yb = dy - 22;
                m_bars << Bar{QRectF(a - 6, yb - 7, b - a + 12, 14), d, -1, false, false};
                p.drawLine(QPointF(tx, ty), QPointF(tx, yb));
                p.setPen(QPen(QColor(20, 20, 20), 3, Qt::SolidLine, Qt::FlatCap));
                if (b - a > 1) p.drawLine(QPointF(a, yb), QPointF(b, yb));
                p.setPen(line);
                p.drawLine(QPointF(dx, yb), QPointF(dx, dy));
            } else {
                const double ym = (dy - 1 > ty + 30) ? dy - 25 : ty + 15;
                link({QPointF(tx, ty), QPointF(tx, ym), QPointF(dx, ym), QPointF(dx, dy)});
            }
        }
        for (int d : back) {                        // reprise de séquence : renvoi par la gauche, flèche montante
            const double dx = SX(m_sp[d].x), dy = stepY(m_sp[d].row);
            const double lane = m_left - 50 - 26 * loopLane++;
            const double yb = ty + 26, yt = dy - 22;
            p.setPen(green);
            p.drawLine(QPointF(tx, ty), QPointF(tx, yb));
            p.drawLine(QPointF(tx, yb), QPointF(SX(0) + lane - m_left, yb));
            const double lx = SX(0) + lane - m_left;
            p.drawLine(QPointF(lx, yb), QPointF(lx, yt));
            p.drawLine(QPointF(lx, yt), QPointF(dx, yt));
            p.drawLine(QPointF(dx, yt), QPointF(dx, dy));
            const double ym = (yb + yt) / 2;
            p.setBrush(QColor(40, 170, 70));
            p.drawPolygon(QPolygonF() << QPointF(lx, ym - 7) << QPointF(lx - 4.5, ym + 3) << QPointF(lx + 4.5, ym + 3));
            p.setBrush(Qt::NoBrush);
        }
        // barre de transition (rectangle cerclé, comme dans l'atelier logiciel)
        p.setPen(QPen(t.num == m_selTrans ? QColor(0, 120, 215) : QColor(20, 20, 20), t.num == m_selTrans ? 2.4 : 1.6));
        p.setBrush(t.num == m_selTrans ? QColor(205, 225, 250) : Qt::white);
        p.drawRect(QRectF(tx - 26, ty - 5, 52, 10));
        p.setPen(QColor(30, 30, 30));
        p.setFont(fs);
        p.drawText(QRectF(tx + 32, ty - 9, 60, 18), Qt::AlignLeft | Qt::AlignVCenter, QString("Tr%1").arg(t.num));
    }

    // étapes
    for (const GStep &s : m_prog->steps) {
        if (!m_sp.contains(s.num)) continue;
        const double x = SX(m_sp[s.num].x), y = stepY(m_sp[s.num].row);
        const QRectF b(x - SW / 2, y, SW, SW);
        const bool act = m_live && m_live->active.contains(s.num);
        p.setPen(QPen(s.num == m_selStep ? QColor(0, 120, 215) : QColor(20, 20, 20), s.num == m_selStep ? 2.4 : 1.6));
        p.setBrush(act ? QColor(150, 235, 160) : Qt::white);
        p.drawRect(b);
        if (s.initial) { p.setBrush(Qt::NoBrush); p.drawRect(b.adjusted(5, 5, -5, -5)); }
        p.setFont(f);
        p.setPen(Qt::black);
        p.drawText(b, Qt::AlignCenter, QString::number(s.num));
        if (act) { p.setPen(Qt::NoPen); p.setBrush(QColor(20, 140, 50)); p.drawEllipse(QPointF(x, y + SW - 11), 4.5, 4.5); }
        // nom / action de l'étape (toujours affiché ; nom par défaut grisé)
        {
            const bool named = !s.comment.trimmed().isEmpty();
            const QString txt = named ? s.comment : QString("Etape_%1").arg(s.num);
            p.setPen(line);
            p.drawLine(QPointF(x + SW / 2, y + SW / 2), QPointF(x + SW / 2 + 16, y + SW / 2));
            QFontMetrics fm(fs);
            const double w = qMax(80, fm.horizontalAdvance(txt) + 16);
            const QRectF ar(x + SW / 2 + 16, y + SW / 2 - 15, w, 30);
            p.setBrush(act ? QColor(220, 250, 220) : Qt::white);
            p.drawRect(ar);
            p.setFont(fs);
            p.setPen(named ? Qt::black : QColor(150, 150, 150));
            p.drawText(ar, Qt::AlignCenter, txt);
        }
        // poignée du bas (tirer une liaison) et haut de l'étape visée pendant le glisser
        if (!m_live && ((m_hoverHandle == s.num && !m_dragging) || (m_dragging && m_dragMode == 2 && m_pressStep == s.num))) {
            p.setPen(QPen(QColor(40, 170, 70), 1.4));
            p.setBrush(QColor(40, 170, 70, 40));
            p.drawRect(QRectF(b.left(), b.bottom() - 10, b.width(), 12));
        }
        if (m_dragging && m_dragMode == 2 && s.num != m_pressStep && stepAt(m_dragPos) == s.num) {
            p.setPen(QPen(QColor(40, 170, 70), 1.4));
            p.setBrush(QColor(40, 170, 70, 40));
            p.drawRect(QRectF(b.left(), b.top() - 6, b.width(), 12));
        }
        if (m_multi.contains(s.num) && s.num != m_selStep) {
            p.setPen(QPen(QColor(0, 120, 215), 2.4));
            p.setBrush(Qt::NoBrush);
            p.drawRect(b);
        }
    }
    // glisser : case d'arrivée (déplacement) ou flèche verte (nouvelle liaison)
    if (m_dragging && m_pressStep >= 0 && m_sp.contains(m_pressStep)) {
        if (m_dragMode == 1) {
            const QPoint c = cellAt(m_dragPos);
            const QRectF cell(m_left + c.x() * ColW - ColW / 2 + 8, stepY(c.y()) - 20, ColW - 16, RowH - 30);
            const bool ok = cellFree(c.x(), c.y(), m_pressStep);
            p.setPen(QPen(ok ? QColor(40, 170, 70) : QColor(210, 50, 50), 1.6));
            p.setBrush(ok ? QColor(40, 170, 70, 30) : QColor(210, 50, 50, 30));
            p.drawRect(cell);
            p.setPen(QPen(QColor(0, 120, 215), 1.6, Qt::DashLine));
            p.setBrush(Qt::NoBrush);
            p.drawRect(QRectF(m_left + c.x() * ColW - SW / 2, stepY(c.y()), SW, SW));
        } else {
            const SPos sp = m_sp[m_pressStep];
            const QPointF a(SX(sp.x), stepY(sp.row) + SW);
            QPointF b = m_dragPos;
            const int tgt = stepAt(b);
            if (tgt >= 0 && tgt != m_pressStep && m_sp.contains(tgt)) b = QPointF(SX(m_sp[tgt].x), stepY(m_sp[tgt].row));
            p.setPen(QPen(QColor(40, 170, 70), 1.6));
            p.setBrush(QColor(40, 170, 70));
            p.drawLine(a, b);
            const QLineF l(b, a);
            const QPointF u = (l.length() > 0) ? (a - b) / l.length() : QPointF(0, -1);
            const QPointF n(-u.y(), u.x());
            p.drawPolygon(QPolygonF() << b << b + u * 10 + n * 4 << b + u * 10 - n * 4);

        }
    }
}

QPoint GrafcetView::cellAt(const QPointF &p) const
{
    return QPoint(qMax(0, qRound((p.x() - m_left) / ColW)), qMax(0, int(std::floor((p.y() - 30 + 58) / RowH))));
}

int GrafcetView::stepAt(const QPointF &pt) const
{
    for (auto it = m_sp.cbegin(); it != m_sp.cend(); ++it)
        if (QRectF(m_left + it->x - 27, stepY(it->row), 54, 54 + 14).contains(pt)) return it.key();
    return -1;
}

QList<int> GrafcetView::selectedSteps() const
{
    QList<int> l(m_multi.begin(), m_multi.end());
    if (m_selStep >= 0 && !l.contains(m_selStep)) l << m_selStep;
    std::sort(l.begin(), l.end());
    return l;
}

void GrafcetView::freeze()
{
    for (GStep &s : m_prog->steps)
        if (m_sp.contains(s.num)) {
            s.gx = qMax(0, qRound((m_sp[s.num].x + m_left - m_left) / ColW));
            s.gy = m_sp[s.num].row;
        }
    // deux étapes dans la même case (placement automatique décalé) : la seconde se pousse à droite
    QSet<QPair<int, int>> used;
    for (GStep &s : m_prog->steps) {
        while (used.contains({s.gx, s.gy})) ++s.gx;
        used.insert({s.gx, s.gy});
    }
}

bool GrafcetView::cellFree(int gx, int gy, int except) const
{
    for (const GStep &s : m_prog->steps)
        if (s.num != except && s.gx == gx && s.gy == gy) return false;
    return true;
}

void GrafcetView::mouseMoveEvent(QMouseEvent *e)
{
    if (!(e->buttons() & Qt::LeftButton)) {          // survol : poignée du bas d'une étape
        int h = -1;
        for (auto it = m_sp.cbegin(); it != m_sp.cend(); ++it) {
            const QRectF b(m_left + it->x - 27, stepY(it->row), 54, 54);
            if (QRectF(b.left(), b.bottom() - 10, b.width(), 22).contains(zpos(e))) h = it.key();
        }
        if (h != m_hoverHandle) {
            m_hoverHandle = h;
            setCursor(h >= 0 && !m_live ? Qt::CrossCursor : Qt::ArrowCursor);
            update();
        }
        return;
    }
    if (m_pressStep < 0 || m_live) return;
    if (!m_dragging && QLineF(zpos(e), m_pressPos).length() < 6) return;
    m_dragging = true;
    m_dragPos = zpos(e);
    update();
}

void GrafcetView::mouseReleaseEvent(QMouseEvent *e)
{
    if (m_dragging && m_pressStep >= 0) {
        const int from = m_pressStep;
        if (m_dragMode == 2) {
            const int to = stepAt(zpos(e));
            if (to >= 0) emit linkRequested(from, to);
        } else {
            const QPoint c = cellAt(zpos(e));
            emit stepMoved(from, c.x(), c.y());
        }
    }
    m_dragging = false;
    m_pressStep = -1;
    update();
}

void GrafcetView::keyPressEvent(QKeyEvent *e)
{
    if (e->matches(QKeySequence::Copy)) emit keyAction("copy");
    else if (e->matches(QKeySequence::Cut)) emit keyAction("cut");
    else if (e->matches(QKeySequence::Paste)) emit keyAction("paste");
    else if (e->key() == Qt::Key_Delete) emit keyAction("delete");
    else QWidget::keyPressEvent(e);
}

void GrafcetView::mousePressEvent(QMouseEvent *e)
{
    const QPointF pt = zpos(e);
    setFocus();
    m_ctxCell = cellAt(pt);
    if (e->button() == Qt::LeftButton) {
        m_pressStep = -1;
        m_dragging = false;
        for (auto it = m_sp.cbegin(); it != m_sp.cend(); ++it) {
            const double y0 = stepY(it->row);
            const QRectF b(m_left + it->x - 27, y0, 54, 54);
            if (QRectF(b.left(), b.bottom() - 10, b.width(), 22).contains(pt)) { m_pressStep = it.key(); m_dragMode = 2; }
            else if (b.contains(pt)) { m_pressStep = it.key(); m_dragMode = 1; }
        }
        m_pressPos = pt;
        if (e->modifiers() & Qt::ControlModifier) {     // Ctrl + clic : sélection multiple d'étapes
            const int st = stepAt(pt);
            if (st >= 0) {
                if (m_multi.contains(st)) m_multi.remove(st); else m_multi.insert(st);
                if (m_selStep >= 0) m_multi.insert(m_selStep);
                m_selStep = st;
                m_selTrans = -1;
                update();
                emit selectionChanged();
                return;
            }
        } else if (stepAt(pt) < 0 || !m_multi.contains(stepAt(pt))) {
            m_multi.clear();
        }
    }
    m_selStep = m_selTrans = -1;
    for (auto it = m_sp.cbegin(); it != m_sp.cend(); ++it) {
        const QRectF b(m_left + it->x - 27, stepY(it->row), 54, 54);
        if (b.contains(pt)) m_selStep = it.key();
    }
    for (auto it = m_tp.cbegin(); it != m_tp.cend(); ++it) {
        const QRectF b(m_left + it->x - 30, it->y - 12, 90, 24);
        if (b.contains(pt)) m_selTrans = it.key();
    }
    update();
    emit selectionChanged();
}

void GrafcetView::contextMenuEvent(QContextMenuEvent *e)
{
    QMouseEvent fake(QEvent::MouseButtonPress, QPointF(e->pos()), QPointF(e->globalPos()), Qt::RightButton, Qt::RightButton, Qt::NoModifier);
    mousePressEvent(&fake);                           // sélectionne ce qui est sous la souris
    emit contextRequested(m_selStep, m_selTrans, e->globalPos());
}

void GrafcetView::mouseDoubleClickEvent(QMouseEvent *e)
{
    for (const Bar &b : std::as_const(m_bars))      // barre de divergence / convergence : OU ou ET
        if (b.r.contains(zpos(e))) {
            emit barDoubleClicked(b.step, b.trans, b.div, b.isAnd);
            return;
        }
    if (stepAt(zpos(e)) < 0) {
        bool onTrans = false;
        for (auto it = m_tp.cbegin(); it != m_tp.cend(); ++it)
            if (QRectF(m_left + it->x - 30, it->y - 12, 90, 24).contains(zpos(e))) onTrans = true;
        if (!onTrans) {
            const QPoint c = cellAt(zpos(e));
            emit cellDoubleClicked(c.x(), c.y());
            return;
        }
    }
    mousePressEvent(e);
    if (m_selTrans >= 0) emit openTransition(m_selTrans);
    else if (m_selStep >= 0) emit editStep(m_selStep);
}

// =====================================================================================
//  PlcEditorDialog
// =====================================================================================
PlcEditorDialog::PlcEditorDialog(AutomateItem *plc, PlcRuntime *live, QWidget *parent)
    : QDialog(parent), m_plc(plc), m_live(live)
{
    m_prog = plc->program();
    m_nIn = plc->inputs();
    m_nOut = plc->outputs();
    setWindowTitle(QString("%1 - %2%3").arg(plc->ref, plc->title(), live ? QCoreApplication::translate("Plc", "  (visualisation dynamique)") : ""));
    resize(1320, 820);
    setMinimumSize(560, 380);                         // fenêtre réductible : le Grafcet et les réseaux défilent / zooment
    setSizeGripEnabled(true);
    setWindowFlag(Qt::WindowMaximizeButtonHint, true);

    auto *main = new QVBoxLayout(this);
    auto *split = new QSplitter;
    main->addWidget(split, 1);

    // ---- arbre des tâches
    auto *left = new QWidget;
    auto *ll = new QVBoxLayout(left);
    ll->setContentsMargins(0, 0, 0, 0);
    auto *tabs = new QTabWidget;
    m_tree = new QTreeWidget;
    m_tree->setHeaderHidden(true);
    m_tree->setMinimumWidth(240);
    tabs->addTab(m_tree, QCoreApplication::translate("Plc", "Tâches"));
    // onglet Outils, comme dans l'atelier logiciel
    m_tools = new QTreeWidget;
    m_tools->setHeaderHidden(true);
    {
        auto item = [this](QTreeWidgetItem *parent, const QString &text, const QString &key) {
            auto *it = parent ? new QTreeWidgetItem(parent, {text}) : new QTreeWidgetItem(m_tools, {text});
            it->setData(0, Qt::UserRole, key);
            return it;
        };
        auto *io = item(nullptr, QCoreApplication::translate("Plc", "Objets d'E/S"), QString());
        item(io, QCoreApplication::translate("Plc", "Entrées numériques"), "I");
        item(io, QCoreApplication::translate("Plc", "Sorties numériques"), "Q");
        auto *mem = item(nullptr, QCoreApplication::translate("Plc", "Objets mémoire"), QString());
        item(mem, QCoreApplication::translate("Plc", "Bits mémoire (%M)"), "M");
        auto *sw = item(nullptr, QCoreApplication::translate("Plc", "Objets logiciels"), QString());
        item(sw, QCoreApplication::translate("Plc", "Temporisateurs (%TM)"), "TM");
        item(nullptr, QCoreApplication::translate("Plc", "Étapes Grafcet (%X)"), "X");
        item(nullptr, QCoreApplication::translate("Plc", "Liste de symboles"), "SYM");
        m_tools->expandAll();
    }
    tabs->addTab(m_tools, QCoreApplication::translate("Plc", "Outils"));
    ll->addWidget(tabs, 1);
    split->addWidget(left);

    m_stack = new QStackedWidget;
    split->addWidget(m_stack);
    split->setStretchFactor(1, 1);

    // ---- page 0 : mnémoniques
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        l->addWidget(new QLabel(QCoreApplication::translate("Plc", "<b>Table des mnémoniques</b> - donnez un nom aux entrées, sorties et mémoires "
                                "(ex. %I0.12 = DCY « Lancement du système »). Les noms s'utilisent ensuite dans le Ladder.")));
        m_vars = new QTableWidget(0, 3);
        m_vars->setHorizontalHeaderLabels({QCoreApplication::translate("Plc", "Adresse"), QCoreApplication::translate("Plc", "Symbole"), QCoreApplication::translate("Plc", "Commentaire")});
        m_vars->horizontalHeader()->setStretchLastSection(true);
        m_vars->setColumnWidth(0, 110);
        m_vars->setColumnWidth(1, 220);
        m_vars->verticalHeader()->setVisible(false);
        l->addWidget(m_vars, 1);
        auto *hb = new QHBoxLayout;
        auto *add = new QPushButton(QCoreApplication::translate("Plc", "Ajouter une mémoire (%M)"));
        hb->addWidget(add);
        hb->addStretch();
        l->addLayout(hb);
        connect(add, &QPushButton::clicked, this, [this] {
            int n = 0;
            for (int r = 0; r < m_vars->rowCount(); ++r)
                if (m_vars->item(r, 0) && m_vars->item(r, 0)->text().startsWith("%M")) ++n;
            const int r = m_vars->rowCount();
            m_vars->insertRow(r);
            auto *a = new QTableWidgetItem(QString("%M%1").arg(n));
            m_vars->setItem(r, 0, a);
            m_vars->setItem(r, 1, new QTableWidgetItem);
            m_vars->setItem(r, 2, new QTableWidgetItem);
            m_vars->editItem(m_vars->item(r, 1));
        });
        connect(m_vars, &QTableWidget::itemChanged, this, [this] {
            if (m_filling) return;
            readVarTable();
            markModified();
        });
        m_stack->addWidget(w);
        m_vars->setEnabled(!m_live);
    }

    // ---- page 1 : Grafcet
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        auto *tb = new QHBoxLayout;
        auto *addS = new QPushButton(QCoreApplication::translate("Plc", "Ajouter une étape"));
        auto *delS = new QPushButton(QCoreApplication::translate("Plc", "Supprimer l'étape"));
        auto *addT = new QPushButton(QCoreApplication::translate("Plc", "Ajouter une transition"));
        auto *delT = new QPushButton(QCoreApplication::translate("Plc", "Supprimer la transition"));
        auto *edT = new QPushButton(QCoreApplication::translate("Plc", "Réceptivité…"));
        for (QPushButton *b : {addS, delS, addT, delT, edT}) { tb->addWidget(b); b->setEnabled(!m_live); }
        edT->setEnabled(true);
        auto *hint = new QLabel(QCoreApplication::translate("Plc", "  Double-clic dans une case = nouvelle étape ; tirer du bas d'une étape vers une autre = liaison ; "
                                "double-clic sur une barre = OU / ET ; clic droit = réglages."));
        hint->setStyleSheet("QLabel { color: gray; }");
        hint->setWordWrap(true);                      // la fenêtre peut être réduite
        hint->setMinimumWidth(120);
        tb->addWidget(hint, 1);
        l->addLayout(tb);

        auto *sp = new QSplitter;
        m_graf = new GrafcetView(&m_prog);
        m_graf->setLive(m_live);
        auto *sc = new QScrollArea;
        sc->setWidget(m_graf);
        sc->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        sc->setStyleSheet("QScrollArea { background: white; }");
        m_grafScroll = sc;
        sp->addWidget(sc);

        auto *side = new QWidget;
        auto *sl = new QVBoxLayout(side);
        sl->setContentsMargins(0, 0, 0, 0);
        sl->addWidget(new QLabel(QCoreApplication::translate("Plc", "<b>Étapes</b> (N°, initiale, action / commentaire)")));
        m_steps = new QTableWidget(0, 3);
        m_steps->setHorizontalHeaderLabels({"N°", QCoreApplication::translate("Plc", "Initiale"), QCoreApplication::translate("Plc", "Action")});
        m_steps->horizontalHeader()->setStretchLastSection(true);
        m_steps->setColumnWidth(0, 50);
        m_steps->setColumnWidth(1, 60);
        m_steps->verticalHeader()->setVisible(false);
        sl->addWidget(m_steps, 1);
        sl->addWidget(new QLabel(QCoreApplication::translate("Plc", "<b>Transitions</b> (étapes amont → aval ; « 4, 5 » = ET)")));
        m_trs = new QTableWidget(0, 3);
        m_trs->setHorizontalHeaderLabels({"N°", QCoreApplication::translate("Plc", "Amont"), QCoreApplication::translate("Plc", "Aval")});
        m_trs->horizontalHeader()->setStretchLastSection(true);
        m_trs->setColumnWidth(0, 50);
        m_trs->verticalHeader()->setVisible(false);
        sl->addWidget(m_trs, 1);
        sl->addWidget(new QLabel(QCoreApplication::translate("Plc", "Double-cliquez une transition pour écrire sa réceptivité en Ladder.")));
        // tableaux des étapes et transitions : remplacés par le clic droit sur le Grafcet (plus de place)
        side->setParent(w);
        side->hide();
        l->addWidget(sp, 1);
        l->addWidget(zoomBar(true));
        m_steps->setEnabled(!m_live);
        m_trs->setEnabled(!m_live);
        m_stack->addWidget(w);

        connect(addS, &QPushButton::clicked, this, [this] {
            int n = 1;
            for (const GStep &s : m_prog.steps) n = qMax(n, s.num + 1);
            GStep s;
            s.num = n;
            s.initial = m_prog.steps.isEmpty();
            m_prog.steps << s;
            // relie automatiquement la nouvelle étape à la précédente par une transition
            if (m_prog.steps.size() > 1) {
                GTrans t;
                int tn = 1;
                for (const GTrans &o : m_prog.trans) tn = qMax(tn, o.num + 1);
                t.num = tn;
                t.from << m_prog.steps[m_prog.steps.size() - 2].num;
                t.to << n;
                LadderEditor::autoWire(t.cond, true);
                m_prog.trans << t;
            }
            fillStepTables();
            buildTree();
            markModified();
        });
        connect(delS, &QPushButton::clicked, this, [this] {
            const int n = m_graf->selectedStep() >= 0 ? m_graf->selectedStep()
                         : (m_steps->currentRow() >= 0 && m_steps->item(m_steps->currentRow(), 0)
                                ? m_steps->item(m_steps->currentRow(), 0)->text().toInt() : -1);
            if (n < 0) return;
            m_prog.steps.erase(std::remove_if(m_prog.steps.begin(), m_prog.steps.end(), [n](const GStep &s) { return s.num == n; }), m_prog.steps.end());
            for (GTrans &t : m_prog.trans) { t.from.removeAll(n); t.to.removeAll(n); }
            fillStepTables();
            buildTree();
            markModified();
        });
        connect(addT, &QPushButton::clicked, this, [this] {
            GTrans t;
            int tn = 1;
            for (const GTrans &o : m_prog.trans) tn = qMax(tn, o.num + 1);
            t.num = tn;
            if (m_graf->selectedStep() >= 0) t.from << m_graf->selectedStep();
            LadderEditor::autoWire(t.cond, true);
            m_prog.trans << t;
            fillStepTables();
            buildTree();
            markModified();
            m_trs->setCurrentCell(m_trs->rowCount() - 1, 2);
            m_trs->editItem(m_trs->item(m_trs->rowCount() - 1, 2));
        });
        connect(delT, &QPushButton::clicked, this, [this] {
            const int n = m_graf->selectedTrans() >= 0 ? m_graf->selectedTrans()
                         : (m_trs->currentRow() >= 0 && m_trs->item(m_trs->currentRow(), 0)
                                ? m_trs->item(m_trs->currentRow(), 0)->text().toInt() : -1);
            if (n < 0) return;
            m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [n](const GTrans &t) { return t.num == n; }), m_prog.trans.end());
            fillStepTables();
            buildTree();
            markModified();
        });
        connect(edT, &QPushButton::clicked, this, [this] {
            int n = m_graf->selectedTrans();
            if (n < 0 && m_trs->currentRow() >= 0 && m_trs->item(m_trs->currentRow(), 0))
                n = m_trs->item(m_trs->currentRow(), 0)->text().toInt();
            if (n >= 0) showTransition(n);
        });
        connect(m_graf, &GrafcetView::openTransition, this, [this](int n) { showTransition(n); });
        connect(m_graf, &GrafcetView::stepMoved, this, [this](int num, int gx, int gy) {
            if (m_live) return;
            m_graf->freeze();
            if (!m_graf->cellFree(gx, gy, num)) return;
            const QList<int> group = m_graf->selectedSteps().contains(num) ? m_graf->selectedSteps() : QList<int>{num};
            GStep *ref = m_prog.step(num);
            if (!ref) return;
            const int dx = gx - ref->gx, dy = gy - ref->gy;
            // plusieurs étapes sélectionnées : elles bougent ensemble si toutes leurs cases d'arrivée sont libres
            for (int n : group) {
                const GStep *s = m_prog.step(n);
                if (!s || s->gx + dx < 0 || s->gy + dy < 0) return;
                for (const GStep &o : m_prog.steps)
                    if (!group.contains(o.num) && o.gx == s->gx + dx && o.gy == s->gy + dy) return;
            }
            for (int n : group) if (GStep *s = m_prog.step(n)) { s->gx += dx; s->gy += dy; }
            grafChanged();
        });
        connect(m_graf, &GrafcetView::linkRequested, this, [this](int from, int to) {
            if (m_live) return;
            for (const GTrans &t : m_prog.trans)
                if (t.from == QList<int>{from} && t.to == QList<int>{to}) return;   // déjà reliées
            m_graf->freeze();
            addTrans({from}, {to});
            grafChanged();
        });
        connect(m_graf, &GrafcetView::cellDoubleClicked, this, [this](int gx, int gy) {
            if (m_live) return;
            m_graf->freeze();
            if (!m_graf->cellFree(gx, gy)) return;
            const int n = addStep(m_prog.steps.isEmpty());
            if (GStep *s = m_prog.step(n)) { s->gx = gx; s->gy = gy; }
            grafChanged();
        });
        connect(m_graf, &GrafcetView::barDoubleClicked, this, [this](int step, int tnum, bool div, bool isAnd) {
            if (m_live) return;
            const QStringList kinds{QCoreApplication::translate("Plc", "OU  (barre simple : une seule branche active)"), QCoreApplication::translate("Plc", "ET  (double barre : toutes les branches en même temps)")};
            bool ok = false;
            const QString c = QInputDialog::getItem(this, div ? QCoreApplication::translate("Plc", "Divergence") : QCoreApplication::translate("Plc", "Convergence"),
                                                    div ? QCoreApplication::translate("Plc", "Type de divergence :") : QCoreApplication::translate("Plc", "Type de convergence :"), kinds, isAnd ? 1 : 0, false, &ok);
            if (!ok) return;
            const bool wantAnd = c == kinds[1];
            if (wantAnd == isAnd) return;
            if (div && !isAnd) {                      // OU -> ET : une transition vers toutes les étapes
                QList<int> outs, targets;
                LdRung cond;
                bool first = true;
                for (const GTrans &t : m_prog.trans)
                    if (t.from == QList<int>{step}) {
                        outs << t.num;
                        for (int d : t.to) if (!targets.contains(d)) targets << d;
                        if (first) { cond = t.cond; first = false; }
                    }
                if (outs.size() < 2) return;
                for (int n : outs) m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [n](const GTrans &t) { return t.num == n; }), m_prog.trans.end());
                const int tn = addTrans({step}, targets);
                if (GTrans *t = trans(tn)) t->cond = cond;
            } else if (div && isAnd) {                // ET -> OU : une transition par branche
                GTrans *t = trans(tnum);
                if (!t) return;
                const GTrans old = *t;
                m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [tnum](const GTrans &x) { return x.num == tnum; }), m_prog.trans.end());
                for (int d : old.to) { const int tn = addTrans(old.from, {d}); if (GTrans *x = trans(tn)) x->cond = old.cond; }
            } else if (!div && !isAnd) {              // convergence OU -> ET : une transition depuis toutes les étapes
                QList<int> ins, sources;
                LdRung cond;
                bool first = true;
                for (const GTrans &t : m_prog.trans)
                    if (t.to == QList<int>{step}) {
                        ins << t.num;
                        for (int f : t.from) if (!sources.contains(f)) sources << f;
                        if (first) { cond = t.cond; first = false; }
                    }
                if (ins.size() < 2) return;
                for (int n : ins) m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [n](const GTrans &t) { return t.num == n; }), m_prog.trans.end());
                const int tn = addTrans(sources, {step});
                if (GTrans *t = trans(tn)) t->cond = cond;
            } else {                                  // convergence ET -> OU : une transition par étape amont
                GTrans *t = trans(tnum);
                if (!t) return;
                const GTrans old = *t;
                m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [tnum](const GTrans &x) { return x.num == tnum; }), m_prog.trans.end());
                for (int f : old.from) { const int tn = addTrans({f}, old.to); if (GTrans *x = trans(tn)) x->cond = old.cond; }
            }
            grafChanged();
        });
        connect(m_graf, &GrafcetView::keyAction, this, [this](const QString &k) {
            if (m_live) return;
            if (k == "copy") copySteps(false);
            else if (k == "cut") copySteps(true);
            else if (k == "paste") pasteSteps(m_graf->contextCell());
            else if (k == "delete") {
                if (m_graf->selectedTrans() >= 0) deleteTrans(m_graf->selectedTrans());
                else for (int n : m_graf->selectedSteps()) deleteStep(n);
            }
        });
        connect(m_graf, &GrafcetView::contextRequested, this, [this](int st, int tr, const QPoint &gp) {
            if (tr >= 0) transMenu(tr, gp);
            else if (st >= 0) stepMenu(st, gp);
            else emptyMenu(gp);
        });
        connect(m_graf, &GrafcetView::editStep, this, [this](int n) {
            if (m_live) return;
            editStepDialog(n);
            return;
            GStep *s = m_prog.step(n);
            if (!s) return;
            bool ok = false;
            const QString t = QInputDialog::getText(this, QString(QCoreApplication::translate("Plc", "Étape %1")).arg(n), QCoreApplication::translate("Plc", "Action / commentaire :"),
                                                    QLineEdit::Normal, s->comment, &ok);
            if (!ok) return;
            s->comment = t;
            fillStepTables();
            buildTree();
            markModified();
        });
        connect(m_steps, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *it) {
            if (m_filling) return;
            const int r = it->row();
            if (r < 0 || r >= m_prog.steps.size()) return;
            GStep &s = m_prog.steps[r];
            const int old = s.num;
            if (it->column() == 0) {
                const int nn = it->text().toInt();
                if (nn > 0 && !m_prog.step(nn)) {
                    s.num = nn;
                    for (GTrans &t : m_prog.trans) {
                        for (int &x : t.from) if (x == old) x = nn;
                        for (int &x : t.to) if (x == old) x = nn;
                    }
                }
            } else if (it->column() == 1) {
                s.initial = it->checkState() == Qt::Checked;
            } else {
                s.comment = it->text();
            }
            QTimer::singleShot(0, this, [this] { fillStepTables(); buildTree(); });
            markModified();
        });
        connect(m_trs, &QTableWidget::itemChanged, this, [this](QTableWidgetItem *it) {
            if (m_filling) return;
            const int r = it->row();
            if (r < 0 || r >= m_prog.trans.size()) return;
            GTrans &t = m_prog.trans[r];
            if (it->column() == 0) { const int nn = it->text().toInt(); if (nn > 0) t.num = nn; }
            else if (it->column() == 1) t.from = parseSteps(it->text());
            else t.to = parseSteps(it->text());
            QTimer::singleShot(0, this, [this] { fillStepTables(); buildTree(); });
            markModified();
        });
    }

    // barre d'outils Ladder (commune aux pages 2 et 3), présentée comme celle de l'atelier logiciel
    auto makeTools = [this](bool transition) {
        auto *tb = new QToolBar;
        tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
        tb->setIconSize(QSize(30, 22));
        tb->setStyleSheet("QToolBar { spacing: 3px; }"
                          "QToolButton { background: rgb(236,236,236); border: 1px solid rgb(170,170,170); border-radius: 4px; padding: 2px; }"
                          "QToolButton:hover { border: 1px solid rgb(60,180,80); }"
                          "QToolButton:checked { background: rgb(190,215,250); border: 1px solid rgb(0,120,215); }"
                          "QToolButton:disabled { background: rgb(215,215,215); }");
        auto add = [&](const QString &icon, const QString &tip, std::function<void(LadderEditor *)> fn, const QKeySequence &ks = QKeySequence()) {
            QAction *a = tb->addAction(ldIcon(icon), tip);
            a->setToolTip(ks.isEmpty() ? tip : QString("%1 (%2)").arg(tip, ks.toString(QKeySequence::NativeText)));
            a->setEnabled(!m_live);
            if (!ks.isEmpty()) { a->setShortcut(ks); a->setShortcutContext(Qt::WidgetWithChildrenShortcut); }
            connect(a, &QAction::triggered, this, [this, fn] { if (m_current) fn(m_current); });
            return a;
        };
        if (!transition) {
            auto rungAct = [&](const QString &icon, const QString &tip, std::function<void()> fn, const QKeySequence &ks = QKeySequence()) {
                QAction *a = tb->addAction(ldIcon(icon), tip);
                a->setToolTip(ks.isEmpty() ? tip : QString("%1 (%2)").arg(tip, ks.toString(QKeySequence::NativeText)));
                a->setEnabled(!m_live);
                if (!ks.isEmpty()) { a->setShortcut(ks); a->setShortcutContext(Qt::WidgetWithChildrenShortcut); }
                connect(a, &QAction::triggered, this, fn);
            };
            rungAct("rung_add", QCoreApplication::translate("Plc", "Ajouter un nouveau réseau"), [this] { insertRung(int(m_prog.rungs.size())); }, QKeySequence("Ctrl+R"));
            rungAct("rung_ins", QCoreApplication::translate("Plc", "Insérer un réseau avant le réseau sélectionné"), [this] { insertRung(qMax(0, currentRungIndex())); });
            rungAct("rung_del", QCoreApplication::translate("Plc", "Supprimer le réseau sélectionné"), [this] {
                const int i = currentRungIndex();
                if (i < 0 || i >= m_prog.rungs.size()) return;
                if (QMessageBox::question(this, "Voltix", QString(QCoreApplication::translate("Plc", "Supprimer le réseau %1 ?")).arg(m_prog.rungs[i].name)) != QMessageBox::Yes) return;
                m_prog.rungs.removeAt(i);
                showLadder();
                buildTree();
                markModified();
            });
            rungAct("rung_copy", QCoreApplication::translate("Plc", "Copier le réseau sélectionné"), [this] { copyRung(); }, QKeySequence("Ctrl+Shift+C"));
            rungAct("rung_paste", QCoreApplication::translate("Plc", "Coller le réseau copié après le réseau sélectionné"), [this] { pasteRung(); }, QKeySequence("Ctrl+Shift+V"));
            tb->addSeparator();
        }
        // presse-papiers des cases
        add("cut", QCoreApplication::translate("Plc", "Couper les cases sélectionnées"), [](LadderEditor *e) { e->cutSel(); });
        add("copy", QCoreApplication::translate("Plc", "Copier les cases sélectionnées (glisser ou Maj + clic pour en sélectionner plusieurs)"), [](LadderEditor *e) { e->copySel(); });
        add("paste", QCoreApplication::translate("Plc", "Coller à partir de la case sélectionnée"), [](LadderEditor *e) { e->pasteSel(); });
        tb->addSeparator();
        // outils : sélection, crayon, gomme (exclusifs, communs à tous les réseaux)
        auto *grp = new QActionGroup(tb);
        auto tool = [&](const QString &icon, const QString &tip, int t, const QKeySequence &ks) {
            QAction *a = tb->addAction(ldIcon(icon), tip);
            a->setCheckable(true);
            a->setChecked(LadderEditor::s_tool == t);
            a->setToolTip(QString("%1 (%2)").arg(tip, ks.toString(QKeySequence::NativeText)));
            a->setShortcut(ks);
            a->setShortcutContext(Qt::WidgetWithChildrenShortcut);
            a->setEnabled(!m_live);
            grp->addAction(a);
            connect(a, &QAction::triggered, this, [this, t] {
                LadderEditor::s_tool = t;
                for (LadderEditor *e : std::as_const(m_rungEds)) e->applyToolCursor();
                if (m_trEditor) m_trEditor->applyToolCursor();
            });
        };
        tool("select", QCoreApplication::translate("Plc", "Sélection"), LadderEditor::ToolSelect, QKeySequence(Qt::Key_Escape));
        tool("pencil", QCoreApplication::translate("Plc", "Dessiner une ligne avec la souris (clic sur le bord droit d'une case = liaison verticale) "
                       "ou au clavier avec Ctrl + flèches"), LadderEditor::ToolPencil, QKeySequence(Qt::Key_F3));
        tool("eraser", QCoreApplication::translate("Plc", "Gomme : efface l'élément ou la liaison cliqués"), LadderEditor::ToolEraser, QKeySequence(Qt::Key_F4));
        tb->addSeparator();
        add("no", QCoreApplication::translate("Plc", "Contact à fermeture (NO)"), [](LadderEditor *e) { e->place(LdNO); }, QKeySequence(Qt::Key_F5));
        add("nc", QCoreApplication::translate("Plc", "Contact à ouverture (NC)"), [](LadderEditor *e) { e->place(LdNC); }, QKeySequence(Qt::SHIFT | Qt::Key_F5));
        add("p", QCoreApplication::translate("Plc", "Contact front montant (P)"), [](LadderEditor *e) { e->place(LdRise); }, QKeySequence(Qt::Key_F6));
        add("n", QCoreApplication::translate("Plc", "Contact front descendant (N)"), [](LadderEditor *e) { e->place(LdFall); }, QKeySequence(Qt::SHIFT | Qt::Key_F6));
        if (!transition) {
            tb->addSeparator();
            add("ton", QCoreApplication::translate("Plc", "Bloc temporisateur TON (%TMn, sortie %TMn.Q)"), [](LadderEditor *e) { e->place(LdTon); });
            tb->addSeparator();
            add("coil", QCoreApplication::translate("Plc", "Bobine"), [](LadderEditor *e) { e->place(LdCoil); }, QKeySequence(Qt::Key_F7));
            add("coilneg", QCoreApplication::translate("Plc", "Bobine inverse"), [](LadderEditor *e) { e->place(LdCoilNeg); }, QKeySequence(Qt::SHIFT | Qt::Key_F7));
            add("set", QCoreApplication::translate("Plc", "Bobine Set (mise à 1)"), [](LadderEditor *e) { e->place(LdSet); }, QKeySequence(Qt::Key_F8));
            add("reset", QCoreApplication::translate("Plc", "Bobine Reset (mise à 0)"), [](LadderEditor *e) { e->place(LdReset); }, QKeySequence(Qt::SHIFT | Qt::Key_F8));
        }
        tb->addSeparator();
        add("vlink", QCoreApplication::translate("Plc", "Liaison verticale : relie la case sélectionnée à la ligne du dessous (branche parallèle, OU)"),
            [](LadderEditor *e) { e->toggleLink(); });
        add("row_add", QCoreApplication::translate("Plc", "Ajouter une ligne (branche parallèle)"), [](LadderEditor *e) { e->addRow(); });
        add("row_del", QCoreApplication::translate("Plc", "Supprimer la dernière ligne"), [](LadderEditor *e) { e->removeRow(); });
        add("clear", QCoreApplication::translate("Plc", "Effacer la case sélectionnée (Suppr)"), [](LadderEditor *e) { e->clearCell(); });
        return tb;
    };

    // ---- page 2 : réceptivité d'une transition
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        m_trTitle = new QLabel;
        QFont tf = m_trTitle->font();
        tf.setPointSize(tf.pointSize() + 3);
        tf.setBold(true);
        m_trTitle->setFont(tf);
        l->addWidget(m_trTitle);
        l->addWidget(new QLabel(QCoreApplication::translate("Plc", "Réceptivité : contacts en série = ET, branches en parallèle = OU. "
                                "La transition est franchie quand le courant arrive sur ENDT et que les étapes amont sont actives.")));
        {
            QToolBar *tbar = makeTools(true);
            l->addWidget(tbar);
            w->addActions(tbar->actions());              // raccourcis actifs dans toute la page
        }
        static LdRung dummy;
        m_trEditor = new LadderEditor(&m_prog, &dummy, true);
        bindLadder(m_trEditor);
        auto *sc = new QScrollArea;
        sc->setWidget(m_trEditor);
        sc->setAlignment(Qt::AlignLeft | Qt::AlignTop);
        l->addWidget(sc, 1);
        auto *back = new QPushButton(QCoreApplication::translate("Plc", "← Retour au Grafcet"));
        connect(back, &QPushButton::clicked, this, [this] { showGrafcet(); });
        auto *hb = new QHBoxLayout;
        hb->addWidget(back);
        hb->addStretch();
        hb->addWidget(zoomBar(false));
        l->addLayout(hb);
        m_stack->addWidget(w);
    }

    // ---- page 3 : POU Ladder
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        {
            auto *info = new QLabel(QCoreApplication::translate("Plc", "<b>Réseaux Ladder</b> - exécutés à chaque cycle après le Grafcet. Les étapes se lisent "
                                    "avec des contacts %Xn (ex. %X3 active la sortie de l'étape 3). Ctrl + molette : zoom."));
            info->setWordWrap(true);
            info->setMinimumWidth(120);
            l->addWidget(info);
        }
        {
            QToolBar *tbar = makeTools(false);
            l->addWidget(tbar);
            w->addActions(tbar->actions());
        }
        m_rungHost = new QWidget;
        m_rungLay = new QVBoxLayout(m_rungHost);
        m_rungLay->setAlignment(Qt::AlignTop);
        auto *sc = new QScrollArea;
        sc->setWidget(m_rungHost);
        sc->setWidgetResizable(true);
        l->addWidget(sc, 1);
        auto *hb = new QHBoxLayout;
        auto *addR = new QPushButton(QCoreApplication::translate("Plc", "Ajouter un réseau"));
        addR->setEnabled(!m_live);
        hb->addWidget(addR);
        hb->addStretch();
        hb->addWidget(zoomBar(false));
        l->addLayout(hb);
        connect(addR, &QPushButton::clicked, this, [this] {
            LdRung r;
            r.name = QString("Rung%1").arg(m_prog.rungs.size());
            m_prog.rungs << r;
            showLadder();
            buildTree();
            markModified();
        });
        m_stack->addWidget(w);
    }

    // ---- page 4 : propriétés des objets (entrées, sorties, mémoires...)
    {
        auto *w = new QWidget;
        auto *l = new QVBoxLayout(w);
        m_ioTitle = new QLabel;
        QFont tf = m_ioTitle->font();
        tf.setPointSize(tf.pointSize() + 2);
        tf.setBold(true);
        m_ioTitle->setFont(tf);
        l->addWidget(m_ioTitle);
        m_io = new QTableWidget(0, 4);
        m_io->setHorizontalHeaderLabels({QCoreApplication::translate("Plc", "Utilisé"), QCoreApplication::translate("Plc", "Adresse"), QCoreApplication::translate("Plc", "Symbole"), QCoreApplication::translate("Plc", "Commentaire")});
        m_io->horizontalHeader()->setStretchLastSection(true);
        m_io->setColumnWidth(0, 70);
        m_io->setColumnWidth(1, 110);
        m_io->setColumnWidth(2, 260);
        m_io->verticalHeader()->setVisible(false);
        m_io->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
        l->addWidget(m_io, 1);
        auto *hb = new QHBoxLayout;
        auto *note = new QLabel(QCoreApplication::translate("Plc", "Double-cliquez une case Symbole ou Commentaire pour la modifier. "
                                "« Utilisé » : l'adresse apparaît dans le Grafcet ou le Ladder."));
        note->setWordWrap(true);
        note->setMinimumWidth(120);
        note->setStyleSheet("QLabel { color: gray; }");
        hb->addWidget(note, 1);
        auto *apply = new QPushButton(QCoreApplication::translate("Plc", "Appliquer"));
        auto *cancel = new QPushButton(QCoreApplication::translate("Plc", "Annuler"));
        apply->setEnabled(!m_live);
        cancel->setEnabled(!m_live);
        hb->addWidget(apply);
        hb->addWidget(cancel);
        l->addLayout(hb);
        connect(apply, &QPushButton::clicked, this, [this] { applyIo(); });
        connect(cancel, &QPushButton::clicked, this, [this] { fillIo(); });
        m_stack->addWidget(w);
        connect(m_tools, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *it) {
            const QString k = it->data(0, Qt::UserRole).toString();
            if (!k.isEmpty()) showIo(k);
        });
    }

    // ---- boutons
    auto *bb = new QDialogButtonBox(m_live ? QDialogButtonBox::Close : (QDialogButtonBox::Ok | QDialogButtonBox::Cancel));
    connect(bb, &QDialogButtonBox::accepted, this, [this] { readVarTable(); accept(); });
    connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
    if (m_live) {
        auto *note = new QLabel(QCoreApplication::translate("Plc", "Visualisation dynamique : étapes actives et contacts passants en vert. "
                                "Arrêtez la simulation pour modifier le programme."));
        main->addWidget(note);
    }
    main->addWidget(bb);

    connect(m_tree, &QTreeWidget::itemClicked, this, [this](QTreeWidgetItem *it) {
        const QString k = it->data(0, Qt::UserRole).toString();
        if (k == "vars") showVars();
        else if (k == "graf" || k.startsWith("step:") || k == "trs") showGrafcet();
        else if (k.startsWith("tr:")) showTransition(k.mid(3).toInt());
        else if (k == "ladder" || k.startsWith("rung:")) showLadder();
    });

    fillVarTable();
    fillStepTables();
    buildTree();
    showLadder();
    if (m_prog.hasGrafcet()) showGrafcet();

    if (m_live) {
        m_refresh = new QTimer(this);
        connect(m_refresh, &QTimer::timeout, this, [this] {
            m_graf->update();
            for (LadderEditor *e : std::as_const(m_rungEds)) e->update();
            m_trEditor->update();
        });
        m_refresh->start(150);
    }
}

GTrans *PlcEditorDialog::trans(int num)
{
    for (GTrans &t : m_prog.trans) if (t.num == num) return &t;
    return nullptr;
}

void PlcEditorDialog::markModified()
{
    m_modified = true;
    if (m_graf) m_graf->relayout();
}

QStringList PlcEditorDialog::variables() const
{
    QStringList l;
    for (const PlcVar &v : m_prog.vars)
        if (!v.sym.isEmpty()) l << v.sym;
    for (int i = 0; i < m_nIn; ++i) l << QString("%I0.%1").arg(i);
    for (int j = 0; j < m_nOut; ++j) l << QString("%Q0.%1").arg(j);
    for (const GStep &s : m_prog.steps) l << QString("%X%1").arg(s.num);
    for (int i = 0; i < 8; ++i) l << QString("%TM%1.Q").arg(i);
    for (int i = 0; i < 16; ++i) l << QString("%M%1").arg(i);
    return l;
}

void PlcEditorDialog::bindLadder(LadderEditor *ed)
{
    ed->variableList = [this] { return variables(); };
    ed->setLive(m_live);
    connect(ed, &LadderEditor::edited, this, [this, ed] { markModified(); ed->resize(ed->sizeHint()); });
    connect(ed, &LadderEditor::focused, this, [this](LadderEditor *e) { m_current = e; });
    connect(ed, &LadderEditor::contextRequested, this, [this](LadderEditor *e, const QPoint &gp) { ladderMenu(e, gp); });
    connect(ed, &LadderEditor::zoomRequested, this, [this](double z) { setLadderZoom(z); });
}

void PlcEditorDialog::fillVarTable()
{
    m_filling = true;
    m_vars->setRowCount(0);
    QStringList addrs;
    for (int i = 0; i < m_nIn; ++i) addrs << QString("%I0.%1").arg(i);
    for (int j = 0; j < m_nOut; ++j) addrs << QString("%Q0.%1").arg(j);
    for (const PlcVar &v : m_prog.vars)
        if (!addrs.contains(v.addr, Qt::CaseInsensitive)) addrs << v.addr;
    for (const QString &a : addrs) {
        const int r = m_vars->rowCount();
        m_vars->insertRow(r);
        auto *ia = new QTableWidgetItem(a);
        ia->setFlags(ia->flags() & ~Qt::ItemIsEditable);
        m_vars->setItem(r, 0, ia);
        QString sym, com;
        for (const PlcVar &v : m_prog.vars)
            if (v.addr.compare(a, Qt::CaseInsensitive) == 0) { sym = v.sym; com = v.comment; }
        m_vars->setItem(r, 1, new QTableWidgetItem(sym));
        m_vars->setItem(r, 2, new QTableWidgetItem(com));
    }
    m_filling = false;
}

void PlcEditorDialog::readVarTable()
{
    QList<PlcVar> vs;
    for (int r = 0; r < m_vars->rowCount(); ++r) {
        PlcVar v;
        v.addr = m_vars->item(r, 0) ? m_vars->item(r, 0)->text().trimmed().toUpper() : QString();
        v.sym = m_vars->item(r, 1) ? m_vars->item(r, 1)->text().trimmed() : QString();
        v.comment = m_vars->item(r, 2) ? m_vars->item(r, 2)->text().trimmed() : QString();
        if (!v.addr.isEmpty() && (!v.sym.isEmpty() || !v.comment.isEmpty())) vs << v;
    }
    m_prog.vars = vs;
}

void PlcEditorDialog::fillStepTables()
{
    m_filling = true;
    m_steps->setRowCount(0);
    for (const GStep &s : m_prog.steps) {
        const int r = m_steps->rowCount();
        m_steps->insertRow(r);
        m_steps->setItem(r, 0, new QTableWidgetItem(QString::number(s.num)));
        auto *ci = new QTableWidgetItem;
        ci->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
        ci->setCheckState(s.initial ? Qt::Checked : Qt::Unchecked);
        m_steps->setItem(r, 1, ci);
        m_steps->setItem(r, 2, new QTableWidgetItem(s.comment));
    }
    m_trs->setRowCount(0);
    for (const GTrans &t : m_prog.trans) {
        const int r = m_trs->rowCount();
        m_trs->insertRow(r);
        m_trs->setItem(r, 0, new QTableWidgetItem(QString::number(t.num)));
        m_trs->setItem(r, 1, new QTableWidgetItem(joinSteps(t.from)));
        m_trs->setItem(r, 2, new QTableWidgetItem(joinSteps(t.to)));
    }
    m_filling = false;
    m_graf->relayout();
}

void PlcEditorDialog::buildTree()
{
    m_tree->clear();
    auto *beh = new QTreeWidgetItem(m_tree, {QCoreApplication::translate("Plc", "Mnémoniques (variables)")});
    beh->setData(0, Qt::UserRole, "vars");
    auto *master = new QTreeWidgetItem(m_tree, {QCoreApplication::translate("Plc", "Tâche maître")});
    master->setFlags(Qt::ItemIsEnabled);
    auto *g = new QTreeWidgetItem(master, {QString("1 - %1").arg(m_prog.grafcetName)});
    g->setData(0, Qt::UserRole, "graf");
    QList<GStep> st = m_prog.steps;
    std::sort(st.begin(), st.end(), [](const GStep &a, const GStep &b) { return a.num < b.num; });
    for (const GStep &s : st) {
        auto *it = new QTreeWidgetItem(g, {QString(QCoreApplication::translate("Plc", "Étape %1%2")).arg(s.num).arg(s.comment.isEmpty() ? QString() : " - " + s.comment)});
        it->setData(0, Qt::UserRole, QString(QString("step:%1")).arg(s.num));
        if (s.initial) { QFont f = it->font(0); f.setBold(true); it->setFont(0, f); }
    }
    auto *trs = new QTreeWidgetItem(g, {QCoreApplication::translate("Plc", "Transitions")});
    trs->setData(0, Qt::UserRole, "trs");
    QList<GTrans> tl = m_prog.trans;
    std::sort(tl.begin(), tl.end(), [](const GTrans &a, const GTrans &b) { return a.num < b.num; });
    for (const GTrans &t : tl) {
        auto *it = new QTreeWidgetItem(trs, {QString("Tr%1   (%2 → %3)").arg(t.num).arg(joinSteps(t.from), joinSteps(t.to))});
        it->setData(0, Qt::UserRole, QString("tr:%1").arg(t.num));
    }
    auto *ld = new QTreeWidgetItem(master, {QString("2 - %1").arg(m_prog.ladderName)});
    ld->setData(0, Qt::UserRole, "ladder");
    for (int i = 0; i < m_prog.rungs.size(); ++i) {
        auto *it = new QTreeWidgetItem(ld, {m_prog.rungs[i].name.isEmpty() ? QString("Rung%1").arg(i) : m_prog.rungs[i].name});
        it->setData(0, Qt::UserRole, QString(QString("rung:%1")).arg(i));
    }
    m_tree->expandAll();
}

void PlcEditorDialog::showVars() { m_stack->setCurrentIndex(0); }

void PlcEditorDialog::showGrafcet()
{
    m_graf->relayout();
    m_stack->setCurrentIndex(1);
}

void PlcEditorDialog::showTransition(int num)
{
    GTrans *t = trans(num);
    if (!t) return;
    m_trNum = num;
    LadderEditor::autoWire(t->cond, true);
    m_trEditor->setRung(&t->cond);
    m_trEditor->resize(m_trEditor->sizeHint());
    m_trTitle->setText(QString(QCoreApplication::translate("Plc", "Tr%1   -   étape(s) %2  →  %3")).arg(num).arg(joinSteps(t->from), joinSteps(t->to)));
    m_current = m_trEditor;
    m_stack->setCurrentIndex(2);
    m_trEditor->setFocus();
}

void PlcEditorDialog::showLadder()
{
    // reconstruit la liste des réseaux (les pointeurs vers m_prog.rungs restent valides tant que la liste ne change pas)
    while (QLayoutItem *it = m_rungLay->takeAt(0)) {
        if (QWidget *w = it->widget()) w->deleteLater();
        delete it;
    }
    m_rungEds.clear();
    for (int i = 0; i < m_prog.rungs.size(); ++i) {
        LdRung &r = m_prog.rungs[i];
        if (r.name.isEmpty()) r.name = QString("Rung%1").arg(i);
        auto *box = new QWidget;
        auto *bl = new QVBoxLayout(box);
        bl->setContentsMargins(0, 6, 0, 6);
        auto *head = new QHBoxLayout;
        auto *name = new QLabel(QString("<b>LD  %1</b>").arg(r.name));
        name->setStyleSheet("QLabel { background: rgb(60,205,95); color: black; padding: 4px 10px; }");
        head->addWidget(name);
        auto *com = new QLineEdit(r.comment);
        com->setPlaceholderText(QCoreApplication::translate("Plc", "Commentaire"));
        com->setReadOnly(m_live);
        head->addWidget(com, 1);
        auto *up = new QToolButton; up->setText("▲"); up->setToolTip(QCoreApplication::translate("Plc", "Monter le réseau"));
        auto *dn = new QToolButton; dn->setText("▼"); dn->setToolTip(QCoreApplication::translate("Plc", "Descendre le réseau"));
        auto *del = new QToolButton; del->setText("✕"); del->setToolTip(QCoreApplication::translate("Plc", "Supprimer le réseau"));
        for (QToolButton *b : {up, dn, del}) { b->setEnabled(!m_live); head->addWidget(b); }
        bl->addLayout(head);
        auto *ed = new LadderEditor(&m_prog, &r, false);
        bindLadder(ed);
        bl->addWidget(ed);
        m_rungLay->addWidget(box);
        m_rungEds << ed;
        connect(com, &QLineEdit::textEdited, this, [this, i](const QString &t) {
            if (i < m_prog.rungs.size()) { m_prog.rungs[i].comment = t; m_modified = true; }
        });
        connect(up, &QToolButton::clicked, this, [this, i] {
            if (i <= 0) return;
            m_prog.rungs.swapItemsAt(i, i - 1);
            QTimer::singleShot(0, this, [this] { showLadder(); buildTree(); });
            m_modified = true;
        });
        connect(dn, &QToolButton::clicked, this, [this, i] {
            if (i + 1 >= m_prog.rungs.size()) return;
            m_prog.rungs.swapItemsAt(i, i + 1);
            QTimer::singleShot(0, this, [this] { showLadder(); buildTree(); });
            m_modified = true;
        });
        connect(del, &QToolButton::clicked, this, [this, i] {
            if (QMessageBox::question(this, "Voltix", QCoreApplication::translate("Plc", "Supprimer ce réseau ?")) != QMessageBox::Yes) return;
            m_prog.rungs.removeAt(i);
            QTimer::singleShot(0, this, [this] { showLadder(); buildTree(); });
            m_modified = true;
        });
    }
    if (!m_rungEds.isEmpty()) m_current = m_rungEds.first();
    m_stack->setCurrentIndex(3);
}

// =====================================================================================
//  Grafcet : clic droit sur une étape ou une transition
// =====================================================================================
void PlcEditorDialog::grafChanged()
{
    fillStepTables();
    buildTree();
    markModified();
}

int PlcEditorDialog::addStep(bool initial, const QString &comment)
{
    int n = 1;
    for (const GStep &s : m_prog.steps) n = qMax(n, s.num + 1);
    GStep s;
    s.num = n;
    s.initial = initial;
    s.comment = comment;
    m_prog.steps << s;
    return n;
}

int PlcEditorDialog::addTrans(const QList<int> &from, const QList<int> &to)
{
    GTrans t;
    int tn = 1;
    for (const GTrans &o : m_prog.trans) tn = qMax(tn, o.num + 1);
    t.num = tn;
    t.from = from;
    t.to = to;
    LadderEditor::autoWire(t.cond, true);
    m_prog.trans << t;
    return tn;
}

void PlcEditorDialog::deleteStep(int n)
{
    m_prog.steps.erase(std::remove_if(m_prog.steps.begin(), m_prog.steps.end(), [n](const GStep &s) { return s.num == n; }), m_prog.steps.end());
    for (GTrans &t : m_prog.trans) { t.from.removeAll(n); t.to.removeAll(n); }
    grafChanged();
}

void PlcEditorDialog::deleteTrans(int n)
{
    m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(), [n](const GTrans &t) { return t.num == n; }), m_prog.trans.end());
    grafChanged();
}

// caractéristiques d'une étape : numéro, initiale, nom / action
void PlcEditorDialog::editStepDialog(int num)
{
    GStep *s = m_prog.step(num);
    if (!s || m_live) return;
    QDialog d(this);
    d.setWindowTitle(QString(QCoreApplication::translate("Plc", "Étape %1")).arg(num));
    auto *f = new QFormLayout(&d);
    auto *nb = new QSpinBox;
    nb->setRange(0, 999);
    nb->setValue(s->num);
    f->addRow(QCoreApplication::translate("Plc", "Numéro de l'étape :"), nb);
    auto *ini = new QCheckBox(QCoreApplication::translate("Plc", "Étape initiale (active au démarrage de l'automate)"));
    ini->setChecked(s->initial);
    f->addRow(QString(), ini);
    auto *com = new QLineEdit(s->comment);
    com->setPlaceholderText(QString("Etape_%1").arg(num));
    f->addRow(QCoreApplication::translate("Plc", "Nom / action :"), com);
    f->addRow(new QLabel(QString(QCoreApplication::translate("Plc", "Dans le Ladder, l'étape se lit avec le contact %X%1.")).arg(num)));
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    f->addRow(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, [&] {
        if (nb->value() != num && m_prog.step(nb->value())) {
            QMessageBox::information(&d, "Grafcet", QString(QCoreApplication::translate("Plc", "L'étape %1 existe déjà.")).arg(nb->value()));
            return;
        }
        d.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted) return;
    s = m_prog.step(num);
    const int nn = nb->value();
    if (nn != num) {
        s->num = nn;
        for (GTrans &t : m_prog.trans) {
            for (int &x : t.from) if (x == num) x = nn;
            for (int &x : t.to) if (x == num) x = nn;
        }
    }
    s->initial = ini->isChecked();
    s->comment = com->text().trimmed();
    grafChanged();
}

// caractéristiques d'une transition : étapes amont et aval (plusieurs = ET)
void PlcEditorDialog::editTransDialog(int num)
{
    GTrans *t = trans(num);
    if (!t || m_live) return;
    QDialog d(this);
    d.setWindowTitle(QString(QCoreApplication::translate("Plc", "Transition Tr%1")).arg(num));
    d.resize(460, 380);
    auto *l = new QVBoxLayout(&d);
    l->addWidget(new QLabel(QCoreApplication::translate("Plc", "Cochez les étapes reliées à la transition. Plusieurs étapes amont = convergence en ET, "
                            "plusieurs étapes aval = divergence en ET.")));
    auto *row = new QHBoxLayout;
    auto mk = [&](const QString &title, const QList<int> &sel) {
        auto *box = new QVBoxLayout;
        box->addWidget(new QLabel("<b>" + title + "</b>"));
        auto *lw = new QListWidget;
        QList<GStep> st = m_prog.steps;
        std::sort(st.begin(), st.end(), [](const GStep &a, const GStep &b) { return a.num < b.num; });
        for (const GStep &s : st) {
            auto *it = new QListWidgetItem(QString(QCoreApplication::translate("Plc", "Étape %1%2")).arg(s.num).arg(s.comment.isEmpty() ? QString() : "  -  " + s.comment));
            it->setData(Qt::UserRole, s.num);
            it->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled);
            it->setCheckState(sel.contains(s.num) ? Qt::Checked : Qt::Unchecked);
            lw->addItem(it);
        }
        box->addWidget(lw);
        row->addLayout(box);
        return lw;
    };
    QListWidget *up = mk(QCoreApplication::translate("Plc", "Étapes amont"), t->from);
    QListWidget *dn = mk(QCoreApplication::translate("Plc", "Étapes aval"), t->to);
    l->addLayout(row, 1);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    l->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted) return;
    auto read = [](QListWidget *lw) {
        QList<int> v;
        for (int i = 0; i < lw->count(); ++i)
            if (lw->item(i)->checkState() == Qt::Checked) v << lw->item(i)->data(Qt::UserRole).toInt();
        return v;
    };
    t = trans(num);
    t->from = read(up);
    t->to = read(dn);
    grafChanged();
}

void PlcEditorDialog::stepMenu(int num, const QPoint &gp)
{
    GStep *s = m_prog.step(num);
    if (!s) return;
    QMenu m(this);
    m.addAction(QString(QCoreApplication::translate("Plc", "Modifier l'étape %1…")).arg(num), this, [this, num] { editStepDialog(num); });
    m.addAction(QCoreApplication::translate("Plc", "Accéder au code des actions (Ladder, contacts %X") + QString::number(num) + ")", this, [this] { showLadder(); })->setData(true);   // reste actif en simulation
    m.addSeparator();
    m.addAction(s->initial ? QCoreApplication::translate("Plc", "Annuler la définition d'étape initiale") : QCoreApplication::translate("Plc", "Définir comme étape initiale"), this, [this, num] {
        if (GStep *x = m_prog.step(num)) x->initial = !x->initial;
        grafChanged();
    });
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Couper"), this, [this] { copySteps(true); })->setShortcut(QKeySequence::Cut);
    m.addAction(QCoreApplication::translate("Plc", "Copier"), this, [this] { copySteps(false); })->setShortcut(QKeySequence::Copy);
    QAction *pa = m.addAction(QCoreApplication::translate("Plc", "Coller"), this, [this] { pasteSteps(m_graf->contextCell()); });
    pa->setShortcut(QKeySequence::Paste);
    pa->setEnabled(!m_clipSteps.isEmpty());
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Insérer une étape au-dessus"), this, [this, num] {
        const int n = addStep(false);
        for (GTrans &t : m_prog.trans) for (int &x : t.to) if (x == num) x = n;    // ce qui arrivait sur l'étape arrive sur la nouvelle
        addTrans({n}, {num});
        grafChanged();
    });
    m.addAction(QCoreApplication::translate("Plc", "Insérer une étape au-dessous"), this, [this, num] {
        const int n = addStep(false);
        for (GTrans &t : m_prog.trans) for (int &x : t.from) if (x == num) x = n; // ce qui partait de l'étape part de la nouvelle
        addTrans({num}, {n});
        grafChanged();
    });
    m.addAction(QCoreApplication::translate("Plc", "Ajouter une transition en sortie (divergence en OU)…"), this, [this, num] {
        QStringList targets{QCoreApplication::translate("Plc", "(nouvelle étape)")};
        QList<int> nums{-1};
        for (const GStep &x : m_prog.steps) { targets << QString(QCoreApplication::translate("Plc", "Étape %1")).arg(x.num); nums << x.num; }
        bool ok = false;
        const QString t = QInputDialog::getItem(this, QCoreApplication::translate("Plc", "Nouvelle transition"), QString(QCoreApplication::translate("Plc", "Depuis l'étape %1, vers :")).arg(num), targets, 0, false, &ok);
        if (!ok) return;
        int to = nums.value(targets.indexOf(t), -1);
        if (to < 0) to = addStep(false);
        addTrans({num}, {to});
        grafChanged();
    });
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Supprimer l'étape"), this, [this, num] {
        if (QMessageBox::question(this, "Grafcet", QString(QCoreApplication::translate("Plc", "Supprimer l'étape %1 ?")).arg(num)) == QMessageBox::Yes) deleteStep(num);
    });
    for (QAction *a : m.actions()) if (!a->isSeparator() && !a->data().toBool()) a->setEnabled(!m_live && a->isEnabled());
    m.exec(gp);
}

void PlcEditorDialog::transMenu(int num, const QPoint &gp)
{
    QMenu m(this);
    m.addAction(QString(QCoreApplication::translate("Plc", "Accéder au code de la transition Tr%1 (réceptivité)")).arg(num), this, [this, num] { showTransition(num); })->setData(true);
    m.addAction(QCoreApplication::translate("Plc", "Modifier les étapes amont / aval…"), this, [this, num] { editTransDialog(num); });
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Copier le contenu du code de transition"), this, [this, num] {
        if (GTrans *t = trans(num)) { m_clipCond = t->cond; m_hasClipCond = true; }
    });
    QAction *paste = m.addAction(QCoreApplication::translate("Plc", "Coller le contenu du code de transition"), this, [this, num] {
        if (GTrans *t = trans(num)) { t->cond = m_clipCond; LadderEditor::autoWire(t->cond, true); grafChanged(); }
    });
    paste->setEnabled(m_hasClipCond);
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Insérer une étape au-dessous (après la transition)"), this, [this, num] {
        GTrans *t = trans(num);
        if (!t) return;
        const int n = addStep(false);
        const QList<int> old = t->to;
        t->to = {n};
        if (!old.isEmpty()) addTrans({n}, old);
        grafChanged();
    });
    m.addAction(QCoreApplication::translate("Plc", "Supprimer la transition"), this, [this, num] {
        if (QMessageBox::question(this, "Grafcet", QString(QCoreApplication::translate("Plc", "Supprimer la transition Tr%1 ?")).arg(num)) == QMessageBox::Yes) deleteTrans(num);
    });
    for (QAction *a : m.actions()) if (!a->isSeparator() && !a->data().toBool()) a->setEnabled(!m_live && a->isEnabled());
    m.exec(gp);
}

void PlcEditorDialog::emptyMenu(const QPoint &gp)
{
    if (m_live) return;
    QMenu m(this);
    const QPoint cell = m_graf->contextCell();
    m.addAction(QCoreApplication::translate("Plc", "Ajouter une étape ici"), this, [this, cell] {
        m_graf->freeze();
        if (!m_graf->cellFree(cell.x(), cell.y())) return;
        const int n = addStep(m_prog.steps.isEmpty());
        if (GStep *s = m_prog.step(n)) { s->gx = cell.x(); s->gy = cell.y(); }
        grafChanged();
    });
    QAction *pa = m.addAction(QCoreApplication::translate("Plc", "Coller"), this, [this, cell] { pasteSteps(cell); });
    pa->setShortcut(QKeySequence::Paste);
    pa->setEnabled(!m_clipSteps.isEmpty());
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Ajouter une étape à la suite"), this, [this] {
        const int n = addStep(m_prog.steps.isEmpty());
        // reliée à la dernière étape par une transition
        if (m_prog.steps.size() > 1) addTrans({m_prog.steps[m_prog.steps.size() - 2].num}, {n});
        grafChanged();
    });
    m.addAction(QCoreApplication::translate("Plc", "Ajouter une étape initiale isolée"), this, [this] { addStep(true); grafChanged(); });
    m.addSeparator();
    m.addAction(QCoreApplication::translate("Plc", "Replacer automatiquement toutes les étapes"), this, [this] {
        for (GStep &s : m_prog.steps) s.gx = s.gy = -1;
        grafChanged();
    });
    if (m_hasClipCond) m.addAction(QCoreApplication::translate("Plc", "(presse-papiers : un code de transition est copié)"))->setEnabled(false);
    m.exec(gp);
}

// =====================================================================================
//  Ladder : réseau courant
// =====================================================================================
int PlcEditorDialog::currentRungIndex() const
{
    const int i = int(m_rungEds.indexOf(m_current.data()));
    return i;
}

void PlcEditorDialog::insertRung(int at)
{
    LdRung r;
    at = qBound(0, at, int(m_prog.rungs.size()));
    m_prog.rungs.insert(at, r);
    for (int i = 0; i < m_prog.rungs.size(); ++i)
        if (m_prog.rungs[i].name.isEmpty() || QRegularExpression("^Rung\\d+$").match(m_prog.rungs[i].name).hasMatch())
            m_prog.rungs[i].name = QString("Rung%1").arg(i);
    showLadder();
    buildTree();
    markModified();
    if (at < m_rungEds.size()) { m_current = m_rungEds[at]; m_rungEds[at]->setFocus(); }
}

// =====================================================================================
//  Copier / couper / coller des étapes (avec les transitions qui les relient entre elles)
// =====================================================================================
void PlcEditorDialog::copySteps(bool cut)
{
    const QList<int> sel = m_graf->selectedSteps();
    if (sel.isEmpty()) return;
    m_graf->freeze();
    m_clipSteps.clear();
    m_clipTrans.clear();
    for (int n : sel) if (const GStep *s = m_prog.step(n)) m_clipSteps << *s;
    for (const GTrans &t : m_prog.trans) {
        bool inside = !t.from.isEmpty() && !t.to.isEmpty();
        for (int f : t.from) if (!sel.contains(f)) inside = false;
        for (int d : t.to) if (!sel.contains(d)) inside = false;
        if (inside) m_clipTrans << t;
    }
    if (cut) {
        for (int n : sel) {
            m_prog.steps.erase(std::remove_if(m_prog.steps.begin(), m_prog.steps.end(), [n](const GStep &s) { return s.num == n; }), m_prog.steps.end());
            for (GTrans &t : m_prog.trans) { t.from.removeAll(n); t.to.removeAll(n); }
        }
        // transitions devenues orphelines : supprimées
        m_prog.trans.erase(std::remove_if(m_prog.trans.begin(), m_prog.trans.end(),
                                          [](const GTrans &t) { return t.from.isEmpty() && t.to.isEmpty(); }), m_prog.trans.end());
        grafChanged();
    }
}

void PlcEditorDialog::pasteSteps(QPoint cell)
{
    if (m_clipSteps.isEmpty() || m_live) return;
    m_graf->freeze();
    int minX = 1 << 20, minY = 1 << 20;
    for (const GStep &s : m_clipSteps) { minX = qMin(minX, s.gx); minY = qMin(minY, s.gy); }
    // case d'arrivée : celle du clic droit, décalée à droite tant qu'une case est occupée
    auto fits = [&](int ox, int oy) {
        for (const GStep &s : m_clipSteps)
            if (!m_graf->cellFree(s.gx - minX + ox, s.gy - minY + oy)) return false;
        return true;
    };
    int ox = qMax(0, cell.x()), oy = qMax(0, cell.y());
    for (int k = 0; k < 50 && !fits(ox, oy); ++k) ++ox;
    QHash<int, int> ren;
    int next = 1;
    for (const GStep &s : m_prog.steps) next = qMax(next, s.num + 1);
    for (const GStep &s : m_clipSteps) {
        GStep c = s;
        c.num = next++;
        c.initial = false;
        c.gx = s.gx - minX + ox;
        c.gy = s.gy - minY + oy;
        ren.insert(s.num, c.num);
        m_prog.steps << c;
    }
    for (const GTrans &t : m_clipTrans) {
        QList<int> f, d;
        for (int x : t.from) f << ren.value(x);
        for (int x : t.to) d << ren.value(x);
        const int tn = addTrans(f, d);
        if (GTrans *nt = trans(tn)) nt->cond = t.cond;          // la réceptivité suit
    }
    grafChanged();
}

// =====================================================================================
//  Ladder : copier / coller de réseaux entiers, menu du clic droit
// =====================================================================================
void PlcEditorDialog::copyRung()
{
    const int i = currentRungIndex();
    if (i < 0 || i >= m_prog.rungs.size()) return;
    m_clipRung = m_prog.rungs[i];
    m_hasClipRung = true;
}

void PlcEditorDialog::pasteRung()
{
    if (!m_hasClipRung || m_live) return;
    const int at = currentRungIndex() + 1;
    LdRung r = m_clipRung;
    r.name.clear();
    const int pos = qBound(0, at, int(m_prog.rungs.size()));
    m_prog.rungs.insert(pos, r);
    for (int i = 0; i < m_prog.rungs.size(); ++i)
        if (m_prog.rungs[i].name.isEmpty() || QRegularExpression("^Rung\\d+$").match(m_prog.rungs[i].name).hasMatch())
            m_prog.rungs[i].name = QString("Rung%1").arg(i);
    showLadder();
    buildTree();
    markModified();
    if (pos < m_rungEds.size()) { m_current = m_rungEds[pos]; m_rungEds[pos]->setFocus(); }
}

void PlcEditorDialog::ladderMenu(LadderEditor *ed, const QPoint &gp)
{
    m_current = ed;
    const bool isRung = ed != m_trEditor;
    QMenu m(this);
    m.addAction(QCoreApplication::translate("Plc", "Couper"), this, [ed] { ed->cutSel(); })->setShortcut(QKeySequence::Cut);
    m.addAction(QCoreApplication::translate("Plc", "Copier"), this, [ed] { ed->copySel(); })->setShortcut(QKeySequence::Copy);
    m.actions().last()->setData(true);
    QAction *pa = m.addAction(QCoreApplication::translate("Plc", "Coller"), this, [ed] { ed->pasteSel(); });
    pa->setShortcut(QKeySequence::Paste);
    pa->setEnabled(LadderEditor::s_hasClip);
    m.addAction(QCoreApplication::translate("Plc", "Supprimer les éléments sélectionnés"), this, [ed] { ed->deleteSel(); })->setShortcut(QKeySequence::Delete);
    if (isRung) {
        m.addSeparator();
        m.addAction(QCoreApplication::translate("Plc", "Copier le réseau"), this, [this] { copyRung(); })->setShortcut(QKeySequence("Ctrl+Shift+C"));
        m.actions().last()->setData(true);
        QAction *pr = m.addAction(QCoreApplication::translate("Plc", "Coller le réseau (après celui-ci)"), this, [this] { pasteRung(); });
        pr->setShortcut(QKeySequence("Ctrl+Shift+V"));
        pr->setEnabled(m_hasClipRung);
        m.addAction(QCoreApplication::translate("Plc", "Insérer un réseau avant"), this, [this] { insertRung(qMax(0, currentRungIndex())); });
        m.addAction(QCoreApplication::translate("Plc", "Supprimer le réseau"), this, [this] {
            const int i = currentRungIndex();
            if (i < 0 || i >= m_prog.rungs.size()) return;
            if (QMessageBox::question(this, "Voltix", QString(QCoreApplication::translate("Plc", "Supprimer le réseau %1 ?")).arg(m_prog.rungs[i].name)) != QMessageBox::Yes) return;
            m_prog.rungs.removeAt(i);
            showLadder();
            buildTree();
            markModified();
        });
    }
    for (QAction *a : m.actions()) if (!a->isSeparator() && !a->data().toBool()) a->setEnabled(!m_live && a->isEnabled());
    m.exec(gp);
}

// =====================================================================================
//  Onglet Outils : propriétés des entrées, sorties, mémoires (adresse, symbole, commentaire)
// =====================================================================================
QSet<QString> PlcEditorDialog::usedAddresses() const
{
    QSet<QString> used;
    auto scan = [&](const LdRung &r) {
        for (const LdCell &c : r.cells)
            if (c.type != LdEmpty && c.type != LdWire && c.type != LdEndT && !c.var.isEmpty()) {
                QString a = m_prog.resolve(c.var);
                used.insert(a);
                if (a.endsWith(".Q")) used.insert(a.left(a.size() - 2));      // %TM0.Q -> %TM0
            }
    };
    for (const LdRung &r : m_prog.rungs) scan(r);
    for (const GTrans &t : m_prog.trans) scan(t.cond);
    for (const GStep &s : m_prog.steps) used.insert(QString("%X%1").arg(s.num));
    return used;
}

void PlcEditorDialog::showIo(const QString &kind)
{
    m_ioKind = kind;
    const QHash<QString, QString> titles{{"I", QCoreApplication::translate("Plc", "Propriétés Entrée numérique")}, {"Q", QCoreApplication::translate("Plc", "Propriétés Sortie numérique")},
                                         {"M", QCoreApplication::translate("Plc", "Propriétés Bits mémoire")}, {"TM", QCoreApplication::translate("Plc", "Propriétés Temporisateurs")},
                                         {"X", QCoreApplication::translate("Plc", "Étapes du Grafcet")}, {"SYM", QCoreApplication::translate("Plc", "Liste de symboles")}};
    m_ioTitle->setText(titles.value(kind));
    fillIo();
    m_stack->setCurrentIndex(4);
}

void PlcEditorDialog::fillIo()
{
    QStringList addrs;
    const QString k = m_ioKind;
    if (k == "I") for (int i = 0; i < m_nIn; ++i) addrs << QString("%I0.%1").arg(i);
    else if (k == "Q") for (int j = 0; j < m_nOut; ++j) addrs << QString("%Q0.%1").arg(j);
    else if (k == "M") for (int i = 0; i < 32; ++i) addrs << QString("%M%1").arg(i);
    else if (k == "TM") for (int i = 0; i < 16; ++i) addrs << QString("%TM%1").arg(i);
    else if (k == "X") {
        QList<GStep> st = m_prog.steps;
        std::sort(st.begin(), st.end(), [](const GStep &a, const GStep &b) { return a.num < b.num; });
        for (const GStep &s : st) addrs << QString("%X%1").arg(s.num);
    } else {                                           // liste de symboles : toutes les adresses nommées
        for (const PlcVar &v : m_prog.vars) if (!v.sym.isEmpty()) addrs << v.addr.toUpper();
    }
    const QSet<QString> used = usedAddresses();
    m_filling = true;
    m_io->setRowCount(0);
    for (const QString &a : addrs) {
        const int r = m_io->rowCount();
        m_io->insertRow(r);
        auto *u = new QTableWidgetItem;
        u->setFlags(Qt::ItemIsEnabled);                  // lecture seule : calculé d'après le programme
        u->setCheckState(used.contains(a.toUpper()) ? Qt::Checked : Qt::Unchecked);
        m_io->setItem(r, 0, u);
        auto *ad = new QTableWidgetItem(a);
        ad->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        if (!used.contains(a.toUpper())) ad->setForeground(QColor(130, 130, 130));
        m_io->setItem(r, 1, ad);
        QString sym, com;
        for (const PlcVar &v : m_prog.vars)
            if (v.addr.compare(a, Qt::CaseInsensitive) == 0) { sym = v.sym; com = v.comment; }
        if (k == "X" && com.isEmpty())
            if (const GStep *st = m_prog.step(a.mid(2).toInt())) com = st->comment;
        m_io->setItem(r, 2, new QTableWidgetItem(sym));
        m_io->setItem(r, 3, new QTableWidgetItem(com));
        if (m_live) for (int c = 2; c < 4; ++c) m_io->item(r, c)->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    }
    m_filling = false;
}

void PlcEditorDialog::applyIo()
{
    if (m_live) return;
    // symboles en double : refusés (un nom ne peut désigner qu'une adresse)
    QHash<QString, QString> taken;
    for (const PlcVar &v : m_prog.vars) if (!v.sym.isEmpty()) taken.insert(v.sym.toUpper(), v.addr.toUpper());
    QStringList bad;
    for (int r = 0; r < m_io->rowCount(); ++r) {
        const QString a = m_io->item(r, 1)->text().toUpper();
        const QString sym = m_io->item(r, 2)->text().trimmed();
        if (sym.isEmpty()) continue;
        if (sym.contains(' ') || sym.startsWith('%')) bad << QString(QCoreApplication::translate("Plc", "%1 : « %2 » (pas d'espace, pas de %)")).arg(a, sym);
        else if (taken.contains(sym.toUpper()) && taken.value(sym.toUpper()) != a) bad << QString(QCoreApplication::translate("Plc", "%1 : « %2 » est déjà le symbole de %3")).arg(a, sym, taken.value(sym.toUpper()));
        taken.insert(sym.toUpper(), a);
    }
    if (!bad.isEmpty()) {
        QMessageBox::information(this, QCoreApplication::translate("Plc", "Symboles"), QCoreApplication::translate("Plc", "À corriger :\n") + bad.join("\n"));
        return;
    }
    for (int r = 0; r < m_io->rowCount(); ++r) {
        const QString a = m_io->item(r, 1)->text().toUpper();
        const QString sym = m_io->item(r, 2)->text().trimmed(), com = m_io->item(r, 3)->text().trimmed();
        bool found = false;
        for (PlcVar &v : m_prog.vars)
            if (v.addr.compare(a, Qt::CaseInsensitive) == 0) { v.sym = sym; v.comment = com; found = true; }
        if (!found && (!sym.isEmpty() || !com.isEmpty())) m_prog.vars << PlcVar{a, sym, com};
    }
    m_prog.vars.erase(std::remove_if(m_prog.vars.begin(), m_prog.vars.end(),
                                     [](const PlcVar &v) { return v.sym.isEmpty() && v.comment.isEmpty(); }), m_prog.vars.end());
    fillVarTable();                                    // la table des mnémoniques suit (elle est relue à la validation)
    markModified();
    for (LadderEditor *e : std::as_const(m_rungEds)) e->update();
    fillIo();
}

// =====================================================================================
//  Zoom (Ctrl + molette, barre de zoom) : Grafcet et réseaux Ladder
// =====================================================================================
void GrafcetView::setZoom(double z)
{
    z = qBound(0.25, z, 2.5);
    if (qFuzzyCompare(z, m_zoom)) return;
    m_zoom = z;
    updateGeometry();
    resize(sizeHint());
    update();
    emit zoomChanged(m_zoom);
}

void GrafcetView::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        setZoom(m_zoom * (e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15));
        e->accept();
        return;
    }
    e->ignore();                                      // défilement normal par la zone de défilement
}

void LadderEditor::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        emit zoomRequested(s_zoom * (e->angleDelta().y() > 0 ? 1.15 : 1 / 1.15));
        e->accept();
        return;
    }
    e->ignore();
}

// barre de zoom : « − », curseur 25 à 250 %, « + », pourcentage, « Ajuster »
QWidget *PlcEditorDialog::zoomBar(bool grafcet)
{
    auto *w = new QWidget;
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *fit = new QToolButton;
    fit->setText(QCoreApplication::translate("Plc", "Ajuster"));
    fit->setToolTip(grafcet ? QCoreApplication::translate("Plc", "Afficher tout le Grafcet dans la fenêtre") : QCoreApplication::translate("Plc", "Afficher toute la largeur des réseaux"));
    auto *lbl = new QLabel("100 %");
    lbl->setMinimumWidth(48);
    lbl->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto *minus = new QToolButton;
    minus->setText("−");
    minus->setToolTip(QCoreApplication::translate("Plc", "Dézoomer (Ctrl + molette)"));
    auto *sl = new QSlider(Qt::Horizontal);
    sl->setRange(25, 250);
    sl->setValue(grafcet ? 100 : int(LadderEditor::s_zoom * 100));
    sl->setFixedWidth(140);
    auto *plus = new QToolButton;
    plus->setText("+");
    plus->setToolTip(QCoreApplication::translate("Plc", "Zoomer (Ctrl + molette)"));
    h->addWidget(fit);
    h->addWidget(lbl);
    h->addWidget(minus);
    h->addWidget(sl);
    h->addWidget(plus);
    if (grafcet) {
        h->insertStretch(0, 1);
        m_grafSlider = sl;
        m_grafLabel = lbl;
        connect(sl, &QSlider::valueChanged, this, [this](int v) { if (m_graf) m_graf->setZoom(v / 100.0); });
        connect(m_graf, &GrafcetView::zoomChanged, this, [this](double z) { syncZoomWidgets(true, z); });
        connect(minus, &QToolButton::clicked, this, [this] { m_graf->setZoom(m_graf->zoom() / 1.2); });
        connect(plus, &QToolButton::clicked, this, [this] { m_graf->setZoom(m_graf->zoom() * 1.2); });
        connect(fit, &QToolButton::clicked, this, [this] {
            if (!m_grafScroll) return;
            const QSize vp = m_grafScroll->viewport()->size();
            const QSize full = m_graf->sizeHint() / m_graf->zoom();
            m_graf->setZoom(qMin(double(vp.width()) / qMax(1, full.width()), double(vp.height()) / qMax(1, full.height())));
        });
    } else {
        m_zoomSliders << sl;
        m_zoomLabels << lbl;
        lbl->setText(QString("%1 %").arg(qRound(LadderEditor::s_zoom * 100)));
        connect(sl, &QSlider::valueChanged, this, [this](int v) { setLadderZoom(v / 100.0); });
        connect(minus, &QToolButton::clicked, this, [this] { setLadderZoom(LadderEditor::s_zoom / 1.2); });
        connect(plus, &QToolButton::clicked, this, [this] { setLadderZoom(LadderEditor::s_zoom * 1.2); });
        connect(fit, &QToolButton::clicked, this, [this, w] {
            // largeur visible de la page divisée par la largeur d'un réseau à 100 %
            const double full = LadderEditor::baseWidth() + 32;
            setLadderZoom(qMax(0.25, (w->window()->width() - 330) / full));
        });
    }
    return w;
}

void PlcEditorDialog::setLadderZoom(double z)
{
    z = qBound(0.25, z, 2.5);
    if (qFuzzyCompare(z, LadderEditor::s_zoom)) return;
    LadderEditor::s_zoom = z;
    for (LadderEditor *e : std::as_const(m_rungEds)) { e->updateGeometry(); e->resize(e->sizeHint()); e->update(); }
    if (m_trEditor) { m_trEditor->updateGeometry(); m_trEditor->resize(m_trEditor->sizeHint()); m_trEditor->update(); }
    syncZoomWidgets(false, z);
}

void PlcEditorDialog::syncZoomWidgets(bool grafcet, double z)
{
    const int v = qRound(z * 100);
    if (grafcet) {
        if (m_grafSlider) { QSignalBlocker b(m_grafSlider); m_grafSlider->setValue(v); }
        if (m_grafLabel) m_grafLabel->setText(QString("%1 %").arg(v));
        return;
    }
    for (auto &sl : m_zoomSliders) if (sl) { QSignalBlocker b(sl); sl->setValue(v); }
    for (auto &lb : m_zoomLabels) if (lb) lb->setText(QString("%1 %").arg(v));
}
