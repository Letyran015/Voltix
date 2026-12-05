#include "elib.h"
#include "catalog.h"
#include "electrodialog.h"
#include "schemaview.h"
#include "symbolitem.h"
#include "wireitem.h"
#include "wiredialog.h"
#include "propertiesdialog.h"
#include "sheet.h"
#include "spice.h"
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QComboBox>
#include <QLabel>
#include <QVBoxLayout>
#include "core.h"
#include "elecsim.h"
#include "plcitem.h"
#include "plceditor.h"
#include "foliolink.h"

#include <QTimer>
#include <QRegularExpression>
#include <QDate>
#include <QFile>
#include <QGraphicsScene>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QMap>
#include <QMarginsF>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPageLayout>
#include <QPageSize>
#include <QPainter>
#include <QPdfWriter>
#include <QScrollBar>
#include <QSet>
#include <QWheelEvent>
#include <QtMath>
#include <algorithm>
#include <functional>

static const int GRID = 20;

static QPointF snap(const QPointF &p)
{
    return QPointF(qRound(p.x() / GRID) * GRID, qRound(p.y() / GRID) * GRID);
}

static QPointF ortho(const QPointF &from, const QPointF &to)
{
    if (qAbs(to.x() - from.x()) >= qAbs(to.y() - from.y()))
        return QPointF(to.x(), from.y());
    return QPointF(from.x(), to.y());
}

static QString propOf(const SymbolItem *s, const QString &name)
{
    for (const Prop &p : s->props)
        if (p.name == name)
            return p.value.trimmed();
    return QString();
}

// ------------------------------------------------------------------
//  Construction, fond, zoom
// ------------------------------------------------------------------
SchemaView::SchemaView(QWidget *parent) : QGraphicsView(parent)
{
    setScene(new QGraphicsScene(this));
    scene()->setSceneRect(-5000, -5000, 10000, 10000);
    setRenderHint(QPainter::Antialiasing);
    setTransformationAnchor(AnchorUnderMouse);
    setDragMode(RubberBandDrag);
    setViewportUpdateMode(FullViewportUpdate);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    Folio f;
    f.title = QCoreApplication::translate("Schema", "Folio 1");
    m_folios.append(f);
    ensureSheet();
    m_currentState = serialize();
    m_folios[0].state = m_currentState;
    m_dirty = false;
}

void SchemaView::drawBackground(QPainter *p, const QRectF &rect)
{
    p->fillRect(rect, QColor(226, 229, 234));
    if (m_sheetOn || transform().m11() < 0.3)     // avec la feuille, la grille est dessinée par elle
        return;
    p->setPen(QPen(QColor(150, 155, 165), 0));
    const int x0 = qFloor(rect.left() / GRID), x1 = qCeil(rect.right() / GRID);
    const int y0 = qFloor(rect.top() / GRID), y1 = qCeil(rect.bottom() / GRID);
    for (int ix = x0; ix <= x1; ++ix)
        for (int iy = y0; iy <= y1; ++iy)
            p->drawPoint(QPointF(ix * GRID, iy * GRID));
}

void SchemaView::drawJunctions(QPainter *p) const
{
    struct End { QPointF pt; WireItem *w; };
    QList<WireItem *> wires;
    QList<End> ends;
    const auto items = scene()->items();
    for (QGraphicsItem *it : items)
        if (auto *w = dynamic_cast<WireItem *>(it)) {
            wires << w;
            if (w->points().size() >= 2) {
                ends << End{w->points().first(), w};
                ends << End{w->points().last(), w};
            }
        }

    p->setPen(Qt::NoPen);
    QList<QPointF> done;
    for (const End &e : std::as_const(ends)) {
        bool junction = false;
        for (WireItem *w : std::as_const(wires))
            if (w != e.w && w->touches(e.pt)) { junction = true; break; }
        if (!junction) {
            int same = 0;
            for (const End &o : std::as_const(ends))
                if (QLineF(o.pt, e.pt).length() < 1) ++same;
            junction = same >= 3;
        }
        if (!junction) continue;
        bool already = false;
        for (const QPointF &d : std::as_const(done))
            if (QLineF(d, e.pt).length() < 1) { already = true; break; }
        if (already) continue;
        done << e.pt;
        // point de connexion de la couleur du conducteur (vert pour la terre PE)
        QColor c = e.w->nature() == "PE" ? QColor(0, 150, 60) : e.w->color();
        if (e.w->isSelected()) c = QColor(0, 120, 215);
        p->setBrush(c);
        p->drawEllipse(e.pt, 4, 4);
    }
}

void SchemaView::drawForeground(QPainter *p, const QRectF &)
{
    drawJunctions(p);
}

void SchemaView::wheelEvent(QWheelEvent *e)
{
    const qreal factor = e->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    const qreal next = transform().m11() * factor;
    if (next < 0.1 || next > 10.0)
        return;
    scale(factor, factor);
}

void SchemaView::zoomFit()
{
    const QSizeF sz = SheetItem::paperSize(m_pi);
    fitInView(QRectF(QPointF(0, 0), sz).adjusted(-30, -30, 30, 30), Qt::KeepAspectRatio);
}

void SchemaView::setSheetEnabled(bool on)
{
    if (on == m_sheetOn)
        return;
    m_sheetOn = on;
    applySheet(m_folio);
    if (on)
        QTimer::singleShot(0, this, [this] { zoomFit(); });
    else {
        resetTransform();
        centerOn(600, 420);
    }
    scene()->update();
    viewport()->update();
}
// ------------------------------------------------------------------
//  Feuille et folios
// ------------------------------------------------------------------
void SchemaView::ensureSheet()
{
    m_sheet = new SheetItem;
    scene()->addItem(m_sheet);
    applySheet(m_folio);
}

void SchemaView::applySheet(int index)
{
    if (!m_sheet || m_folios.isEmpty())
        return;
    const QString t = (index >= 0 && index < m_folios.size()) ? m_folios[index].title : QString();
    m_sheet->setInfo(m_pi, index, int(m_folios.size()), t);
    m_sheet->setVisible(m_sheetOn || m_exporting);   // l'export PDF utilise toujours la feuille
    m_sheet->setShowGrid(!m_exporting);
}

QString SchemaView::folioTitle(int i) const
{
    return (i >= 0 && i < m_folios.size()) ? m_folios[i].title : QString();
}

void SchemaView::storeCurrent()
{
    if (m_folio < 0 || m_folio >= m_folios.size())
        return;
    Folio &f = m_folios[m_folio];
    f.state = m_currentState;
    f.undo = m_undo;
    f.redo = m_redo;
}

void SchemaView::loadFolio(int i)
{
    m_folio = i;
    const Folio &f = m_folios[i];
    m_currentState = f.state;
    m_undo = f.undo;
    m_redo = f.redo;
    deserialize(m_currentState, false);
    applySheet(i);
}

void SchemaView::setFolio(int i)
{
    if (i < 0 || i >= m_folios.size() || i == m_folio)
        return;
    if (!m_simOn)
        commit();
    storeCurrent();
    loadFolio(i);
    if (m_simOn)
        simRebuild();
    emit foliosChanged();
    emit stateChanged();
}

void SchemaView::addFolio()
{
    commit();
    storeCurrent();
    Folio f;
    f.title = QString(QCoreApplication::translate("Schema", "Folio %1")).arg(m_folios.size() + 1);
    f.state = emptyState();
    m_folios.append(f);
    m_dirty = true;
    loadFolio(int(m_folios.size()) - 1);
    emit foliosChanged();
    emit stateChanged();
}

bool SchemaView::removeFolio()
{
    if (m_folios.size() <= 1)
        return false;
    m_folios.removeAt(m_folio);
    m_dirty = true;
    loadFolio(qMin(m_folio, int(m_folios.size()) - 1));
    emit foliosChanged();
    emit stateChanged();
    return true;
}

void SchemaView::renameFolio(int i, const QString &title)
{
    if (i < 0 || i >= m_folios.size())
        return;
    m_folios[i].title = title.trimmed();
    m_dirty = true;
    if (i == m_folio)
        applySheet(i);
    emit foliosChanged();
    emit stateChanged();
}

