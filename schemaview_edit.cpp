// Voltix - fonctions d'édition façon WinRelais : couper / copier / coller, outils de placement,
// opérations sur les folios (insérer, dupliquer, effacer, classer, copier à partir de...),
// numérotation du schéma, liste des objets.
#include "schemaview.h"
#include "catalog.h"
#include "elib.h"
#include "foliolink.h"
#include "propertiesdialog.h"
#include "sheet.h"
#include "symbolitem.h"
#include "wireitem.h"

#include <QCoreApplication>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <QtMath>
#include <QClipboard>
#include <QCursor>
#include <QGraphicsScene>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeData>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

static const char *kClipMime = "application/x-voltix-items";

// repère « KM12 » -> préfixe « KM » et numéro 12 (numéro -1 si le repère ne finit pas par un nombre)
static void splitRef(const QString &ref, QString &prefix, int &num)
{
    int d = int(ref.size());
    while (d > 0 && ref[d - 1].isDigit())
        --d;
    prefix = ref.left(d);
    num = (d < ref.size() && d > 0) ? ref.mid(d).toInt() : -1;
}

static QString propIn(const QJsonObject &o, const QString &name)
{
    for (const QJsonValue &pv : o["props"].toArray())
        if (pv.toObject()["name"].toString() == name)
            return pv.toObject()["value"].toString();
    return QString();
}

static void setPropIn(QJsonObject &o, const QString &name, const QString &value)
{
    QJsonArray pa = o["props"].toArray();
    for (int i = 0; i < pa.size(); ++i) {
        QJsonObject po = pa[i].toObject();
        if (po["name"].toString() == name) {
            po["value"] = value;
            pa[i] = po;
        }
    }
    o["props"] = pa;
}

static bool isMasterRole(const QString &role) { return role == "coil" || role == "thermal" || role == "breaker"; }
static bool isSlaveRole(const QString &role) { return role == "contact" || role == "power" || role == "thcontact"; }

// ------------------------------------------------------------------
//  Sélection, presse-papiers
// ------------------------------------------------------------------
bool SchemaView::hasSelection() const
{
    for (QGraphicsItem *it : scene()->selectedItems())
        if (dynamic_cast<SymbolItem *>(it) || dynamic_cast<WireItem *>(it))
            return true;
    return false;
}

void SchemaView::selectAllItems()
{
    if (m_simOn) return;
    for (QGraphicsItem *it : scene()->items())
        if (dynamic_cast<SymbolItem *>(it) || dynamic_cast<WireItem *>(it))
            it->setSelected(true);
}

void SchemaView::clearSelectionItems()
{
    scene()->clearSelection();
}

void SchemaView::deleteSelection()
{
    if (m_simOn) return;
    const auto items = scene()->selectedItems();
    // les fils d'abord : un symbole détruit détache ses fils, pas l'inverse
    for (QGraphicsItem *it : items)
        if (dynamic_cast<WireItem *>(it))
            delete it;
    for (QGraphicsItem *it : scene()->selectedItems())
        if (dynamic_cast<SymbolItem *>(it))
            delete it;
    commit();
}

void SchemaView::rotateSelection()
{
    if (m_simOn) return;
    for (QGraphicsItem *it : scene()->selectedItems()) {
        if (auto *s = dynamic_cast<SymbolItem *>(it)) {
            s->setRotation(s->rotation() + 90);
            s->updateWires();
        }
    }
    commit();
}

void SchemaView::copySelection()
{
    if (m_simOn) return;
    QList<SymbolItem *> syms;
    QList<WireItem *> wires;
    for (QGraphicsItem *it : scene()->selectedItems()) {
        if (auto *s = dynamic_cast<SymbolItem *>(it)) syms << s;
        else if (auto *w = dynamic_cast<WireItem *>(it)) wires << w;
    }
    // les fils qui relient deux symboles copiés suivent leurs symboles
    for (QGraphicsItem *it : scene()->items())
        if (auto *w = dynamic_cast<WireItem *>(it))
            if (!wires.contains(w) && w->symA() && w->symB() && syms.contains(w->symA()) && syms.contains(w->symB()))
                wires << w;
    if (syms.isEmpty() && wires.isEmpty())
        return;

    QHash<SymbolItem *, int> pos;
    QJsonArray comps;
    for (int i = 0; i < syms.size(); ++i) {
        SymbolItem *s = syms[i];
        pos[s] = i;
        QJsonObject o;
        o["kind"] = s->kind();
        o["ref"] = s->ref;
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
    QJsonArray ws;
    for (WireItem *w : std::as_const(wires)) {
        QJsonArray pts;
        for (const QPointF &p : w->points())
            pts.append(QJsonArray{p.x(), p.y()});
        QJsonObject o;
        o["points"] = pts;
        o["nature"] = w->nature();
        o["color"] = w->color().name();
        o["section"] = w->section();
        o["mark"] = w->mark();
        if (w->symA() && pos.contains(w->symA())) o["a"] = QJsonObject{{"comp", pos[w->symA()]}, {"pin", w->pinA()}};
        if (w->symB() && pos.contains(w->symB())) o["b"] = QJsonObject{{"comp", pos[w->symB()]}, {"pin", w->pinB()}};
        ws.append(o);
    }
    QJsonObject root;
    root["format"] = "voltix-clip";
    root["module"] = m_module;
    root["components"] = comps;
    root["wires"] = ws;
    auto *md = new QMimeData;
    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Compact);
    md->setData(kClipMime, data);
    md->setText(QString(QCoreApplication::translate("Schema", "Voltix : %1 symbole(s), %2 fil(s)")).arg(syms.size()).arg(wires.size()));
    QApplication::clipboard()->setMimeData(md);
    m_pasteCount = 0;
    emit simMessage(QString(QCoreApplication::translate("Schema", "Copié : %1 symbole(s), %2 fil(s).")).arg(syms.size()).arg(wires.size()));
}

