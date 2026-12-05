#pragma once
#include "project.h"

#include <QByteArray>
#include <QGraphicsView>
#include <QHash>
#include <QList>
#include <QMap>
#include <QPolygonF>
#include <QSet>
#include <QString>
#include <functional>

class WireItem;
class SymbolItem;
class SheetItem;

class ElecSim;
class FolioLinkItem;

class SchemaView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit SchemaView(QWidget *parent = nullptr);

    void setSheetEnabled(bool on);
    bool sheetEnabled() const { return m_sheetOn; }

    void setKind(const QString &kind) { m_kind = kind; }
    void setWireNature(const QString &id) { m_wireNature = id; }
    void setWireSection(const QString &s) { m_wireSection = s; }

    void clearAll();                              // nouveau projet
    bool saveToFile(const QString &path);
    bool loadFromFile(const QString &path);
    // module d'un fichier .voltix (champ « module », sinon déduit des composants) ; 0 si illisible
    static int fileModule(const QString &path);
    void setModule(int m) { m_module = m; }
    int module() const { return m_module; }
    bool exportPdf(const QString &path);

    bool isModified() const { return m_dirty; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    void undo();
    void redo();

    // projet, feuille et folios
    ProjectInfo project() const { return m_pi; }
    void setProject(const ProjectInfo &pi);
    int folioCount() const { return int(m_folios.size()); }
    int currentFolio() const { return m_folio; }
    QString folioTitle(int i) const;
    void setFolio(int i);
    void addFolio();
    bool removeFolio();
    void renameFolio(int i, const QString &title);
    void zoomFit();

    void simulateDC();
    void simulateTran();
    void simulateSweep();
    void simulateAC();
    void verifyElectrical();

    // simulation interactive des schémas d'électrotechnique
    void startSim();
    void stopSim();
    bool editSimSupply();                         // bornes d'arrivée du schéma (alimentation par bornier)
    bool simRunning() const { return m_simOn; }

    // édition (schemaview_edit.cpp)
    bool hasSelection() const;
    bool canPaste() const;
    void copySelection();
    void cutSelection();
    void paste();
    void deleteSelection();
    void rotateSelection();
    void selectAllItems();
    void clearSelectionItems();
    void setWireTool(bool on);                    // outil « Placer un conducteur »
    bool wireTool() const { return m_wireMode; }
    void placeOnce(const QString &kind);          // outil de placement : un clic pose le symbole
    void renvoiTool();                            // « Placer un renvoi de folio » (sur les fils sélectionnés)
    bool editRenvoi(FolioLinkItem *rv, bool isNew);
    void insertFolio();                           // nouveau folio après le folio courant
    void duplicateFolio();
    void clearFolio();
    bool moveFolio(int delta);                    // classer : déplacer le folio courant
    void copyFolioFrom(int src);
    int renumber(bool allFolios);                 // numéroter le schéma ; nombre de repères changés
    QList<QStringList> objectList();              // folio, colonne, repère, désignation, valeur, bobine, rôle
    void zoomAll();                               // vue du schéma entier (tous les objets du folio)
    void resetTexts();                            // replace les textes déplacés des symboles sélectionnés

signals:
    void simMessage(const QString &text);
    void simStateChanged(bool running);
    void stateChanged();      // historique ou état « modifié » changé
    void wireToolChanged(bool on);
    void foliosChanged();     // liste ou titres des folios, folio courant

protected:
    void drawBackground(QPainter *p, const QRectF &rect) override;
    void drawForeground(QPainter *p, const QRectF &rect) override;
    void wheelEvent(QWheelEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    bool m_sheetOn = true;
    // simulation
    ElecSim *m_sim = nullptr;
    bool m_simOn = false;
    bool m_simHeld = false;
    QList<SymbolItem *> m_simTempSyms;
    QList<WireItem *> m_simTempWires;
    QHash<QString, QString> m_simSupply;          // borne d'arrivée -> L1, L2, L3, N, PE... (enregistré)
    void simRebuild();
    void simClearTemp();
    void openPlcEditor(SymbolItem *s);
    int m_module = 1;                             // module du schéma (enregistré dans le fichier)
    void wireClick(const QPointF &scenePos);
    void finishWire(bool keepLast = false);
    void cancelWire();
    void setWireMode(bool on);
    bool pinAt(const QPointF &p, SymbolItem *&sym, int &pin) const;
    bool onWire(const QPointF &p) const;
    bool nearPin(const QPointF &p, QPointF &pin) const;
    QHash<WireItem *, QPolygonF> m_wireGeom;      // fils au début d'un déplacement (repère de la scène)
    void keepJunctions();
    void dumpNets();
    void drawJunctions(QPainter *p) const;

    void collect(QList<SymbolItem *> &syms, QList<WireItem *> &wires) const;
    QByteArray serialize() const;
    bool deserialize(const QByteArray &data, bool recenter);
    static QByteArray emptyState();
    static bool validState(const QByteArray &data);
    void resetScene();
    void resetCounters();
    void scanCounters(const QByteArray &data);
    void commit();

    void ensureSheet();
    void applySheet(int index);
    void storeCurrent();
    void loadFolio(int i);
    void forEachFolio(const std::function<void(int)> &fn);
    void updateCrossRefs();                       // maître (bobine) <-> esclaves (contacts, pôles)

    QString m_placeKind;                          // outil de placement en cours (un clic pose le symbole)
    int m_pasteCount = 0;
    QSet<QString> usedRefs() const;
    QStringList folioLabels() const;
    QStringList renvoiNames() const;
    bool folioHasRenvoi(int f, const QString &name) const;
    int appendFolio();                            // nouveau folio en fin de projet, sans l'afficher
    void addArrivalRenvoi(int f, const QString &name, qreal y, bool showText);
    SymbolItem *m_dragSym = nullptr;              // texte en cours de déplacement (repère, contacts, renvoi)
    int m_dragWhat = 0;
    QPointF m_dragStart, m_dragOrig;
    bool m_hoverText = false;
    SymbolItem *textAt(const QPointF &scenePos, int *what) const;
    void pasteData(const QByteArray &data, bool samePlace);

    bool m_panning = false;
    QPoint m_lastPos;

    bool m_wireMode = false;
    WireItem *m_current = nullptr;
    QPolygonF m_pts;

    QString m_kind = "resistor";
    QString m_wireNature = "OTHER", m_wireSection;
    int m_total = 0;
    QMap<QString, int> m_counts;

    ProjectInfo m_pi;
    QList<Folio> m_folios;
    int m_folio = 0;
    SheetItem *m_sheet = nullptr;
    bool m_dirty = false;
    bool m_exporting = false;

    QList<QByteArray> m_undo, m_redo;
    QByteArray m_currentState;
};