void SchemaView::setProject(const ProjectInfo &pi)
{
    const bool paperChanged = pi.paper != m_pi.paper || pi.portrait != m_pi.portrait;
    m_pi = pi;
    m_dirty = true;
    applySheet(m_folio);
    if (paperChanged)
        zoomFit();
    emit stateChanged();
}

// exécute fn pour chaque folio (la scène affiche le folio i pendant l'appel)
void SchemaView::forEachFolio(const std::function<void(int)> &fn)
{
    commit();
    storeCurrent();
    for (int i = 0; i < m_folios.size(); ++i) {
        deserialize(m_folios[i].state, false);
        applySheet(i);
        fn(i);
    }
    deserialize(m_folios[m_folio].state, false);
    applySheet(m_folio);
}

// ------------------------------------------------------------------
//  Historique et sérialisation d'un folio
// ------------------------------------------------------------------
void SchemaView::collect(QList<SymbolItem *> &syms, QList<WireItem *> &wires) const
{
    const auto items = scene()->items();
    for (QGraphicsItem *it : items) {
        if (auto *s = dynamic_cast<SymbolItem *>(it))
            syms << s;
        else if (auto *w = dynamic_cast<WireItem *>(it)) {
            if (w != m_current)
                wires << w;
        }
    }
    std::sort(syms.begin(), syms.end(),
              [](SymbolItem *a, SymbolItem *b) { return a->index < b->index; });
}

QByteArray SchemaView::emptyState()
{
    QJsonObject o;
    o["format"] = "voltix";
    o["version"] = 1;
    o["components"] = QJsonArray();
    o["wires"] = QJsonArray();
    return QJsonDocument(o).toJson();
}

bool SchemaView::validState(const QByteArray &data)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    return err.error == QJsonParseError::NoError && doc.isObject()
           && doc.object()["format"].toString() == "voltix";
}

QByteArray SchemaView::serialize() const
{
    QList<SymbolItem *> syms;
    QList<WireItem *> wires;
    collect(syms, wires);

    QHash<SymbolItem *, int> position;
    QJsonArray comps;
    for (int i = 0; i < syms.size(); ++i) {
        SymbolItem *s = syms[i];
        position[s] = i;
        QJsonObject o;
        o["kind"] = s->kind();
        o["ref"] = s->ref;
        o["index"] = s->index;
        o["x"] = s->pos().x();
        o["y"] = s->pos().y();
        o["rotation"] = s->rotation();
        o["showRef"] = s->showRef;
        if (!s->labelOff.isNull()) { o["lx"] = s->labelOff.x(); o["ly"] = s->labelOff.y(); }
        if (!s->xrefOff.isNull()) { o["tx"] = s->xrefOff.x(); o["ty"] = s->xrefOff.y(); }
        QJsonArray pa;
        for (const Prop &pr : std::as_const(s->props)) {
            QJsonObject po;
            po["name"] = pr.name;
            po["value"] = pr.value;
            po["show"] = pr.show;
            pa.append(po);
        }
        o["props"] = pa;
        comps.append(o);
    }

    auto endToJson = [&](SymbolItem *s, int pin) {
        QJsonObject e;
        e["comp"] = position.value(s, -1);
        e["pin"] = pin;
        return e;
    };

    QJsonArray ws;
    for (WireItem *w : std::as_const(wires)) {
        QJsonArray pts;
        for (const QPointF &p : w->points()) {
            QJsonArray xy;
            xy.append(p.x());
            xy.append(p.y());
            pts.append(xy);
        }
        QJsonObject o;
        o["points"] = pts;
        o["nature"] = w->nature();
        o["color"] = w->color().name();
        o["section"] = w->section();
        o["mark"] = w->mark();
        if (w->symA()) o["a"] = endToJson(w->symA(), w->pinA());
        if (w->symB()) o["b"] = endToJson(w->symB(), w->pinB());
        ws.append(o);
    }

    QJsonObject root;
    root["format"] = "voltix";
    root["version"] = 1;
    root["components"] = comps;
    root["wires"] = ws;
    return QJsonDocument(root).toJson();
}

void SchemaView::resetCounters()
{
    m_total = 0;
    m_counts.clear();
}

// met à jour les compteurs de repères avec un folio (les repères sont uniques dans tout le projet)
void SchemaView::scanCounters(const QByteArray &data)
{
    const QJsonArray comps = QJsonDocument::fromJson(data).object()["components"].toArray();
    for (const QJsonValue &v : comps) {
        const QJsonObject o = v.toObject();
        m_total = qMax(m_total, o["index"].toInt());
        const QString ref = o["ref"].toString();
        int d = int(ref.size());
        while (d > 0 && ref[d - 1].isDigit())
            --d;
        if (d < ref.size())
            m_counts[ref.left(d)] = qMax(m_counts.value(ref.left(d)), ref.mid(d).toInt());
    }
}

void SchemaView::resetScene()
{
    cancelWire();
    m_sheet = nullptr;
    scene()->clear();
    ensureSheet();
}

bool SchemaView::deserialize(const QByteArray &data, bool recenter)
{
    if (!validState(data))
        return false;
    const QJsonObject root = QJsonDocument::fromJson(data).object();

    resetScene();

    QList<SymbolItem *> syms;
    const QJsonArray comps = root["components"].toArray();
    for (const QJsonValue &v : comps) {
        const QJsonObject o = v.toObject();
        SymbolItem *s = makeSymbol(o["kind"].toString());
        if (!s) {
            syms << nullptr;
            continue;
        }
        s->ref = o["ref"].toString();
        s->index = o["index"].toInt();
        s->showRef = o["showRef"].toBool(s->showRef);
        s->labelOff = QPointF(o["lx"].toDouble(), o["ly"].toDouble());
        s->xrefOff = QPointF(o["tx"].toDouble(), o["ty"].toDouble());
        const QJsonArray pa = o["props"].toArray();
        for (const QJsonValue &pv : pa) {
            const QJsonObject po = pv.toObject();
            for (Prop &pr : s->props)
                if (pr.name == po["name"].toString()) {
                    pr.value = po["value"].toString();
                    pr.show = po["show"].toBool();
                }
        }
        s->setRotation(o["rotation"].toDouble());
        s->setPos(o["x"].toDouble(), o["y"].toDouble());
        scene()->addItem(s);
        syms << s;

        m_total = qMax(m_total, s->index);
        const int n = s->ref.mid(s->prefix().size()).toInt();
        m_counts[s->prefix()] = qMax(m_counts.value(s->prefix()), n);
    }

    auto endOf = [&](const QJsonValue &v, SymbolItem *&s, int &pin) {
        s = nullptr;
        pin = -1;
        if (!v.isObject())
            return;
        const QJsonObject e = v.toObject();
        const int c = e["comp"].toInt(-1);
        if (c < 0 || c >= syms.size() || !syms[c])
            return;
        const int p = e["pin"].toInt(-1);
        if (p < 0 || p >= syms[c]->pinCount())
            return;
        s = syms[c];
        pin = p;
    };

    const QJsonArray ws = root["wires"].toArray();
    for (const QJsonValue &v : ws) {
        const QJsonObject o = v.toObject();
        QPolygonF poly;
        const QJsonArray pts = o["points"].toArray();
        for (const QJsonValue &pv : pts) {
            const QJsonArray xy = pv.toArray();
            poly << QPointF(xy.at(0).toDouble(), xy.at(1).toDouble());
        }
        if (poly.size() < 2)
            continue;

        SymbolItem *sa, *sb;
        int pa, pb;
        endOf(o["a"], sa, pa);
        endOf(o["b"], sb, pb);

        auto *w = new WireItem;
        w->setPoints(poly);
        w->setNature(o["nature"].toString("OTHER"));
        const QColor c(o["color"].toString());
        if (c.isValid())
            w->setColor(c);
        w->setSection(o["section"].toString());
        w->setMark(o["mark"].toString());
        scene()->addItem(w);
        w->setEnds(sa, pa, sb, pb);
        // symboles dont les broches ont été remises sur la grille (automates, relais de contrôle de phases...) :
        // les bouts reliés suivent
        if ((sa && QLineF(sa->pinScene(pa), poly.first()).length() > 0.5) || (sb && QLineF(sb->pinScene(pb), poly.last()).length() > 0.5))
            w->syncEnds();
    }

    updateCrossRefs();
    if (recenter)
        zoomFit();
    return true;
}