void SchemaView::cutSelection()
{
    if (m_simOn || !hasSelection()) return;
    copySelection();
    deleteSelection();
}

bool SchemaView::canPaste() const
{
    const QMimeData *md = QApplication::clipboard()->mimeData();
    return md && md->hasFormat(kClipMime);
}

// tous les repères du projet (folios enregistrés + scène du folio courant)
QSet<QString> SchemaView::usedRefs() const
{
    QSet<QString> used;
    for (int f = 0; f < m_folios.size(); ++f) {
        if (f == m_folio) continue;
        for (const QJsonValue &v : QJsonDocument::fromJson(m_folios[f].state).object()["components"].toArray())
            used.insert(v.toObject()["ref"].toString().trimmed().toUpper());
    }
    for (QGraphicsItem *it : scene()->items())
        if (auto *s = dynamic_cast<SymbolItem *>(it))
            used.insert(s->ref.trimmed().toUpper());
    return used;
}

void SchemaView::paste()
{
    if (m_simOn) return;
    const QMimeData *md = QApplication::clipboard()->mimeData();
    if (!md || !md->hasFormat(kClipMime))
        return;
    pasteData(md->data(kClipMime), false);
}

void SchemaView::pasteData(const QByteArray &data, bool samePlace)
{
    const QJsonObject root = QJsonDocument::fromJson(data).object();
    if (root["format"].toString() != "voltix-clip")
        return;
    const QJsonArray comps = root["components"].toArray();
    const QJsonArray ws = root["wires"].toArray();

    // décalage : centré sous la souris si elle est sur le schéma, sinon en escalier
    QRectF box;
    for (const QJsonValue &v : comps) {
        const QJsonObject o = v.toObject();
        box |= QRectF(o["x"].toDouble() - 1, o["y"].toDouble() - 1, 2, 2);
    }
    for (const QJsonValue &v : ws)
        for (const QJsonValue &pv : v.toObject()["points"].toArray())
            box |= QRectF(pv.toArray().at(0).toDouble() - 1, pv.toArray().at(1).toDouble() - 1, 2, 2);
    QPointF off;
    const QPoint mouse = viewport()->mapFromGlobal(QCursor::pos());
    if (samePlace) {
        off = QPointF(0, 0);
    } else if (viewport()->rect().contains(mouse)) {
        const QPointF c = mapToScene(mouse) - box.center();
        off = QPointF(qRound(c.x() / 20.0) * 20.0, qRound(c.y() / 20.0) * 20.0);
    } else {
        ++m_pasteCount;
        off = QPointF(40, 40) * m_pasteCount;
    }

    // nouveaux repères : un groupe (même repère) est renuméroté s'il existe déjà dans le projet
    // et qu'il contient autre chose que des contacts (des contacts seuls restent liés à leur bobine)
    const QSet<QString> used = usedRefs();
    QHash<QString, QList<int>> groups;
    for (int i = 0; i < comps.size(); ++i) {
        const QString r = comps[i].toObject()["ref"].toString().trimmed().toUpper();
        if (!r.isEmpty())
            groups[r] << i;
    }
    QHash<QString, QString> rename;                    // ancien repère (majuscules) -> nouveau
    QSet<QString> taken = used;
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        if (!used.contains(it.key()))
            continue;
        bool onlySlaves = true;
        for (int i : it.value()) {
            const QString kind = comps[i].toObject()["kind"].toString();
            if (!isSlaveRole(electroRole(kind)) || kind == "e_renvoi")
                onlySlaves = false;
        }
        if (onlySlaves)
            continue;
        QString pfx;
        int num;
        splitRef(comps[it.value().first()].toObject()["ref"].toString().trimmed(), pfx, num);
        if (pfx.isEmpty())
            continue;
        int n = qMax(1, m_counts.value(pfx) + 1);
        while (taken.contains(QString("%1%2").arg(pfx).arg(n).toUpper()))
            ++n;
        const QString nr = QString("%1%2").arg(pfx).arg(n);
        m_counts[pfx] = qMax(m_counts.value(pfx), n);
        taken.insert(nr.toUpper());
        rename.insert(it.key(), nr);
    }

    scene()->clearSelection();
    QList<SymbolItem *> made;
    for (const QJsonValue &v : comps) {
        const QJsonObject o = v.toObject();
        SymbolItem *s = makeSymbol(o["kind"].toString());
        if (!s) {
            made << nullptr;
            continue;
        }
        const QString oldRef = o["ref"].toString().trimmed();
        s->ref = rename.value(oldRef.toUpper(), oldRef);
        s->index = ++m_total;
        s->showRef = o["showRef"].toBool(s->showRef);
        s->labelOff = QPointF(o["lx"].toDouble(), o["ly"].toDouble());
        s->xrefOff = QPointF(o["tx"].toDouble(), o["ty"].toDouble());
        for (const QJsonValue &pv : o["props"].toArray()) {
            const QJsonObject po = pv.toObject();
            for (Prop &pr : s->props)
                if (pr.name == po["name"].toString()) {
                    pr.value = po["value"].toString();
                    if (pr.name == "Bobine" && rename.contains(pr.value.trimmed().toUpper()))
                        pr.value = rename.value(pr.value.trimmed().toUpper());
                    pr.show = po["show"].toBool();
                }
        }
        s->setRotation(o["rotation"].toDouble());
        s->setPos(QPointF(o["x"].toDouble(), o["y"].toDouble()) + off);
        scene()->addItem(s);
        s->setSelected(true);
        made << s;
    }
    for (const QJsonValue &v : ws) {
        const QJsonObject o = v.toObject();
        QPolygonF poly;
        for (const QJsonValue &pv : o["points"].toArray())
            poly << QPointF(pv.toArray().at(0).toDouble(), pv.toArray().at(1).toDouble()) + off;
        if (poly.size() < 2)
            continue;
        auto endOf = [&](const QJsonValue &e, SymbolItem *&s, int &pin) {
            s = nullptr;
            pin = -1;
            if (!e.isObject()) return;
            const int c = e.toObject()["comp"].toInt(-1);
            const int p = e.toObject()["pin"].toInt(-1);
            if (c < 0 || c >= made.size() || !made[c] || p < 0 || p >= made[c]->pinCount()) return;
            s = made[c];
            pin = p;
        };
        SymbolItem *sa, *sb;
        int pa, pb;
        endOf(o["a"], sa, pa);
        endOf(o["b"], sb, pb);
        auto *w = new WireItem;
        w->setPoints(poly);
        w->setNature(o["nature"].toString("OTHER"));
        const QColor c(o["color"].toString());
        if (c.isValid()) w->setColor(c);
        w->setSection(o["section"].toString());
        w->setMark(o["mark"].toString());
        scene()->addItem(w);
        w->setEnds(sa, pa, sb, pb);
        w->setSelected(true);
    }
    commit();
    emit simMessage(rename.isEmpty() ? QString(QCoreApplication::translate("Schema", "Collé."))
                                     : QString(QCoreApplication::translate("Schema", "Collé ; nouveaux repères : %1.")).arg(QStringList(rename.values()).join(", ")));
}

