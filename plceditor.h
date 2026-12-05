// Voltix - éditeur de programme d'automate (double-clic sur un automate)
// Présentation inspirée des logiciels d'atelier : arbre des tâches à gauche (mnémoniques, POU Grafcet
// avec ses étapes et transitions, POU Ladder avec ses réseaux), éditeurs graphiques à droite.
// Pendant la simulation, la fenêtre sert de visualisation dynamique (étapes actives, contacts passants).
#pragma once
#include "plc.h"

#include <QDialog>
#include <QPointer>
#include <QMouseEvent>
#include <QSlider>
#include <QScrollArea>
class QWheelEvent;
#include <QSet>
#include <QRect>
#include <QWidget>
#include <functional>

class AutomateItem;
class QTreeWidget;
class QTreeWidgetItem;
class QStackedWidget;
class QTableWidget;
class QLabel;
class QLineEdit;
class QVBoxLayout;
class QTimer;
class QButtonGroup;

// bloc de cases copié (presse-papiers du Ladder)
struct LdBlock { int w = 0, h = 0; QVector<LdCell> cells; QVector<bool> links; };

// ------------------------------------------------------------------ éditeur d'un réseau Ladder
class LadderEditor : public QWidget
{
    Q_OBJECT
public:
    LadderEditor(PlcProgram *prog, LdRung *rung, bool transition, QWidget *parent = nullptr);
    void setLive(PlcRuntime *rt) { m_live = rt; update(); }
    void setRung(LdRung *r) { m_rung = r; m_sel = m_selEnd = QPoint(0, 0); updateGeometry(); update(); }
    LdRung *rung() const { return m_rung; }
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

    // outils (barre commune de la page)
    void place(int type);                 // pose l'élément dans la case sélectionnée
    void toggleLink();                    // liaison verticale à droite de la case, vers la ligne du dessous
    void addRow();
    void removeRow();
    void clearCell();
    static void autoWire(LdRung &g, bool transition);

    // presse-papiers des cases (bloc rectangulaire), commun à tous les réseaux
    using Block = LdBlock;
    static inline Block s_clip;
    static inline bool s_hasClip = false;
    bool copySel();
    void cutSel();
    void pasteSel();
    void deleteSel();
    QRect selRect() const;

    // outil courant, commun à tous les réseaux (comme la barre d'outils de l'atelier logiciel)
    enum Tool { ToolSelect, ToolPencil, ToolEraser };
    static inline int s_tool = ToolSelect;
    static inline double s_zoom = 1.0;                // zoom des réseaux Ladder (commun)
    static int baseWidth() { return X0 * 2 + CW * LdRung::Cols + 8; }
    QPointF zpos(const QMouseEvent *e) const { return e->position() / s_zoom; }
    void applyToolCursor();