// Références croisées façon schéma d'armoire : chaque contact (esclave) affiche l'emplacement
// « ( folio - colonne ) » de sa bobine (maître) ; la bobine affiche le tableau NO / NC de ses contacts.
void SchemaView::updateCrossRefs()
{
    struct Rec { QString role, kind, ref, bobine; int folio; qreal x; };
    struct Link { QString name; int folio, index; qreal x; };
    QList<Rec> recs;
    QList<Link> links;
    for (int f = 0; f < m_folios.size(); ++f) {
        const QByteArray &st = (f == m_folio) ? m_currentState : m_folios[f].state;
        const QJsonArray comps = QJsonDocument::fromJson(st).object()["components"].toArray();
        for (const QJsonValue &v : comps) {
            const QJsonObject o = v.toObject();
            const QString kind = o["kind"].toString();
            if (kind == "e_renvoi") {
                QString nm;
                for (const QJsonValue &pv : o["props"].toArray())
                    if (pv.toObject()["name"].toString() == "Nom")
                        nm = pv.toObject()["value"].toString().trimmed();
                links.append({nm.toUpper(), f, o["index"].toInt(), o["x"].toDouble()});
                continue;
            }
            const QString role = electroRole(kind);
            if (role.isEmpty())
                continue;
            QString bob;
            for (const QJsonValue &pv : o["props"].toArray())
                if (pv.toObject()["name"].toString() == "Bobine")
                    bob = pv.toObject()["value"].toString().trimmed();
            recs.append({role, kind, o["ref"].toString().trimmed(), bob, f, o["x"].toDouble()});
        }
    }
    auto where = [this](const Rec &r) {
        return QString("( %1 - %2 )").arg(r.folio + 1, 2, 10, QChar('0')).arg(SheetItem::columnOf(m_pi, r.x));
    };
    auto isMaster = [](const QString &role) { return role == "coil" || role == "thermal" || role == "breaker"; };

    QHash<QString, QString> masterAt;                       // repère -> emplacement du maître
    QHash<QString, QStringList> no, nc;                     // repère du maître -> emplacements des esclaves
    for (const Rec &r : std::as_const(recs))
        if (isMaster(r.role) && !masterAt.contains(r.ref.toLower()))
            masterAt.insert(r.ref.toLower(), where(r));
    // bornes de chaque contact (13-14, 1-2 / 3-4 / 5-6...) d'après les repères de broches du symbole
    static QHash<QString, QStringList> pinCache;
    auto pinsOf = [](const QString &kind) -> QStringList {
        if (!pinCache.contains(kind)) {
            QStringList l;
            if (SymbolItem *t = makeSymbol(kind)) {
                if (auto *li = dynamic_cast<LibItem *>(t))
                    for (int i = 0; i < li->pinCount(); ++i)
                        l << li->pinName(i).trimmed().section('/', 0, 0);   // « 1/L1 » -> « 1 »
                delete t;
            }
            // repères absents du dessin : d'après le nom du symbole (« ..._13_14 »)
            bool missing = l.isEmpty();
            for (const QString &n : l) if (n.isEmpty()) missing = true;
            static const QRegularExpression re("_(\\d+)_(\\d+)$");
            const auto m = re.match(kind);
            if (missing && m.hasMatch() && l.size() <= 2) l = QStringList{m.captured(1), m.captured(2)};
            pinCache.insert(kind, l);
        }
        return pinCache.value(kind);
    };
    auto compact = [](const Rec &r, const ProjectInfo &pi) {
        return QString("%1-%2").arg(r.folio + 1, 2, 10, QChar('0')).arg(SheetItem::columnOf(pi, r.x));
    };
    for (const Rec &r : std::as_const(recs)) {
        if (isMaster(r.role))
            continue;
        const QString key = (r.bobine.isEmpty() ? r.ref : r.bobine).toLower();
        const QStringList pins = pinsOf(r.kind);
        const QString at = compact(r, m_pi);
        bool allNamed = !pins.isEmpty() && pins.size() % 2 == 0;
        for (const QString &n : pins) if (n.isEmpty()) allNamed = false;
        if (!allNamed) {                                     // repli : emplacement seul
            const QString w = (r.role == "power" ? "P" : "") + where(r);
            (r.kind.contains("_nc") ? nc : no)[key] << w;
            continue;
        }
        // une ligne par pôle : « 1-2  01-G » ; contacts NF dans la colonne NC
        for (int i = 0; i + 1 < pins.size(); i += 2) {
            const QString line = QString("%1-%2  %3").arg(pins[i], pins[i + 1], at);
            const bool isNc = r.kind.contains("_nc") || (pins[i].endsWith('1') && pins[i + 1].endsWith('2') && r.role != "power");
            (isNc ? nc : no)[key] << line;
        }
    }

    const QList<QGraphicsItem *> items = scene()->items();
    for (QGraphicsItem *it : items) {
        auto *s = dynamic_cast<SymbolItem *>(it);
        if (!s)
            continue;
        if (auto *rv = dynamic_cast<FolioLinkItem *>(s)) {    // renvoi : emplacements des autres renvois du même nom
            QStringList to;
            const QString nm = rv->name().toUpper();
            for (const Link &l : std::as_const(links))
                if (!nm.isEmpty() && l.name == nm && !(l.folio == m_folio && l.index == rv->index))
                    to << QString("%1 - %2").arg(l.folio + 1, 2, 10, QChar('0')).arg(SheetItem::columnOf(m_pi, l.x));
            const QString x = to.join(" / ");
            if (rv->xref != x) {
                rv->propsChanged();                       // (prépare le changement de géométrie)
                rv->xref = x;
                rv->update();
            }
            continue;
        }
        const QString role = electroRole(s->kind());
        QString x;
        QStringList a, b;
        if (isMaster(role)) {
            a = no.value(s->ref.trimmed().toLower());
            b = nc.value(s->ref.trimmed().toLower());
        } else if (!role.isEmpty()) {
            QString key = propOf(s, "Bobine").trimmed();
            if (key.isEmpty())
                key = s->ref.trimmed();
            x = masterAt.value(key.toLower());
        }
        if (s->xref != x || s->xrefNo != a || s->xrefNc != b) {
            s->xref = x;
            s->xrefNo = a;
            s->xrefNc = b;
            s->update();
        }
    }
}

void SchemaView::commit()
{
    const QByteArray now = serialize();
    if (now == m_currentState)
        return;
    m_undo.append(m_currentState);
    if (m_undo.size() > 200)
        m_undo.removeFirst();
    m_redo.clear();
    m_currentState = now;
    m_dirty = true;
    updateCrossRefs();
    emit stateChanged();
}

void SchemaView::undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_currentState);
    m_currentState = m_undo.takeLast();
    deserialize(m_currentState, false);
    m_dirty = true;
    emit stateChanged();
}

void SchemaView::redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_currentState);
    m_currentState = m_redo.takeLast();
    deserialize(m_currentState, false);
    m_dirty = true;
    emit stateChanged();
}

// ------------------------------------------------------------------
//  Projet : nouveau, enregistrement, chargement, PDF
// ------------------------------------------------------------------
void SchemaView::clearAll()
{
    const ProjectInfo old = m_pi;
    m_pi = ProjectInfo();
    m_pi.company = old.company;
    m_pi.address = old.address;
    m_pi.author = old.author;
    m_pi.paper = old.paper;
    m_pi.portrait = old.portrait;
    m_pi.frame = old.frame;
    m_pi.logo = old.logo;

    m_folios.clear();
    m_simSupply.clear();
    Folio f;
    f.title = QCoreApplication::translate("Schema", "Folio 1");
    f.state = emptyState();
    m_folios.append(f);
    m_folio = 0;
    m_undo.clear();
    m_redo.clear();
    m_currentState = f.state;
    resetCounters();
    resetScene();
    applySheet(0);
    m_dirty = false;
    zoomFit();
    emit foliosChanged();
    emit stateChanged();
}