// ------------------------------------------------------------------
//  Outils de placement (barre d'outils)
// ------------------------------------------------------------------
void SchemaView::setWireTool(bool on)
{
    if (m_simOn) return;
    m_placeKind.clear();
    setWireMode(on);
}

void SchemaView::placeOnce(const QString &kind)
{
    if (m_simOn) return;
    setWireMode(false);
    m_placeKind = kind;
    viewport()->setCursor(Qt::CrossCursor);
    emit simMessage(QString(QCoreApplication::translate("Schema", "%1 : cliquez dans le folio pour le placer (Échap pour annuler).")).arg(entryName(kind)));
}

// ------------------------------------------------------------------
//  Folios
// ------------------------------------------------------------------
void SchemaView::insertFolio()
{
    commit();
    storeCurrent();
    Folio f;
    f.title = QString(QCoreApplication::translate("Schema", "Folio %1")).arg(m_folios.size() + 1);
    f.state = emptyState();
    m_folios.insert(m_folio + 1, f);
    m_dirty = true;
    loadFolio(m_folio + 1);
    updateCrossRefs();
    emit foliosChanged();
    emit stateChanged();
}

void SchemaView::duplicateFolio()
{
    commit();
    storeCurrent();
    Folio f;
    f.title = m_folios[m_folio].title + QCoreApplication::translate("Schema", " (copie)");
    // copie : les repères sont gardés (un folio dupliqué sert souvent de variante) ; Numéroter les rend uniques
    f.state = m_folios[m_folio].state;
    m_folios.insert(m_folio + 1, f);
    m_dirty = true;
    loadFolio(m_folio + 1);
    updateCrossRefs();
    emit foliosChanged();
    emit stateChanged();
}