    std::function<QStringList()> variableList;   // propositions pour le choix d'une variable

signals:
    void edited();
    void focused(LadderEditor *self);
    void contextRequested(LadderEditor *self, const QPoint &globalPos);
    void zoomRequested(double z);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;
    void focusInEvent(QFocusEvent *e) override;
    void enterEvent(QEnterEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;

private:
    QPoint m_dragCell{-1, -1};
    void wheelEvent(QWheelEvent *e) override;
    QPoint m_selEnd{0, 0};                // autre coin de la sélection rectangulaire
    void contextMenuEvent(QContextMenuEvent *e) override;
    void drawOrErase(const QPointF &pos, bool erase);
    QPoint cellAt(const QPointF &p) const;
    QRectF cellRect(int r, int c) const;
    bool askVar(LdCell &x);
    bool cellLive(const LdCell &x) const;

    PlcProgram *m_prog;
    LdRung *m_rung;
    bool m_trans;
    PlcRuntime *m_live = nullptr;
    QPoint m_sel{0, 0};                   // (colonne, ligne)
    static constexpr int CW = 104, CH = 78, X0 = 16, Y0 = 6;
};

// ------------------------------------------------------------------ vue graphique du Grafcet
class GrafcetView : public QWidget
{
    Q_OBJECT
public:
    explicit GrafcetView(PlcProgram *prog, QWidget *parent = nullptr);
    void setLive(PlcRuntime *rt) { m_live = rt; update(); }
    void relayout();
    QSize sizeHint() const override { return QSize(int(m_size.width() * m_zoom), int(m_size.height() * m_zoom)); }
    double zoom() const { return m_zoom; }
    void setZoom(double z);
    QPointF zpos(const QMouseEvent *e) const { return e->position() / m_zoom; }
    QSize minimumSizeHint() const override { return m_size; }
    int selectedStep() const { return m_selStep; }
    int selectedTrans() const { return m_selTrans; }
    QList<int> selectedSteps() const;                 // sélection multiple (Ctrl + clic)
    QPoint contextCell() const { return m_ctxCell; }  // case de la grille sous le dernier clic droit
    void freeze();                                    // fige le placement : chaque étape garde sa case
    bool cellFree(int gx, int gy, int except = -1) const;
    static constexpr double ColW = 190, RowH = 170;

signals:
    void openTransition(int num);
    void editStep(int num);
    void selectionChanged();
    void contextRequested(int step, int trans, const QPoint &globalPos);   // clic droit (-1 = rien)
    void stepMoved(int num, int gx, int gy);          // glisser une étape vers une autre case
    void linkRequested(int from, int to);             // glisser du bas d'une étape vers une autre étape
    void keyAction(const QString &what);              // copy, cut, paste, delete
    void cellDoubleClicked(int gx, int gy);           // double-clic dans une case vide : nouvelle étape
    void barDoubleClicked(int step, int trans, bool divergence, bool isAnd);  // double-clic sur une barre OU / ET
    void zoomChanged(double z);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void contextMenuEvent(QContextMenuEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void keyPressEvent(QKeyEvent *e) override;

private:
    QPoint cellAt(const QPointF &p) const;
    int stepAt(const QPointF &p) const;
    QSet<int> m_multi;
    QPoint m_ctxCell{0, 0};
    double m_zoom = 1.0;
    void wheelEvent(QWheelEvent *e) override;
    // barres de divergence / convergence dessinées (pour le double-clic)
    struct Bar { QRectF r; int step = -1, trans = -1; bool div = true, isAnd = false; };
    mutable QList<Bar> m_bars;
    int m_hoverHandle = -1;                           // étape dont la poignée du bas est survolée
    int m_pressStep = -1, m_dragMode = 0;             // 1 = déplacer l'étape, 2 = tirer une liaison
    QPointF m_pressPos, m_dragPos;
    bool m_dragging = false;
    struct SPos { double x = 0; int row = 0; };
    struct TPos { double x = 0; double y = 0; int row = 0; };
    QHash<int, SPos> m_sp;
    QHash<int, TPos> m_tp;
    double stepY(int row) const { return 30 + row * 170.0; }
    PlcProgram *m_prog;
    PlcRuntime *m_live = nullptr;
    QSize m_size{600, 400};
    int m_selStep = -1, m_selTrans = -1;
    double m_left = 0;
};

// ------------------------------------------------------------------ fenêtre
class PlcEditorDialog : public QDialog
{
    Q_OBJECT
public:
    PlcEditorDialog(AutomateItem *plc, PlcRuntime *live, QWidget *parent = nullptr);
    bool modified() const { return m_modified; }
    QString programText() const { return m_prog.toJsonString(); }

private:
    void buildTree();
    void showVars();
    void showGrafcet();
    void showTransition(int num);
    void showLadder();
    void fillVarTable();
    void fillStepTables();
    void readVarTable();
    void markModified();
    QStringList variables() const;
    void bindLadder(LadderEditor *ed);
    GTrans *trans(int num);
    // Grafcet : menus du clic droit et fenêtres de réglage
    void stepMenu(int num, const QPoint &gp);
    void transMenu(int num, const QPoint &gp);
    void emptyMenu(const QPoint &gp);
    void editStepDialog(int num);
    void editTransDialog(int num);
    int addStep(bool initial, const QString &comment = QString());
    int addTrans(const QList<int> &from, const QList<int> &to);
    void grafChanged();
    void deleteStep(int n);
    void deleteTrans(int n);
    bool m_hasClipCond = false;
    LdRung m_clipCond;
    // copier / coller d'étapes (avec les transitions entre elles)
    QList<GStep> m_clipSteps;
    QList<GTrans> m_clipTrans;
    void copySteps(bool cut);
    void pasteSteps(QPoint cell);
    // copier / coller de réseaux entiers
    bool m_hasClipRung = false;
    LdRung m_clipRung;
    void copyRung();
    void pasteRung();
    void ladderMenu(LadderEditor *ed, const QPoint &gp);
    // onglet « Outils » : objets d'E/S et mémoire (adresse, symbole, commentaire, utilisé)
    QTreeWidget *m_tools = nullptr;
    QTableWidget *m_io = nullptr;
    QLabel *m_ioTitle = nullptr;
    QString m_ioKind;
    void showIo(const QString &kind);
    void fillIo();
    void applyIo();
    QSet<QString> usedAddresses() const;
    // barre de zoom (100 %, -, +, ajuster) sous le Grafcet et sous les réseaux
    QWidget *zoomBar(bool grafcet);
    void setLadderZoom(double z);
    QList<QPointer<QSlider>> m_zoomSliders;
    QList<QPointer<QLabel>> m_zoomLabels;
    void syncZoomWidgets(bool grafcet, double z);
    QPointer<QSlider> m_grafSlider;
    QPointer<QLabel> m_grafLabel;
    QPointer<QScrollArea> m_grafScroll;
    // Ladder : réseau courant
    int currentRungIndex() const;
    void insertRung(int at);

    AutomateItem *m_plc;
    PlcRuntime *m_live;
    PlcProgram m_prog;
    bool m_modified = false;
    int m_nIn = 0, m_nOut = 0;

    QTreeWidget *m_tree = nullptr;
    QStackedWidget *m_stack = nullptr;
    QTableWidget *m_vars = nullptr;
    GrafcetView *m_graf = nullptr;
    QTableWidget *m_steps = nullptr, *m_trs = nullptr;
    QLabel *m_trTitle = nullptr;
    LadderEditor *m_trEditor = nullptr;
    int m_trNum = -1;
    QWidget *m_rungHost = nullptr;
    QVBoxLayout *m_rungLay = nullptr;
    QList<LadderEditor *> m_rungEds;
    QPointer<LadderEditor> m_current;
    bool m_filling = false;
    QTimer *m_refresh = nullptr;
};