bool SchemaView::saveToFile(const QString &path)
{
    commit();
    storeCurrent();
    m_pi.modified = QDate::currentDate().toString(Qt::ISODate);
    applySheet(m_folio);

    QJsonObject pj;
    pj["paper"] = m_pi.paper;
    pj["portrait"] = m_pi.portrait;
    pj["frame"] = m_pi.frame;
    if (!m_pi.logo.isEmpty())
        pj["logo"] = QString::fromLatin1(m_pi.logo.toBase64());
    pj["company"] = m_pi.company;
    pj["address"] = m_pi.address;
    pj["title"] = m_pi.title;
    pj["author"] = m_pi.author;
    pj["revision"] = m_pi.revision;
    pj["created"] = m_pi.created;
    pj["modified"] = m_pi.modified;

    QJsonArray fl;
    for (const Folio &fo : std::as_const(m_folios)) {
        QJsonObject o;
        o["title"] = fo.title;
        o["data"] = QJsonDocument::fromJson(fo.state).object();
        fl.append(o);
    }

    QJsonObject root;
    root["format"] = "voltix";
    root["version"] = 2;
    root["module"] = m_module;
    if (!m_simSupply.isEmpty()) {
        QJsonObject sup;
        for (auto it = m_simSupply.cbegin(); it != m_simSupply.cend(); ++it) sup[it.key()] = it.value();
        root["simSupply"] = sup;
    }
    root["project"] = pj;
    root["folios"] = fl;
    root["current"] = m_folio;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    file.write(QJsonDocument(root).toJson());
    file.close();
    m_dirty = false;
    emit stateChanged();
    return true;
}

int SchemaView::fileModule(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return 0;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
    if (!doc.isObject() || doc.object()["format"].toString() != "voltix")
        return 0;
    const QJsonObject root = doc.object();
    const int m = root["module"].toInt(0);
    if (m == ModElectronics || m == ModElectrotech || m == ModElectromag)
        return m;

    // anciens fichiers sans champ « module » : on regarde les composants
    QJsonArray comps;
    if (root.contains("folios")) {
        for (const QJsonValue &f : root["folios"].toArray())
            for (const QJsonValue &c : f.toObject()["data"].toObject()["components"].toArray())
                comps.append(c);
        if (root["folios"].toArray().size() > 1)
            return ModElectrotech;                        // plusieurs folios : seul l'électrotechnique en a
    } else {
        comps = root["components"].toArray();
    }
    int mask = ModAll;
    for (const QJsonValue &v : comps) {
        const QString kind = v.toObject()["kind"].toString();
        if (kind.startsWith("e_"))
            return ModElectrotech;
        for (const CatalogEntry &e : catalog())
            if (e.id == kind && e.modules != 0) {
                mask &= e.modules;
                break;
            }
    }
    if (mask & ModElectronics) return ModElectronics;
    if (mask & ModElectromag) return ModElectromag;
    if (mask & ModElectrotech) return ModElectrotech;
    return ModElectronics;
}

bool SchemaView::loadFromFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const QByteArray raw = file.readAll();
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    const QJsonObject root = doc.object();
    if (root["format"].toString() != "voltix")
        return false;
    m_simSupply.clear();
    {
        const QJsonObject sup = root["simSupply"].toObject();
        for (auto it = sup.begin(); it != sup.end(); ++it) m_simSupply.insert(it.key(), it.value().toString());
    }

    QList<Folio> folios;
    ProjectInfo pi;
    int cur = 0;
    if (root.contains("folios")) {                          // format 2
        const QJsonObject pj = root["project"].toObject();
        pi.paper = pj["paper"].toString("A4");
        if (pi.paper != "A3" && pi.paper != "A2")
            pi.paper = "A4";
        pi.portrait = pj["portrait"].toBool(false);
        pi.frame = qBound(0, pj["frame"].toInt(FrameCartouche), 4);
        pi.logo = QByteArray::fromBase64(pj["logo"].toString().toLatin1());
        pi.company = pj["company"].toString();
        pi.address = pj["address"].toString();
        pi.title = pj["title"].toString();
        pi.author = pj["author"].toString();
        pi.revision = pj["revision"].toString("A");
        pi.created = pj["created"].toString(pi.created);
        pi.modified = pj["modified"].toString(pi.modified);
        const QJsonArray fl = root["folios"].toArray();
        for (const QJsonValue &v : fl) {
            const QJsonObject fo = v.toObject();
            QJsonObject data = fo["data"].toObject();
            data["format"] = "voltix";
            Folio f;
            f.title = fo["title"].toString(QString(QCoreApplication::translate("Schema", "Folio %1")).arg(folios.size() + 1));
            f.state = QJsonDocument(data).toJson();
            folios.append(f);
        }
        cur = root["current"].toInt(0);
    } else {                                                // ancien format : un seul folio
        Folio f;
        f.title = QCoreApplication::translate("Schema", "Folio 1");
        f.state = raw;
        folios.append(f);
    }
    if (folios.isEmpty())
        return false;
    for (const Folio &f : std::as_const(folios))
        if (!validState(f.state))
            return false;
    if (pi.paper != "A3")
        pi.paper = "A4";
    if (cur < 0 || cur >= folios.size())
        cur = 0;

    m_pi = pi;
    m_folios = folios;
    resetCounters();
    for (const Folio &f : std::as_const(m_folios))
        scanCounters(f.state);
    loadFolio(cur);
    m_dirty = false;
    zoomFit();
    emit foliosChanged();
    emit stateChanged();
    return true;
}

bool SchemaView::exportPdf(const QString &path)
{
    commit();
    storeCurrent();
    m_pi.modified = QDate::currentDate().toString(Qt::ISODate);

    QPdfWriter w(path);
    w.setPageSize(QPageSize(m_pi.paper == "A2" ? QPageSize::A2 : m_pi.paper == "A3" ? QPageSize::A3 : QPageSize::A4));
    w.setPageOrientation(m_pi.portrait ? QPageLayout::Portrait : QPageLayout::Landscape);
    w.setPageMargins(QMarginsF(0, 0, 0, 0));
    w.setResolution(300);
    w.setTitle(m_pi.title.isEmpty() ? QString(QCoreApplication::translate("Schema", "Schéma Voltix")) : m_pi.title);
    w.setCreator("Voltix");

    QPainter painter(&w);
    if (!painter.isActive())
        return false;
    painter.setRenderHint(QPainter::Antialiasing);

    m_exporting = true;
    SymbolItem::hidePins = true;
    const QRectF source(QPointF(0, 0), SheetItem::paperSize(m_pi));
    for (int i = 0; i < m_folios.size(); ++i) {
        if (i > 0)
            w.newPage();
        deserialize(m_folios[i].state, false);
        applySheet(i);
        scene()->clearSelection();
        const QRectF target(painter.viewport());
        scene()->render(&painter, target, source, Qt::KeepAspectRatio);

        const qreal sc = qMin(target.width() / source.width(), target.height() / source.height());
        painter.save();
        painter.translate(target.center() - QPointF(source.width() * sc / 2, source.height() * sc / 2));
        painter.scale(sc, sc);
        drawJunctions(&painter);                       // les points de jonction
        painter.restore();
    }
    painter.end();
    SymbolItem::hidePins = false;
    m_exporting = false;
    loadFolio(m_folio);
    emit stateChanged();
    return true;
}

// ------------------------------------------------------------------
//  Outil fil
// ------------------------------------------------------------------
bool SchemaView::pinAt(const QPointF &p, SymbolItem *&sym, int &pin) const
{
    const auto items = scene()->items();
    for (QGraphicsItem *it : items) {
        auto *s = dynamic_cast<SymbolItem *>(it);
        if (!s) continue;
        for (int i = 0; i < s->pinCount(); ++i) {
            if (!s->pinActive(i))
                continue;
            if (QLineF(s->pinScene(i), p).length() < 4) {
                sym = s;
                pin = i;
                return true;
            }
        }
    }
    return false;
}