void SchemaView::clearFolio()
{
    if (m_simOn) return;
    const auto items = scene()->items();
    for (QGraphicsItem *it : items)
        if (dynamic_cast<WireItem *>(it))
            delete it;
    for (QGraphicsItem *it : scene()->items())
        if (dynamic_cast<SymbolItem *>(it))
            delete it;
    commit();
}

bool SchemaView::moveFolio(int delta)
{
    const int to = m_folio + delta;
    if (to < 0 || to >= m_folios.size())
        return false;
    commit();
    storeCurrent();
    m_folios.move(m_folio, to);
    m_folio = to;
    applySheet(m_folio);
    m_dirty = true;
    updateCrossRefs();
    emit foliosChanged();
    emit stateChanged();
    return true;
}

void SchemaView::copyFolioFrom(int src)
{
    if (src < 0 || src >= m_folios.size() || src == m_folio || m_simOn)
        return;
    commit();
    storeCurrent();
    // on ajoute le contenu de l'autre folio à celui-ci, comme un collage (repères renumérotés si besoin)
    const QJsonObject st = QJsonDocument::fromJson(m_folios[src].state).object();
    QJsonObject clip;
    clip["format"] = "voltix-clip";
    clip["components"] = st["components"];
    clip["wires"] = st["wires"];
    pasteData(QJsonDocument(clip).toJson(QJsonDocument::Compact), true);
}

// ------------------------------------------------------------------
//  Numérotation du schéma
// ------------------------------------------------------------------
// Repères renumérotés par préfixe (KM1, KM2...) dans l'ordre folio, colonne, puis de haut en bas.
// Tous les symboles qui portent un même repère (bobine et ses contacts, bornes d'un bornier...) gardent
// un repère commun ; les champs « Bobine » des contacts suivent.
int SchemaView::renumber(bool allFolios)
{
    if (m_simOn) return 0;
    commit();
    storeCurrent();
    struct It { int folio, comp; QString col; qreal y, x; QString ref, kind; };
    QList<QJsonObject> roots;
    QList<It> items;
    for (int f = 0; f < m_folios.size(); ++f) {
        roots << QJsonDocument::fromJson(m_folios[f].state).object();
        const QJsonArray comps = roots[f]["components"].toArray();
        for (int c = 0; c < comps.size(); ++c) {
            const QJsonObject o = comps[c].toObject();
            items.append({f, c, SheetItem::columnOf(m_pi, o["x"].toDouble()), o["y"].toDouble(), o["x"].toDouble(),
                          o["ref"].toString().trimmed(), o["kind"].toString()});
        }
    }
    // groupes par repère ; un groupe est « dans la portée » si tous ses symboles sont dans les folios choisis
    QHash<QString, QList<int>> groups;
    for (int i = 0; i < items.size(); ++i)
        if (!items[i].ref.isEmpty() && items[i].kind != "e_renvoi")
            groups[items[i].ref.toUpper()] << i;
    QHash<QString, QSet<int>> reserved;                // préfixe -> numéros gardés (hors portée)
    struct G { QString key, prefix; int anchor; };
    QList<G> todo;
    for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
        QString pfx;
        int num;
        splitRef(items[it.value().first()].ref, pfx, num);
        bool inScope = true;
        for (int i : it.value())
            if (!allFolios && items[i].folio != m_folio) inScope = false;
        if (pfx.isEmpty() || num < 0 || !inScope) {
            if (!pfx.isEmpty() && num >= 0) reserved[pfx.toUpper()].insert(num);
            continue;
        }
        // emplacement de référence : le maître (bobine) s'il existe, sinon le premier symbole
        int anchor = it.value().first();
        for (int i : it.value())
            if (isMasterRole(electroRole(items[i].kind))) { anchor = i; break; }
        for (int i : it.value())
            if (!isMasterRole(electroRole(items[anchor].kind))) {
                const It &a = items[anchor], &b = items[i];
                if (std::make_tuple(b.folio, b.col, b.y, b.x) < std::make_tuple(a.folio, a.col, a.y, a.x)) anchor = i;
            }
        todo.append({it.key(), pfx, anchor});
    }
    std::sort(todo.begin(), todo.end(), [&](const G &a, const G &b) {
        const It &x = items[a.anchor], &y = items[b.anchor];
        return std::make_tuple(x.folio, x.col.size(), x.col, x.y, x.x) < std::make_tuple(y.folio, y.col.size(), y.col, y.y, y.x);
    });
    QHash<QString, QString> rename;
    QHash<QString, int> next;
    for (const G &g : std::as_const(todo)) {
        const QString P = g.prefix.toUpper();
        int n = next.value(P, 0) + 1;
        while (reserved.value(P).contains(n)) ++n;
        next[P] = n;
        rename.insert(g.key, QString("%1%2").arg(g.prefix).arg(n));
    }
    int changed = 0;
    for (int f = 0; f < roots.size(); ++f) {
        QJsonArray comps = roots[f]["components"].toArray();
        bool touched = false;
        for (int c = 0; c < comps.size(); ++c) {
            QJsonObject o = comps[c].toObject();
            const QString r = o["ref"].toString().trimmed().toUpper();
            if (rename.contains(r) && rename[r] != o["ref"].toString()) {
                o["ref"] = rename[r];
                touched = true;
                ++changed;
            }
            const QString bob = propIn(o, "Bobine").trimmed().toUpper();
            if (!bob.isEmpty() && rename.contains(bob)) {
                setPropIn(o, "Bobine", rename[bob]);
                touched = true;
            }
            comps[c] = o;
        }
        if (!touched) continue;
        roots[f]["components"] = comps;
        const QByteArray st = QJsonDocument(roots[f]).toJson();
        if (f == m_folio) {
            m_undo.append(m_currentState);
            m_redo.clear();
            m_currentState = st;
        } else {
            m_folios[f].undo.append(m_folios[f].state);
            m_folios[f].redo.clear();
        }
        m_folios[f].state = st;
    }
    // bornes d'arrivée de la simulation : « X1:2 » suit le bornier renuméroté
    QHash<QString, QString> sup;
    for (auto it = m_simSupply.cbegin(); it != m_simSupply.cend(); ++it) {
        const int c = int(it.key().indexOf(':'));
        const QString r = it.key().left(c).toUpper();
        sup.insert(rename.contains(r) ? rename[r] + it.key().mid(c) : it.key(), it.value());
    }
    m_simSupply = sup;
    resetCounters();
    for (const Folio &f : std::as_const(m_folios))
        scanCounters(f.state);
    deserialize(m_currentState, false);
    applySheet(m_folio);
    if (changed) m_dirty = true;
    emit stateChanged();
    return changed;
}