bool SchemaView::onWire(const QPointF &p) const
{
    const auto items = scene()->items();
    for (QGraphicsItem *it : items) {
        auto *w = dynamic_cast<WireItem *>(it);
        if (w && w != m_current && w->touches(p))
            return true;
    }
    return false;
}

void SchemaView::setWireMode(bool on)
{
    finishWire();
    const bool was = m_wireMode;
    m_wireMode = on;
    setDragMode(on ? NoDrag : RubberBandDrag);
    viewport()->setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
    if (was != on)
        emit wireToolChanged(on);
}

// texte déplaçable sous le point : 0 = référence d'un renvoi, 1 = repère / valeur, 2 = tableau des contacts
SymbolItem *SchemaView::textAt(const QPointF &sp, int *what) const
{
    if (auto *top = dynamic_cast<SymbolItem *>(itemAt(mapFromScene(sp))))   // le corps d'un symbole passe avant
        if (top->shape().contains(top->mapFromScene(sp)))
            return nullptr;
    const auto all = scene()->items();
    for (QGraphicsItem *it : all) {
        auto *s = dynamic_cast<SymbolItem *>(it);
        if (!s || !s->isVisible()) continue;
        if (auto *rv = dynamic_cast<FolioLinkItem *>(s)) {
            if (rv->textVisible() && rv->labelSceneRect().contains(sp)) { *what = 0; return s; }
            continue;
        }
        const QRectF lr = s->labelRect();
        if (!lr.isNull() && lr.translated(s->pos()).contains(sp)) { *what = 1; return s; }
        const QRectF xr = s->xrefRect();
        if (!xr.isNull() && xr.translated(s->pos()).contains(sp)) { *what = 2; return s; }
    }
    return nullptr;
}

void SchemaView::resetTexts()
{
    for (QGraphicsItem *it : scene()->selectedItems())
        if (auto *s = dynamic_cast<SymbolItem *>(it)) {
            s->setLabelOff(QPointF());
            s->setXrefOff(QPointF());
            if (auto *rv = dynamic_cast<FolioLinkItem *>(s)) rv->resetLabelPos();
        }
    commit();
}

void SchemaView::zoomAll()
{
    QRectF r;
    for (QGraphicsItem *it : scene()->items())
        if (dynamic_cast<SymbolItem *>(it) || dynamic_cast<WireItem *>(it))
            r |= it->sceneBoundingRect();
    if (r.isEmpty()) {
        zoomFit();
        return;
    }
    fitInView(r.adjusted(-40, -40, 40, 40), Qt::KeepAspectRatio);
}

// broche la plus proche du point cliqué (aimant de 10 px), même hors de la grille
bool SchemaView::nearPin(const QPointF &p, QPointF &pin) const
{
    qreal best = 10.0;
    bool found = false;
    for (QGraphicsItem *it : scene()->items(QRectF(p - QPointF(12, 12), QSizeF(24, 24)), Qt::IntersectsItemBoundingRect)) {
        auto *s = dynamic_cast<SymbolItem *>(it);
        if (!s) continue;
        for (int i = 0; i < s->pinCount(); ++i) {
            if (!s->pinActive(i)) continue;
            const qreal d = QLineF(s->pinScene(i), p).length();
            if (d < best) { best = d; pin = s->pinScene(i); found = true; }
        }
    }
    return found;
}

void SchemaView::wireClick(const QPointF &scenePos)
{
    QPointF p = snap(scenePos);
    QPointF pinPt;
    if (nearPin(scenePos, pinPt))
        p = pinPt;

    if (!m_current) {
        m_pts.clear();
        m_pts << p << p;
        m_current = new WireItem;
        m_current->setPoints(m_pts);
        scene()->addItem(m_current);
        return;
    }

    const QPointF last = m_pts[m_pts.size() - 2];

    SymbolItem *s = nullptr;
    int pin = -1;
    if (pinAt(p, s, pin) || onWire(p)) {
        if (p == last)
            return;
        if (!qFuzzyCompare(p.x() + 1, last.x() + 1) && !qFuzzyCompare(p.y() + 1, last.y() + 1)) {
            m_pts.last() = QPointF(p.x(), last.y());
            m_pts << p;
        } else {
            m_pts.last() = p;
        }
        m_current->setPoints(m_pts);
        finishWire(true);
        return;
    }

    const QPointF end = ortho(last, p);
    if (end == last)
        return;
    m_pts.last() = end;
    m_pts << end;
    m_current->setPoints(m_pts);
}

void SchemaView::cancelWire()
{
    if (!m_current)
        return;
    delete m_current;
    m_current = nullptr;
    m_pts.clear();
}

void SchemaView::finishWire(bool keepLast)
{
    if (!m_current)
        return;
    if (!keepLast)
        m_pts.removeLast();

    if (m_pts.size() < 2) {
        cancelWire();
        return;
    }

    SymbolItem *sa = nullptr, *sb = nullptr;
    int pa = -1, pb = -1;
    pinAt(m_pts.first(), sa, pa);
    pinAt(m_pts.last(), sb, pb);
    m_current->setPoints(m_pts);
    m_current->setEnds(sa, pa, sb, pb);
    m_current->setNature(m_wireNature);             // nature et section choisies dans la barre Fils
    m_current->setSection(m_wireSection);
    m_current = nullptr;
    m_pts.clear();
    commit();
}

// ------------------------------------------------------------------
//  Souris et clavier
// ------------------------------------------------------------------
void SchemaView::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::MiddleButton) {
        m_panning = true;
        m_lastPos = e->position().toPoint();
        setCursor(Qt::ClosedHandCursor);
        return;
    }
    if (m_simOn) {                                    // simulation : on manoeuvre, on n'édite pas
        if (e->button() == Qt::LeftButton) {
            const QList<QGraphicsItem *> hits = items(e->position().toPoint());
            for (QGraphicsItem *it : hits)
                if (auto *s = dynamic_cast<SymbolItem *>(it))
                    if (s->shape().contains(s->mapFromScene(mapToScene(e->position().toPoint()))) && m_sim->press(s)) {
                        m_simHeld = true;
                        break;
                    }
        }
        return;
    }
    if (!m_placeKind.isEmpty()) {                     // outil de placement (barre d'outils) : un clic pose
        const QString kind = m_placeKind;
        m_placeKind.clear();
        viewport()->setCursor(Qt::ArrowCursor);
        if (e->button() != Qt::LeftButton)
            return;
        if (SymbolItem *s = makeSymbol(kind)) {
            s->index = ++m_total;
            s->ref = s->prefix() + QString::number(++m_counts[s->prefix()]);
            s->setPos(snap(mapToScene(e->position().toPoint())));
            scene()->addItem(s);
            if (auto *rv = dynamic_cast<FolioLinkItem *>(s))
                if (!editRenvoi(rv, true)) {
                    delete rv;
                    return;
                }
            commit();
        }
        return;
    }
    if (m_wireMode) {
        if (e->button() == Qt::LeftButton)
            wireClick(mapToScene(e->position().toPoint()));
        else if (e->button() == Qt::RightButton)
            finishWire();
        return;
    }
    if (e->button() == Qt::LeftButton) {              // textes des symboles : cliquer-glisser pour les déplacer
        const QPointF sp = mapToScene(e->position().toPoint());
        int what = -1;
        if (SymbolItem *s = textAt(sp, &what)) {
            m_dragSym = s;
            m_dragWhat = what;
            m_dragStart = sp;
            m_dragOrig = what == 0 ? static_cast<FolioLinkItem *>(s)->labelRect().topLeft()
                         : what == 1 ? s->labelOff : s->xrefOff;
            viewport()->setCursor(Qt::SizeAllCursor);
            return;
        }
    }
    // début d'un éventuel déplacement : on note la géométrie de tous les fils (scène) pour garder les noeuds
    m_wireGeom.clear();
    if (e->button() == Qt::LeftButton)
        for (QGraphicsItem *it : scene()->items())
            if (auto *w = dynamic_cast<WireItem *>(it))
                m_wireGeom.insert(w, w->points().translated(w->pos()));
    QGraphicsView::mousePressEvent(e);
}