// ------------------------------------------------------------------
//  Liste des objets (tous les folios)
// ------------------------------------------------------------------
QList<QStringList> SchemaView::objectList()
{
    commit();
    storeCurrent();
    QList<QStringList> rows;
    for (int f = 0; f < m_folios.size(); ++f) {
        const QJsonArray comps = QJsonDocument::fromJson(m_folios[f].state).object()["components"].toArray();
        for (const QJsonValue &v : comps) {
            const QJsonObject o = v.toObject();
            const QString kind = o["kind"].toString();
            QString name = entryName(kind);
            if (name.isEmpty() || name == kind) {
                if (const LibSpec *ls = libFind(kind)) name = QString::fromUtf8(ls->name);
                else name = kind;
            }
            name = libTr(name);
            QString val = propIn(o, "Valeur");
            if (kind == "e_renvoi") val = propIn(o, "Nom");
            const QString bob = propIn(o, "Bobine");
            rows << QStringList{QString("%1").arg(f + 1, 2, 10, QChar('0')),
                                SheetItem::columnOf(m_pi, o["x"].toDouble()),
                                o["ref"].toString(), name, val, bob, electroRole(kind), kind};
        }
    }
    return rows;
}

// ------------------------------------------------------------------
//  Renvois de folio
// ------------------------------------------------------------------
QStringList SchemaView::folioLabels() const
{
    QStringList l;
    for (int i = 0; i < m_folios.size(); ++i)
        l << QString("%1 - %2").arg(i + 1, 2, 10, QChar('0')).arg(m_folios[i].title);
    return l;
}

// noms de renvoi déjà utilisés dans le projet
QStringList SchemaView::renvoiNames() const
{
    QSet<QString> set;
    for (int f = 0; f < m_folios.size(); ++f) {
        if (f == m_folio) continue;
        for (const QJsonValue &v : QJsonDocument::fromJson(m_folios[f].state).object()["components"].toArray())
            if (v.toObject()["kind"].toString() == "e_renvoi")
                set.insert(propIn(v.toObject(), "Nom").trimmed());
    }
    for (QGraphicsItem *it : scene()->items())
        if (auto *rv = dynamic_cast<FolioLinkItem *>(it))
            set.insert(rv->name());
    set.remove(QString());
    QStringList l(set.begin(), set.end());
    l.sort(Qt::CaseInsensitive);
    return l;
}

// le folio « f » contient-il un renvoi de ce nom ?
bool SchemaView::folioHasRenvoi(int f, const QString &name) const
{
    if (f == m_folio) {
        for (QGraphicsItem *it : scene()->items())
            if (auto *rv = dynamic_cast<FolioLinkItem *>(it))
                if (rv->name().compare(name, Qt::CaseInsensitive) == 0) return true;
        return false;
    }
    for (const QJsonValue &v : QJsonDocument::fromJson(m_folios[f].state).object()["components"].toArray())
        if (v.toObject()["kind"].toString() == "e_renvoi"
            && propIn(v.toObject(), "Nom").trimmed().compare(name, Qt::CaseInsensitive) == 0)
            return true;
    return false;
}

int SchemaView::appendFolio()
{
    storeCurrent();
    Folio f;
    f.title = QString(QCoreApplication::translate("Schema", "Folio %1")).arg(m_folios.size() + 1);
    f.state = emptyState();
    m_folios.append(f);
    m_dirty = true;
    applySheet(m_folio);
    emit foliosChanged();
    return int(m_folios.size()) - 1;
}

// renvoi « arrivée » posé dans un autre folio, sur le bord gauche, à la hauteur donnée (place libre)
void SchemaView::addArrivalRenvoi(int f, const QString &name, qreal y, bool showText)
{
    if (f < 0 || f >= m_folios.size() || f == m_folio || folioHasRenvoi(f, name))
        return;
    QJsonObject root = QJsonDocument::fromJson(m_folios[f].state).object();
    QJsonArray comps = root["components"].toArray();
    const qreal x = SheetItem::refRect(m_pi).left() + 100;
    const QRectF area = SheetItem::refRect(m_pi);
    y = qRound(y / 20.0) * 20.0;
    auto taken = [&](qreal yy) {
        for (const QJsonValue &v : std::as_const(comps)) {
            const QJsonObject o = v.toObject();
            if (o["kind"].toString() == "e_renvoi" && qAbs(o["x"].toDouble() - x) < 1 && qAbs(o["y"].toDouble() - yy) < 30)
                return true;
        }
        return false;
    };
    for (int k = 0; k < 200 && taken(y); ++k) {
        y += 40;
        if (y > area.bottom() - 40) y = area.top() + 60;
    }
    QJsonObject o;
    o["kind"] = "e_renvoi";
    o["ref"] = QString("RV%1").arg(++m_counts["RV"]);
    o["index"] = ++m_total;
    o["x"] = x;
    o["y"] = y;
    o["rotation"] = 180.0;
    o["showRef"] = false;
    QJsonArray pa;
    auto prop = [&](const QString &n, const QString &v) { pa.append(QJsonObject{{"name", n}, {"value", v}, {"show", false}}); };
    prop("Nom", name);
    prop("Sens", "Arrivée");
    prop("Texte", showText ? "Oui" : "Non");
    prop("Position", "");
    o["props"] = pa;
    comps.append(o);
    root["components"] = comps;
    m_folios[f].undo.append(m_folios[f].state);
    m_folios[f].redo.clear();
    m_folios[f].state = QJsonDocument(root).toJson();
    m_dirty = true;
}

// nom proposé pour un fil : son repère, sinon sa nature (L1, L2, L3, N, PE, +24V, 0V)
static QString wireSignalName(const WireItem *w)
{
    if (!w->mark().trimmed().isEmpty()) return w->mark().trimmed();
    const QString n = w->nature();
    if (n == "L1" || n == "L2" || n == "L3" || n == "N" || n == "PE") return n;
    if (n == "DC_P") return "+24V";
    if (n == "DC_N") return "0V";
    return QString();
}