static bool onPolyline(const QPolygonF &pts, const QPointF &p)
{
    for (int i = 0; i + 1 < pts.size(); ++i) {
        const QPointF a = pts[i], b = pts[i + 1];
        if (qAbs(a.x() - b.x()) < 0.01 && qAbs(p.x() - a.x()) < 0.6 && p.y() >= qMin(a.y(), b.y()) - 0.6 && p.y() <= qMax(a.y(), b.y()) + 0.6) return true;
        if (qAbs(a.y() - b.y()) < 0.01 && qAbs(p.y() - a.y()) < 0.6 && p.x() >= qMin(a.x(), b.x()) - 0.6 && p.x() <= qMax(a.x(), b.x()) + 0.6) return true;
    }
    return false;
}

// Après un déplacement à la souris : les noeuds (bouts de fil piqués sur un autre fil) restent raccordés.
//  - un fil déplacé garde accroché le bout qui était posé sur un fil resté en place ;
//  - un fil resté en place dont un bout était posé sur un fil déplacé suit ce fil.
void SchemaView::keepJunctions()
{
    if (m_wireGeom.isEmpty()) return;
    QSet<WireItem *> alive;                           // fils encore présents (un fil a pu être supprimé entre-temps)
    for (QGraphicsItem *it : scene()->items())
        if (auto *w = dynamic_cast<WireItem *>(it)) alive.insert(w);
    for (auto it = m_wireGeom.begin(); it != m_wireGeom.end();)
        it = alive.contains(it.key()) ? std::next(it) : m_wireGeom.erase(it);
    QHash<WireItem *, QPointF> delta;
    for (auto it = m_wireGeom.cbegin(); it != m_wireGeom.cend(); ++it)
        if (!it.key()->pos().isNull()) delta.insert(it.key(), it.key()->pos());
    for (auto it = delta.cbegin(); it != delta.cend(); ++it) {
        WireItem *w = it.key();
        const QPolygonF old = m_wireGeom.value(w);
        w->bake();
        for (int e = 0; e < 2; ++e) {
            const bool first = e == 0;
            if (!w->hasFreeEnd(first)) continue;
            const QPointF p0 = first ? old.first() : old.last();
            for (auto o = m_wireGeom.cbegin(); o != m_wireGeom.cend(); ++o)
                if (o.key() != w && !delta.contains(o.key()) && onPolyline(o.value(), p0)) {
                    w->moveFreeEnd(first, p0);            // le noeud reste sur le fil fixe
                    break;
                }
        }
    }
    for (auto it = m_wireGeom.cbegin(); it != m_wireGeom.cend(); ++it) {
        WireItem *u = it.key();
        if (delta.contains(u) || u->points().size() < 2) continue;
        for (int e = 0; e < 2; ++e) {
            const bool first = e == 0;
            if (!u->hasFreeEnd(first)) continue;
            const QPointF p0 = first ? it.value().first() : it.value().last();
            const QPointF now = first ? u->points().first() : u->points().last();
            if (QLineF(p0, now).length() > 0.5) continue;  // bout déjà déplacé par ailleurs
            for (auto m = delta.cbegin(); m != delta.cend(); ++m)
                if (onPolyline(m_wireGeom.value(m.key()), p0)) {
                    const QPointF np = p0 + m.value();
                    if (onPolyline(m.key()->points(), np)) u->moveFreeEnd(first, np);
                    break;
                }
        }
    }
    m_wireGeom.clear();
}

void SchemaView::mouseMoveEvent(QMouseEvent *e)
{
    if (m_panning) {
        const QPoint pos = e->position().toPoint();
        const QPoint d = pos - m_lastPos;
        m_lastPos = pos;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - d.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - d.y());
        return;
    }
    if (m_dragSym) {
        const QPointF d = mapToScene(e->position().toPoint()) - m_dragStart;
        const QPointF o(qRound(m_dragOrig.x() + d.x()), qRound(m_dragOrig.y() + d.y()));
        if (m_dragWhat == 0) static_cast<FolioLinkItem *>(m_dragSym)->setLabelPos(o);
        else if (m_dragWhat == 1) m_dragSym->setLabelOff(o);
        else m_dragSym->setXrefOff(o);
        return;
    }
    if (!m_panning && !m_wireMode && e->buttons() == Qt::NoButton) {   // curseur « déplacer » au-dessus d'un texte
        int what = -1;
        const bool onText = textAt(mapToScene(e->position().toPoint()), &what) != nullptr;
        if (onText != m_hoverText) {
            m_hoverText = onText;
            viewport()->setCursor(onText ? Qt::SizeAllCursor : (m_placeKind.isEmpty() ? Qt::ArrowCursor : Qt::CrossCursor));
        }
    }
    if (m_wireMode && m_current) {
        QPointF p = snap(mapToScene(e->position().toPoint()));
        QPointF pin;
        if (nearPin(mapToScene(e->position().toPoint()), pin))
            p = pin;
        m_pts.last() = ortho(m_pts[m_pts.size() - 2], p);
        m_current->setPoints(m_pts);
        return;
    }
    QGraphicsView::mouseMoveEvent(e);
}

void SchemaView::mouseReleaseEvent(QMouseEvent *e)
{
    if (e->button() == Qt::MiddleButton && m_panning) {
        m_panning = false;
        viewport()->setCursor(m_wireMode ? Qt::CrossCursor : Qt::ArrowCursor);
        return;
    }
    if (m_simOn) {
        if (m_simHeld) {
            m_simHeld = false;
            m_sim->release();
        }
        return;
    }
    if (m_dragSym) {
        m_dragSym = nullptr;
        viewport()->setCursor(Qt::ArrowCursor);
        m_hoverText = false;
        commit();
        return;
    }
    if (m_wireMode)
        return;
    QGraphicsView::mouseReleaseEvent(e);
    keepJunctions();                                  // noeuds raccordés (avant de reporter les déplacements)
    for (QGraphicsItem *it : scene()->items())        // fils déplacés avec la sélection
        if (auto *w = dynamic_cast<WireItem *>(it)) {
            w->bake();
            w->orthogonalize();
        }
    commit();
}