// Boîte de dialogue d'un renvoi : nom, sens, folio où il réapparaît, texte de référence
bool SchemaView::editRenvoi(FolioLinkItem *rv, bool isNew)
{
    QDialog d(this);
    d.setWindowTitle(QCoreApplication::translate("Schema", "Renvoi de folio"));
    auto *lay = new QVBoxLayout(&d);
    auto *form = new QFormLayout;
    auto *name = new QComboBox;
    name->setEditable(true);
    name->addItems(renvoiNames());
    name->setCurrentText(rv->name());
    form->addRow(QCoreApplication::translate("Schema", "Nom du signal :"), name);
    auto *sens = new QComboBox;
    sens->addItems({QCoreApplication::translate("Schema", "Départ (le conducteur quitte ce folio)"), QCoreApplication::translate("Schema", "Arrivée (le conducteur vient d'un autre folio)")});
    sens->setCurrentIndex(rv->arrival() ? 1 : 0);
    form->addRow(QCoreApplication::translate("Schema", "Sens :"), sens);
    auto *dest = new QComboBox;
    dest->addItem(QCoreApplication::translate("Schema", "(aucun : je le placerai moi-même)"), -1);
    const QStringList fl = folioLabels();
    for (int i = 0; i < fl.size(); ++i)
        if (i != m_folio) dest->addItem(QCoreApplication::translate("Schema", "Folio ") + fl[i], i);
    dest->addItem(QCoreApplication::translate("Schema", "Nouveau folio"), -2);
    if (isNew && m_folio + 1 < m_folios.size()) dest->setCurrentIndex(dest->findData(m_folio + 1));
    form->addRow(QCoreApplication::translate("Schema", "Faire apparaître dans :"), dest);
    auto *show = new QCheckBox(QCoreApplication::translate("Schema", "Afficher la référence (folio - colonne) à côté du renvoi"));
    show->setChecked(rv->textVisible());
    form->addRow(QString(), show);
    auto *reset = new QCheckBox(QCoreApplication::translate("Schema", "Replacer le texte de référence à sa position d'origine"));
    if (!isNew) form->addRow(QString(), reset);
    lay->addLayout(form);
    auto *hint = new QLabel(QCoreApplication::translate("Schema", "Les renvois de même nom sont reliés électriquement, d'un folio à l'autre. "
                            "Le texte de référence se déplace à la souris (cliquer-glisser sur le texte)."));
    hint->setWordWrap(true);
    lay->addWidget(hint);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, [&] {
        if (name->currentText().trimmed().isEmpty()) {
            QMessageBox::information(&d, QCoreApplication::translate("Schema", "Renvoi de folio"), QCoreApplication::translate("Schema", "Donnez un nom au signal (par exemple L1, N, 24V, 0V...)."));
            return;
        }
        d.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return false;
    rv->propsChanged();
    rv->setProp("Nom", name->currentText().trimmed());
    rv->setProp("Sens", sens->currentIndex() == 1 ? "Arrivée" : "Départ");
    rv->setProp("Texte", show->isChecked() ? "Oui" : "Non");
    if (reset->isChecked()) rv->resetLabelPos();
    rv->update();
    int f = dest->currentData().toInt();
    if (f == -2) f = appendFolio();
    if (f >= 0) addArrivalRenvoi(f, rv->name(), rv->scenePos().y(), show->isChecked());
    return true;
}

// Barre d'outils « Renvoi de folio » : sur les fils sélectionnés, sinon un renvoi à poser d'un clic
void SchemaView::renvoiTool()
{
    if (m_simOn) return;
    QList<WireItem *> wires;
    for (QGraphicsItem *it : scene()->selectedItems())
        if (auto *w = dynamic_cast<WireItem *>(it)) wires << w;
    if (wires.isEmpty()) {
        placeOnce("e_renvoi");
        emit simMessage(QCoreApplication::translate("Schema", "Renvoi de folio : cliquez dans le folio. Astuce : sélectionnez d'abord des fils "
                        "pour leur mettre un renvoi à chacun."));
        return;
    }
    std::sort(wires.begin(), wires.end(), [](WireItem *a, WireItem *b) {
        return a->points().last().y() < b->points().last().y();
    });

    QDialog d(this);
    d.setWindowTitle(QCoreApplication::translate("Schema", "Renvois de folio sur les fils sélectionnés"));
    d.resize(720, 140 + 34 * int(wires.size()));
    auto *lay = new QVBoxLayout(&d);
    lay->addWidget(new QLabel(QString(QCoreApplication::translate("Schema", "%1 fil(s) sélectionné(s). Un renvoi « départ » est posé au bout libre de chaque fil, "
                                      "et un renvoi « arrivée » du même nom dans le folio choisi.")).arg(wires.size())));
    auto *t = new QTableWidget(int(wires.size()), 3);
    t->setHorizontalHeaderLabels({QCoreApplication::translate("Schema", "Fil"), QCoreApplication::translate("Schema", "Nom du signal"), QCoreApplication::translate("Schema", "Faire apparaître dans")});
    t->verticalHeader()->hide();
    const QStringList fl = folioLabels();
    QList<QComboBox *> dests;
    for (int i = 0; i < wires.size(); ++i) {
        WireItem *w = wires[i];
        auto *it = new QTableWidgetItem(QString("%1%2").arg(wireNatureLabel(w->nature()),
                                                           w->section().isEmpty() ? QString() : QString(" - %1 mm²").arg(w->section())));
        it->setFlags(it->flags() & ~Qt::ItemIsEditable);
        it->setForeground(w->color());
        t->setItem(i, 0, it);
        QString nm = wireSignalName(w);
        if (auto *ex = dynamic_cast<FolioLinkItem *>(w->symB() ? w->symB() : w->symA())) nm = ex->name();
        if (auto *ex = dynamic_cast<FolioLinkItem *>(w->symA())) nm = ex->name();
        t->setItem(i, 1, new QTableWidgetItem(nm));
        auto *c = new QComboBox;
        c->addItem(QCoreApplication::translate("Schema", "(aucun)"), -1);
        for (int k = 0; k < fl.size(); ++k)
            if (k != m_folio) c->addItem(QCoreApplication::translate("Schema", "Folio ") + fl[k], k);
        c->addItem(QCoreApplication::translate("Schema", "Nouveau folio"), -2);
        c->setCurrentIndex(m_folio + 1 < m_folios.size() ? c->findData(m_folio + 1) : c->count() - 1);
        t->setCellWidget(i, 2, c);
        dests << c;
    }
    t->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    t->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    t->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    t->setColumnWidth(1, 120);
    lay->addWidget(t, 1);
    auto *row = new QHBoxLayout;
    auto *all = new QPushButton(QCoreApplication::translate("Schema", "Même folio pour tous"));
    auto *show = new QCheckBox(QCoreApplication::translate("Schema", "Afficher les références (folio - colonne)"));
    show->setChecked(true);
    row->addWidget(show);
    row->addStretch(1);
    row->addWidget(all);
    lay->addLayout(row);
    connect(all, &QPushButton::clicked, &d, [&] { for (QComboBox *c : dests) c->setCurrentIndex(dests.first()->currentIndex()); });
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, [&] {
        QStringList bad;
        QHash<QString, int> seen;
        for (int i = 0; i < wires.size(); ++i) {
            const QString n = t->item(i, 1)->text().trimmed();
            if (n.isEmpty()) bad << QString(QCoreApplication::translate("Schema", "ligne %1 : nom vide")).arg(i + 1);
            else if (seen.contains(n.toUpper()))
                bad << QString(QCoreApplication::translate("Schema", "lignes %1 et %2 : même nom « %3 » (ces fils seraient reliés entre eux)")).arg(seen[n.toUpper()] + 1).arg(i + 1).arg(n);
            else seen.insert(n.toUpper(), i);
        }
        if (!bad.isEmpty()) {
            QMessageBox::information(&d, QCoreApplication::translate("Schema", "Renvois de folio"), QCoreApplication::translate("Schema", "À corriger :\n") + bad.join("\n"));
            return;
        }
        d.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;

    int newFolio = -1, placed = 0;
    QStringList skipped;
    for (int i = 0; i < wires.size(); ++i) {
        WireItem *w = wires[i];
        const QString name = t->item(i, 1)->text().trimmed();
        const QPolygonF pts = w->points();
        // fil qui se termine déjà sur un renvoi : on le renomme et on crée seulement l'arrivée
        FolioLinkItem *existing = dynamic_cast<FolioLinkItem *>(w->symB());
        if (!existing) existing = dynamic_cast<FolioLinkItem *>(w->symA());
        if (existing) {
            existing->propsChanged();
            existing->setProp("Nom", name);
            existing->setProp("Texte", show->isChecked() ? "Oui" : "Non");
            existing->update();
            ++placed;
            int f = dests[i]->currentData().toInt();
            if (f == -2) {
                if (newFolio < 0) newFolio = appendFolio();
                f = newFolio;
            }
            if (f >= 0) addArrivalRenvoi(f, name, existing->scenePos().y(), show->isChecked());
            continue;
        }
        // bout libre du fil (pas de broche) : celui qu'on prolonge par le renvoi
        bool atEnd;
        if (!w->symB()) atEnd = true;
        else if (!w->symA()) atEnd = false;
        else { skipped << name; continue; }
        if (!w->symA() && !w->symB()) atEnd = pts.last().x() >= pts.first().x();
        const QPointF end = atEnd ? pts.last() : pts.first();
        const QPointF prev = atEnd ? pts[pts.size() - 2] : pts[1];
        const QPointF dir = end - prev;
        qreal rot = qRadiansToDegrees(std::atan2(dir.y(), dir.x()));
        rot = qRound(rot / 90.0) * 90.0;
        auto *rv = new FolioLinkItem;
        rv->index = ++m_total;
        rv->ref = QString("RV%1").arg(++m_counts["RV"]);
        rv->setProp("Nom", name);
        rv->setProp("Sens", "Départ");
        rv->setProp("Texte", show->isChecked() ? "Oui" : "Non");
        rv->setRotation(rot);
        rv->setPos(end);
        scene()->addItem(rv);
        if (atEnd) w->setEnds(w->symA(), w->pinA(), rv, 0);
        else w->setEnds(rv, 0, w->symB(), w->pinB());
        ++placed;
        int f = dests[i]->currentData().toInt();
        if (f == -2) {
            if (newFolio < 0) newFolio = appendFolio();
            f = newFolio;
        }
        if (f >= 0) addArrivalRenvoi(f, name, end.y(), show->isChecked());
    }
    commit();
    emit stateChanged();
    QString msg = QString(QCoreApplication::translate("Schema", "%1 renvoi(s) posé(s).")).arg(placed);
    if (!skipped.isEmpty())
        msg += QString(QCoreApplication::translate("Schema", " Ignoré(s), fil relié aux deux bouts : %1.")).arg(skipped.join(", "));
    emit simMessage(msg);
}