void SchemaView::mouseDoubleClickEvent(QMouseEvent *e)
{
    const QPoint pos = e->position().toPoint();
    if (m_simOn) {                                    // simulation : double-clic sur un automate = visualisation
        if (e->button() == Qt::LeftButton) {
            if (auto *s = dynamic_cast<AutomateItem *>(itemAt(pos)))
                openPlcEditor(s);
            else
                mousePressEvent(e);                   // un double-clic rapide reste deux manoeuvres
        }
        return;
    }
    if (m_wireMode) {
        if (e->button() == Qt::LeftButton)
            wireClick(mapToScene(pos));
        return;
    }
    if (e->button() == Qt::LeftButton) {
        QGraphicsItem *hit = itemAt(pos);
        if (!dynamic_cast<SymbolItem *>(hit)) {         // double-clic sur un texte : propriétés de son symbole
            int what = -1;
            if (SymbolItem *s = textAt(mapToScene(pos), &what)) hit = s;
        }
        if (auto *rv = dynamic_cast<FolioLinkItem *>(hit)) {
            editRenvoi(rv, false);
            commit();
            return;
        }
        if (auto *s = dynamic_cast<SymbolItem *>(hit)) {
            if (dynamic_cast<AutomateItem *>(s)) {          // automate : éditeur de programme
                openPlcEditor(s);
                commit();
                return;
            }
            if (auto *li = dynamic_cast<LibItem *>(s)) {     // symbole d'électrotechnique : Champs 1 à 4, Broche, Réf. croisée
                ElectroPropertiesDialog dlg(li, this);
                dlg.exec();
            } else {
                PropertiesDialog dlg(s, this);
                dlg.exec();
            }
            commit();
            return;
        }
        if (auto *w = dynamic_cast<WireItem *>(hit)) {
            WireDialog dlg(w, this);
            dlg.exec();
            commit();
            return;
        }
    }
    if (e->button() == Qt::LeftButton && !itemAt(pos)) {
        SymbolItem *s = makeSymbol(m_kind);
        if (s) {
            s->index = ++m_total;
            s->ref = s->prefix() + QString::number(++m_counts[s->prefix()]);
            s->setPos(snap(mapToScene(pos)));
            scene()->addItem(s);
            if (auto *rv = dynamic_cast<FolioLinkItem *>(s))  // renvoi : nom et folio de destination tout de suite
                if (!editRenvoi(rv, true)) {
                    delete rv;
                    return;
                }
            commit();
        }
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(e);
}

void SchemaView::keyPressEvent(QKeyEvent *e)
{
    if (m_simOn) {                                    // pas d'édition pendant la simulation
        if (e->key() == Qt::Key_Escape)
            stopSim();
        return;
    }
    if (e->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) {
        QGraphicsView::keyPressEvent(e);
        return;
    }
    if (e->key() == Qt::Key_W) {
        setWireMode(!m_wireMode);
    } else if (e->key() == Qt::Key_N) {
        dumpNets();
    } else if (e->key() == Qt::Key_Escape || e->key() == Qt::Key_Return) {
        if (!m_placeKind.isEmpty()) {
            m_placeKind.clear();
            viewport()->setCursor(m_wireMode ? Qt::CrossCursor : Qt::ArrowCursor);
        } else if (e->key() == Qt::Key_Escape && m_wireMode && !m_current) {
            setWireMode(false);                         // Échap sans fil en cours : on quitte l'outil conducteur
        } else {
            finishWire();
        }
    } else if (e->key() == Qt::Key_R) {
        rotateSelection();
    } else if (e->key() == Qt::Key_Delete) {
        deleteSelection();
    } else {
        QGraphicsView::keyPressEvent(e);
    }
}

// ------------------------------------------------------------------
//  Netlist (touche N) et vérification (F9)
// ------------------------------------------------------------------
void SchemaView::dumpNets()
{
    QList<SymbolItem *> syms;
    QList<WireItem *> wires;
    collect(syms, wires);
    Schema *sc = buildSchema(syms, wires);

    QMap<int, QStringList> nets;
    QStringList floating;
    for (int c = 0; c < syms.size(); ++c) {
        for (int i = 0; i < syms[c]->pinCount(); ++i) {
            if (!syms[c]->pinActive(i))
                continue;
            const QString name = QString("%1.%2").arg(syms[c]->ref).arg(i + 1);
            const int n = schema_pin_net(sc, c, i);
            if (n >= 0) nets[n] << name;
            else        floating << name;
        }
    }

    QString text = QString(QCoreApplication::translate("Schema", "%1 net(s)\n\n")).arg(nets.size());
    for (auto it = nets.cbegin(); it != nets.cend(); ++it)
        text += QString(QCoreApplication::translate("Schema", "Net %1 : %2\n")).arg(it.key()).arg(it.value().join(", "));
    if (!floating.isEmpty())
        text += QString(QCoreApplication::translate("Schema", "\nNon connectées : %1")).arg(floating.join(", "));

    QMessageBox::information(this, QCoreApplication::translate("Schema", "Netlist (folio courant)"), text);
    schema_free(sc);
}

void SchemaView::verifyElectrical()
{
    struct Rec { QString kind, ref, bobine; };
    QList<Rec> recs;
    QStringList issues;

    forEachFolio([&](int f) {
        QList<SymbolItem *> syms;
        QList<WireItem *> all, wires;
        collect(syms, all);
        for (WireItem *w : std::as_const(all))
            if (w->points().size() >= 2)
                wires << w;
        for (const SymbolItem *s : std::as_const(syms))
            recs.append(Rec{s->kind(), s->ref.trimmed(), propOf(s, "Bobine")});

        Schema *sc = buildSchema(syms, wires);

        QStringList floating;
        for (int c = 0; c < syms.size(); ++c)
            for (int i = 0; i < syms[c]->pinCount(); ++i)
                if (syms[c]->pinActive(i) && schema_pin_net(sc, c, i) < 0)
                    floating << QString("%1.%2").arg(syms[c]->ref).arg(i + 1);
        if (!floating.isEmpty())
            issues << QString(QCoreApplication::translate("Schema", "Folio %1 : broches non connectées : %2")).arg(f + 1).arg(floating.join(", "));

        // un même net ne doit pas mélanger des natures de fils différentes
        QMap<int, QSet<QString>> nat;
        for (int w = 0; w < wires.size(); ++w) {
            if (wires[w]->nature() == "OTHER")
                continue;
            const int net = schema_wire_net(sc, w);
            if (net >= 0)
                nat[net] << wires[w]->nature();
        }
        for (auto it = nat.cbegin(); it != nat.cend(); ++it)
            if (it.value().size() > 1) {
                QStringList lab;
                for (const QString &n : it.value())
                    lab << wireNatureLabel(n);
                lab.sort();
                issues << QString(QCoreApplication::translate("Schema", "Folio %1 : un même net mélange %2.")).arg(f + 1).arg(lab.join(" et "));
            }
        schema_free(sc);
    });

    // cohérence des repères dans tout le projet
    QSet<QString> coils, contactors, thermals, used;
    for (const Rec &r : std::as_const(recs)) {
        const QString key = r.ref.toLower();
        const QString role = electroRole(r.kind);
        if (role == "coil") {
            if (coils.contains(key))
                issues << QString(QCoreApplication::translate("Schema", "Bobine « %1 » en double.")).arg(r.ref);
            coils << key;
        } else if (role == "thermal") {
            thermals << key;
        }
    }
    for (const Rec &r : std::as_const(recs)) {
        const QString role = electroRole(r.kind);
        if (role != "contact" && role != "thcontact" && role != "power")
            continue;
        QString key = r.bobine.toLower();
        if (role == "power" && key.isEmpty())
            key = r.ref.toLower();                    // anciens contacteurs : même repère que la bobine
        if (key.isEmpty()) {
            issues << QString(QCoreApplication::translate("Schema", "Contact sans bobine associée (%1).")).arg(r.ref);
            continue;
        }
        if (role == "power") {
            contactors << key;
            continue;
        }
        const bool ok = (role == "thcontact") ? thermals.contains(key) : coils.contains(key);
        if (!ok)
            issues << QString(QCoreApplication::translate("Schema", "Contact « %1 » : aucun repère « %2 » dans le projet."))
                          .arg(r.ref, r.bobine);
        used << key;
    }
    for (const Rec &r : std::as_const(recs)) {
        const QString key = r.ref.toLower();
        const QString role = electroRole(r.kind);
        if (role == "coil" && !used.contains(key) && !contactors.contains(key))
            issues << QString(QCoreApplication::translate("Schema", "Bobine « %1 » : aucun contact ni pôle de puissance associé.")).arg(r.ref);
        if (role == "thermal" && !used.contains(key))
            issues << QString(QCoreApplication::translate("Schema", "Relais thermique « %1 » : aucun contact thermique associé.")).arg(r.ref);
    }

    QMessageBox::information(this, QCoreApplication::translate("Schema", "Vérification du projet"),
                             issues.isEmpty() ? QString(QCoreApplication::translate("Schema", "Aucun problème détecté."))
                                              : issues.join("\n"));
}
// ------------------------------------------------------------------
//  Simulation interactive (électrotechnique)
// ------------------------------------------------------------------
void SchemaView::simClearTemp()
{
    qDeleteAll(m_simTempWires);
    m_simTempWires.clear();
    qDeleteAll(m_simTempSyms);
    m_simTempSyms.clear();
}

void SchemaView::simRebuild()
{
    simClearTemp();
    QList<ElecSim::Folio> fl;
    for (int f = 0; f < m_folios.size(); ++f) {
        ElecSim::Folio fo;
        if (f == m_folio) {
            collect(fo.syms, fo.wires);
            fo.shown = true;
            for (SymbolItem *s : std::as_const(fo.syms)) {
                s->setFlag(QGraphicsItem::ItemIsMovable, false);
                s->setFlag(QGraphicsItem::ItemIsSelectable, false);
            }
            for (WireItem *w : std::as_const(fo.wires))
                w->setFlag(QGraphicsItem::ItemIsSelectable, false);
        } else {
            // autres folios : objets temporaires, hors scène (seules comptent les positions)
            const QJsonObject root = QJsonDocument::fromJson(m_folios[f].state).object();
            for (const QJsonValue &v : root["components"].toArray()) {
                const QJsonObject o = v.toObject();
                SymbolItem *s = makeSymbol(o["kind"].toString());
                if (!s) continue;
                s->ref = o["ref"].toString();
                s->index = o["index"].toInt();
                for (const QJsonValue &pv : o["props"].toArray()) {
                    const QJsonObject po = pv.toObject();
                    for (Prop &pr : s->props)
                        if (pr.name == po["name"].toString())
                            pr.value = po["value"].toString();
                }
                s->setRotation(o["rotation"].toDouble());
                s->setPos(o["x"].toDouble(), o["y"].toDouble());
                m_simTempSyms << s;
                fo.syms << s;
            }
            for (const QJsonValue &v : root["wires"].toArray()) {
                QPolygonF poly;
                for (const QJsonValue &pv : v.toObject()["points"].toArray()) {
                    const QJsonArray xy = pv.toArray();
                    poly << QPointF(xy.at(0).toDouble(), xy.at(1).toDouble());
                }
                if (poly.size() < 2) continue;
                auto *w = new WireItem;
                w->setPoints(poly);
                m_simTempWires << w;
                fo.wires << w;
            }
        }
        fl << fo;
    }
    m_sim->setFolios(fl);
    viewport()->update();
}

void SchemaView::startSim()
{
    if (m_simOn)
        return;
    cancelWire();
    setWireMode(false);
    commit();
    storeCurrent();
    scene()->clearSelection();
    if (!m_sim) {
        m_sim = new ElecSim(this);
        connect(m_sim, &ElecSim::changed, this, [this] { viewport()->update(); });
        connect(m_sim, &ElecSim::message, this, &SchemaView::simMessage);
    }
    m_simOn = true;
    setDragMode(NoDrag);
    simRebuild();
    m_sim->setSupplyMap(m_simSupply);
    if (!m_sim->hasSource() && m_simSupply.isEmpty()) {
        // pas de symbole « Arrivée réseau » : on propose les bornes d'arrivée du bornier
        if (m_sim->supplyCandidates().isEmpty()) {
            QMessageBox::information(this, QCoreApplication::translate("Schema", "Simulation"),
                QCoreApplication::translate("Schema", "Le schéma n'a pas de source : rien ne pourra être alimenté.\n\n"
                "Ajoutez un symbole « Arrivée réseau » (bibliothèque Sources : L1 L2 L3 N PE), une "
                "alimentation ou une batterie, ou un bornier d'arrivée dont un côté est libre."));
        } else {
            editSimSupply();
        }
    }
    m_sim->start();
    emit simStateChanged(true);
    emit simMessage(QCoreApplication::translate("Schema", "Simulation en cours : cliquez sur les boutons, commutateurs et disjoncteurs (bleu). "
                    "Échap pour arrêter."));
}

void SchemaView::stopSim()
{
    if (!m_simOn)
        return;
    m_sim->stop();
    m_simOn = false;
    m_simHeld = false;
    simClearTemp();
    setDragMode(RubberBandDrag);
    QList<SymbolItem *> syms;
    QList<WireItem *> wires;
    collect(syms, wires);
    for (SymbolItem *s : std::as_const(syms)) {
        s->setFlag(QGraphicsItem::ItemIsMovable, true);
        s->setFlag(QGraphicsItem::ItemIsSelectable, true);
    }
    for (WireItem *w : std::as_const(wires))
        w->setFlag(QGraphicsItem::ItemIsSelectable, true);
    viewport()->update();
    commit();                                         // programme d'automate modifié pendant la simulation
    emit simStateChanged(false);
    emit simMessage(QCoreApplication::translate("Schema", "Simulation arrêtée."));
}

void SchemaView::openPlcEditor(SymbolItem *s)
{
    auto *pl = dynamic_cast<AutomateItem *>(s);
    if (!pl)
        return;
    PlcRuntime *rt = (m_simOn && m_sim) ? m_sim->plcRuntime(pl->index) : nullptr;
    PlcEditorDialog dlg(pl, rt, this);
    if (dlg.exec() == QDialog::Accepted && dlg.modified()) {
        pl->setProgramText(dlg.programText());
        if (m_simOn && m_sim)
            m_sim->reloadPlc(pl->index);
    }
}

bool SchemaView::editSimSupply()
{
    const bool wasOn = m_simOn;
    if (!m_sim) {
        m_sim = new ElecSim(this);
        connect(m_sim, &ElecSim::changed, this, [this] { viewport()->update(); });
        connect(m_sim, &ElecSim::message, this, &SchemaView::simMessage);
    }
    if (!wasOn) {
        commit();
        storeCurrent();
        m_simOn = true;               // simRebuild gèle les objets : on les rend ensuite
        simRebuild();
    }
    const QList<ElecSim::SupplyTerm> cands = m_sim->supplyCandidates();
    QDialog d(this);
    d.setWindowTitle(QCoreApplication::translate("Schema", "Alimentation du schéma"));
    auto *lay = new QVBoxLayout(&d);
    auto *info = new QLabel(
        QCoreApplication::translate("Schema", "<b>Bornes d'arrivée</b> : le schéma n'a pas de symbole « Arrivée réseau », il est alimenté par "
        "ses borniers. Indiquez le potentiel amené sur chaque borne libre d'un côté "
        "(comme le réseau du pupitre dans Schémaplic)."));
    info->setWordWrap(true);
    lay->addWidget(info);
    auto *form = new QFormLayout;
    QList<QPair<QString, QComboBox *>> rows;
    const QStringList pots = {QCoreApplication::translate("Schema", "(non raccordée)"), "L1", "L2", "L3", "N", "PE", "+24V", "0V"};
    for (const ElecSim::SupplyTerm &t : cands) {
        auto *cb = new QComboBox;
        cb->addItems(pots);
        QString v = m_simSupply.value(t.key, m_simSupply.isEmpty() ? t.guess : QString());
        const int idx = pots.indexOf(v);
        cb->setCurrentIndex(idx > 0 ? idx : 0);
        form->addRow(QString(QCoreApplication::translate("Schema", "Bornier %1, borne %2")).arg(t.key.section(':', 0, 0), t.key.section(':', 1)), cb);
        rows << qMakePair(t.key, cb);
    }
    if (cands.isEmpty())
        form->addRow(new QLabel(QCoreApplication::translate("Schema", "Aucun bornier d'arrivée (borne reliée d'un seul côté) n'a été trouvé.")));
    lay->addLayout(form);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    const bool ok = d.exec() == QDialog::Accepted;
    if (ok) {
        m_simSupply.clear();
        for (const auto &r : rows)
            if (r.second->currentIndex() > 0) m_simSupply.insert(r.first, r.second->currentText());
        m_sim->setSupplyMap(m_simSupply);
        m_dirty = true;
        emit stateChanged();
    }
    if (!wasOn) {
        m_simOn = false;
        simClearTemp();
        QList<SymbolItem *> syms;
        QList<WireItem *> wires;
        collect(syms, wires);
        for (SymbolItem *s : std::as_const(syms)) {
            s->setFlag(QGraphicsItem::ItemIsMovable, true);
            s->setFlag(QGraphicsItem::ItemIsSelectable, true);
        }
        for (WireItem *w : std::as_const(wires)) w->setFlag(QGraphicsItem::ItemIsSelectable, true);
    }
    return ok;
}
