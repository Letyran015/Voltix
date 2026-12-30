#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "bench.h"
#include "emlab.h"
#include "catalog.h"
#include "librarypanel.h"
#include "projectdialog.h"
#include "schemaview.h"
#include "updatechecker.h"
#include "welcomepage.h"
#include "wireitem.h"


#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QDockWidget>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QStringList>
#include <QTabBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QPlainTextEdit>
#include <QProcess>
#include <QApplication>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QStackedWidget>
#include <QRadioButton>
#include <QGroupBox>
#include <QTableWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QFile>
#include <QTextStream>
#include <QHBoxLayout>


// Banc virtuel : fenêtre indépendante du schéma, détruite à sa fermeture (WA_DeleteOnClose)
static void openBench()
{
    auto *bench = new BenchWindow;
    bench->show();
    bench->raise();
    bench->activateWindow();
}

// Icônes de la barre d'outils, dessinées (aucun fichier image à fournir)
static QIcon toolIcon(const QString &name)
{
    QPixmap pm(48, 48);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(2, 2);                                   // dessin sur une grille 24 x 24
    // trait principal lisible sur thème clair comme sur thème sombre
    const QColor win = QApplication::palette().color(QPalette::Window);
    const QColor ink = win.lightness() < 128 ? QColor(225, 228, 235) : QColor(40, 44, 52);
    const QColor blue(60, 140, 240), red(225, 55, 55), green(40, 170, 80);
    const QColor pageInk(40, 44, 52);                // contour des pages (fond clair)
    auto page = [&](QRectF r, QColor fill = QColor(250, 250, 250)) {
        QPainterPath path;
        path.moveTo(r.topLeft());
        path.lineTo(r.right() - 5, r.top());
        path.lineTo(r.right(), r.top() + 5);
        path.lineTo(r.bottomRight());
        path.lineTo(r.bottomLeft());
        path.closeSubpath();
        p.setPen(QPen(pageInk, 1.2));
        p.setBrush(fill);
        p.drawPath(path);
        p.drawLine(QPointF(r.right() - 5, r.top()), QPointF(r.right() - 5, r.top() + 5));
        p.drawLine(QPointF(r.right() - 5, r.top() + 5), QPointF(r.right(), r.top() + 5));
    };
    auto arrowHead = [&](QPointF tip, QPointF dir, QColor c) {
        const QPointF n(-dir.y(), dir.x());
        p.setPen(Qt::NoPen);
        p.setBrush(c);
        p.drawPolygon(QPolygonF() << tip << tip - dir * 5 + n * 3.5 << tip - dir * 5 - n * 3.5);
    };
    if (name == "new") {
        page(QRectF(5, 2, 14, 19));
    } else if (name == "open") {
        p.setPen(QPen(QColor(150, 110, 20), 1.2));
        p.setBrush(QColor(240, 200, 80));
        p.drawRect(QRectF(2, 6, 18, 14));
        p.setBrush(QColor(250, 215, 110));
        p.drawPolygon(QPolygonF() << QPointF(4, 10) << QPointF(22, 10) << QPointF(20, 20) << QPointF(2, 20));
    } else if (name == "save") {
        p.setPen(QPen(pageInk, 1.2));
        p.setBrush(QColor(60, 90, 160));
        p.drawRoundedRect(QRectF(3, 3, 18, 18), 2, 2);
        p.setBrush(Qt::white);
        p.drawRect(QRectF(6, 3, 12, 7));
        p.setBrush(QColor(200, 205, 215));
        p.drawRect(QRectF(7, 14, 10, 7));
    } else if (name == "pdf") {
        page(QRectF(5, 2, 14, 19));
        QFont f; f.setPixelSize(6); f.setBold(true); p.setFont(f);
        p.setPen(red);
        p.drawText(QRectF(4, 11, 16, 8), Qt::AlignCenter, "PDF");
    } else if (name == "undo" || name == "redo") {
        const bool u = name == "undo";
        p.setPen(QPen(blue, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        QPainterPath path;
        if (u) { path.moveTo(19, 18); path.cubicTo(20, 9, 13, 6, 7, 9); }
        else   { path.moveTo(5, 18);  path.cubicTo(4, 9, 11, 6, 17, 9); }
        p.drawPath(path);
        arrowHead(u ? QPointF(4, 11) : QPointF(20, 11), u ? QPointF(-0.8, 0.6) : QPointF(0.8, 0.6), blue);
    } else if (name == "cut") {
        p.setPen(QPen(ink, 1.6));
        p.drawLine(QPointF(7, 3), QPointF(15, 15));
        p.drawLine(QPointF(17, 3), QPointF(9, 15));
        p.setPen(QPen(red, 1.8));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(7, 18), 3.2, 3.2);
        p.drawEllipse(QPointF(17, 18), 3.2, 3.2);
    } else if (name == "copy") {
        page(QRectF(3, 2, 12, 15), QColor(230, 236, 248));
        page(QRectF(9, 7, 12, 15));
    } else if (name == "paste") {
        p.setPen(QPen(QColor(120, 80, 30), 1.2));
        p.setBrush(QColor(200, 150, 80));
        p.drawRoundedRect(QRectF(3, 4, 15, 18), 2, 2);
        p.setBrush(QColor(170, 170, 175));
        p.drawRoundedRect(QRectF(7, 2, 7, 4), 1, 1);
        page(QRectF(10, 9, 11, 13));
    } else if (name == "delete") {
        p.setPen(QPen(red, 3, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(6, 6), QPointF(18, 18));
        p.drawLine(QPointF(18, 6), QPointF(6, 18));
    } else if (name == "rotate") {
        p.setPen(QPen(blue, 2.2, Qt::SolidLine, Qt::RoundCap));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(4, 4, 16, 16), 100 * 16, 270 * 16);
        arrowHead(QPointF(13, 3.6), QPointF(1, 0.15), blue);
    } else if (name == "select") {
        p.setPen(QPen(pageInk, 1.2));
        p.setBrush(Qt::white);
        p.drawPolygon(QPolygonF() << QPointF(6, 3) << QPointF(6, 19) << QPointF(10, 15) << QPointF(13, 21)
                                  << QPointF(15.5, 20) << QPointF(12.5, 14) << QPointF(18, 14));
    } else if (name == "wire") {
        p.setPen(QPen(blue, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(3, 12), QPointF(21, 12));
        p.setPen(Qt::NoPen);
        p.setBrush(red);
        p.drawEllipse(QPointF(3.5, 12), 2.2, 2.2);
        p.drawEllipse(QPointF(20.5, 12), 2.2, 2.2);
    } else if (name == "link") {
        p.setPen(QPen(ink, 1.5));
        p.drawLine(QPointF(2, 16), QPointF(7, 16));
        p.setPen(QPen(pageInk, 1.2));
        p.setBrush(QColor(255, 245, 200));
        p.drawPolygon(QPolygonF() << QPointF(7, 12) << QPointF(17, 12) << QPointF(21, 16) << QPointF(17, 20) << QPointF(7, 20));
        p.setPen(QPen(red, 1.8));
        p.drawLine(QPointF(8, 7), QPointF(17, 7));
        arrowHead(QPointF(21, 7), QPointF(1, 0), red);
    } else if (name == "fit") {
        p.setPen(QPen(ink, 1.2, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(2, 2, 14, 11));
        p.setPen(QPen(ink, 2));
        p.drawEllipse(QPointF(14, 14), 5, 5);
        p.setPen(QPen(ink, 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(17.6, 17.6), QPointF(21.5, 21.5));
    } else if (name == "folio") {
        page(QRectF(4, 2, 14, 19));
        p.setPen(QPen(green, 2.6, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(17, 14), QPointF(17, 22));
        p.drawLine(QPointF(13, 18), QPointF(21, 18));
    } else if (name == "number") {
        QFont f; f.setPixelSize(9); f.setBold(true); p.setFont(f);
        p.setPen(blue);
        p.drawText(QRectF(2, 1, 20, 11), Qt::AlignCenter, "10");
        p.setPen(QPen(ink, 1.6));
        p.drawLine(QPointF(3, 15), QPointF(21, 15));
        p.drawLine(QPointF(3, 20), QPointF(21, 20));
    } else if (name == "lab") {                      // fiole
        p.setPen(QPen(ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        p.drawPolyline(QPolygonF({QPointF(9.5, 3), QPointF(9.5, 10), QPointF(4, 20), QPointF(20, 20), QPointF(14.5, 10), QPointF(14.5, 3)}));
        p.drawLine(QPointF(8, 3), QPointF(16, 3));
        p.setPen(Qt::NoPen);
        p.setBrush(blue);
        p.drawPolygon(QPolygonF({QPointF(7.8, 14.5), QPointF(16.2, 14.5), QPointF(18.6, 19.2), QPointF(5.4, 19.2)}));
    }
    p.end();
    return QIcon(pm);
}

static const int kMods[3] = {ModElectronics, ModElectrotech, ModElectromag};

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    resize(1280, 800);

    auto *view = new SchemaView(this);
    m_view = view;
    m_welcome = new WelcomePage(this);

    // éditeur = zone de dessin + onglets de folios en bas
    m_editor = new QWidget(this);
    auto *vl = new QVBoxLayout(m_editor);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);
    vl->addWidget(view, 1);
    m_tabs = new QTabBar;
    m_tabs->setShape(QTabBar::RoundedSouth);
    m_tabs->setExpanding(false);
    vl->addWidget(m_tabs);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(m_welcome);
    m_stack->addWidget(m_editor);
    setCentralWidget(m_stack);

    // Bibliothèque (panneau de gauche)
    m_lib = new LibraryPanel;
    m_lib->setMinimumWidth(250);
    m_lib->onPick = [this, view](const QString &id) {
        view->setKind(id);
        statusBar()->showMessage(
            tr("%1 : double-cliquez dans le schéma pour le poser.").arg(libTr(entryName(id))));
    };
    m_dock = new QDockWidget(tr("Bibliothèque"), this);
    m_dock->setObjectName("library");
    m_dock->setWidget(m_lib);
    addDockWidget(Qt::LeftDockWidgetArea, m_dock);
    m_dock->hide();

    // Barre « Fils » : nature et section des prochains fils tracés
    m_wireBar = addToolBar(tr("Fils"));
    m_wireBar->setObjectName("wires");
    m_wireBar->addWidget(new QLabel(tr(" Fil : ")));
    auto *nat = new QComboBox;
    for (const WireNature &n : wireNatures())
        nat->addItem(QString::fromUtf8(n.label), QString::fromLatin1(n.id));
    m_wireBar->addWidget(nat);
    m_wireBar->addWidget(new QLabel(tr("  Section : ")));
    auto *sec = new QComboBox;
    sec->setEditable(true);
    sec->addItems({"", "0.5", "0.75", "1", "1.5", "2.5", "4", "6", "10", "16", "25", "35", "50"});
    sec->setMinimumWidth(80);
    m_wireBar->addWidget(sec);
    m_wireBar->addWidget(new QLabel(" mm² "));
    connect(nat, &QComboBox::currentIndexChanged, this,
            [view, nat] { view->setWireNature(nat->currentData().toString()); });
    connect(sec, &QComboBox::currentTextChanged, this,
            [view](const QString &t) { view->setWireSection(QString(t).trimmed().replace(',', '.')); });
    m_wireBar->hide();

    m_welcome->onChoose = [this](int m) { enterModule(m); };

    // onglets de folios
    connect(m_tabs, &QTabBar::currentChanged, this, [this](int i) {
        if (i >= 0 && i != m_view->currentFolio())
            m_view->setFolio(i);
    });
    connect(m_tabs, &QTabBar::tabBarDoubleClicked, this, [this](int i) {
        if (i >= 0)
            renameFolio(i);
    });
    connect(view, &SchemaView::foliosChanged, this, &MainWindow::rebuildTabs);

    // Menu Fichier
    QMenu *fm = menuBar()->addMenu(tr("&Fichier"));
    QAction *newAct = fm->addAction(toolIcon("new"), tr("&Nouveau"), QKeySequence::New, this, &MainWindow::newFile);
    QAction *openAct = fm->addAction(toolIcon("open"), tr("&Ouvrir…"), QKeySequence::Open, this, &MainWindow::openFile);
    fm->addSeparator();
    QAction *saveAct = fm->addAction(toolIcon("save"), tr("&Enregistrer"), QKeySequence::Save, this, &MainWindow::saveFile);
    fm->addAction(tr("Enregistrer &sous…"), QKeySequence::SaveAs, this, &MainWindow::saveFileAs);
    fm->addAction(tr("&Fermer"), QKeySequence("Ctrl+W"), this, [this] { newFile(); });
    fm->addSeparator();
    fm->addAction(toolIcon("pdf"), tr("E&xporter en PDF…"), QKeySequence("Ctrl+P"), this, &MainWindow::exportPdf);
    m_benchActs << fm->addAction(tr("&Cadre, cartouche et format de feuille…"), this, [this] { editProject(); });
    fm->addSeparator();
    fm->addAction(tr("Écran d'&accueil"), this, [this] { showWelcome(); });
    fm->addAction(tr("&Quitter"), QKeySequence::Quit, this, [this] { close(); });

    // Menu Édition
    QMenu *em = menuBar()->addMenu(tr("&Édition"));
    m_undoAct = em->addAction(toolIcon("undo"), tr("&Annuler"), QKeySequence::Undo, this, [view] { view->undo(); });
    m_redoAct = em->addAction(toolIcon("redo"), tr("&Rétablir"), QKeySequence::Redo, this, [view] { view->redo(); });
    em->addSeparator();
    QAction *cutAct = em->addAction(toolIcon("cut"), tr("Co&uper"), QKeySequence::Cut, this, [view] { view->cutSelection(); });
    QAction *copyAct = em->addAction(toolIcon("copy"), tr("&Copier"), QKeySequence::Copy, this, [view] { view->copySelection(); });
    QAction *pasteAct = em->addAction(toolIcon("paste"), tr("C&oller"), QKeySequence::Paste, this, [view] { view->paste(); });
    QAction *delAct = em->addAction(toolIcon("delete"), tr("&Supprimer"), this, [view] { view->deleteSelection(); });
    delAct->setShortcut(QKeySequence::Delete);
    delAct->setShortcutContext(Qt::WidgetShortcut);       // la touche Suppr reste gérée par le schéma
    em->addSeparator();
    em->addAction(tr("&Tout sélectionner"), QKeySequence::SelectAll, this, [view] { view->selectAllItems(); });
    QAction *rotAct = em->addAction(toolIcon("rotate"), tr("&Pivoter de 90°  (R)"), this, [view] { view->rotateSelection(); });
    QAction *resetTxtAct = em->addAction(tr("Re&placer les textes déplacés (symboles sélectionnés)"), this, [view] { view->resetTexts(); });
    m_editActs << resetTxtAct;
    em->addSeparator();
    m_wireToolAct = em->addAction(toolIcon("wire"), tr("Placer un &conducteur  (W)"), this, [this](bool on) { m_view->setWireTool(on); });
    m_wireToolAct->setCheckable(true);
    QAction *linkAct = em->addAction(toolIcon("link"), tr("Placer un &renvoi de folio"), this, [view] { view->renvoiTool(); });
    m_benchActs << linkAct;
    m_editActs << cutAct << copyAct << pasteAct << delAct << rotAct << m_wireToolAct << linkAct;
    connect(view, &SchemaView::wireToolChanged, this, [this](bool on) {
        QSignalBlocker b(m_wireToolAct);
        m_wireToolAct->setChecked(on);
    });

    // Menu Folio (visible en électrotechnique seulement)
    QMenu *fo = menuBar()->addMenu(tr("F&olio"));
    m_folioMenu = fo;
    QAction *newFolioAct = fo->addAction(toolIcon("folio"), tr("&Nouveau"), QKeySequence("Ctrl+Shift+N"), this, [view] { view->addFolio(); });
    fo->addAction(tr("&Insérer (après le folio courant)"), this, [view] { view->insertFolio(); });
    fo->addAction(tr("&Renommer…"), this, [this] { renameFolio(m_view->currentFolio()); });
    QMenu *cls = fo->addMenu(tr("&Classer"));
    cls->addAction(tr("Déplacer vers la &gauche (avant)"), this, [view] { view->moveFolio(-1); });
    cls->addAction(tr("Déplacer vers la &droite (après)"), this, [view] { view->moveFolio(+1); });
    fo->addSeparator();
    fo->addAction(tr("&Effacer (vider le folio)"), this, [this] {
        if (QMessageBox::question(this, "Voltix", tr("Effacer tout le contenu de ce folio ?\n(Ctrl+Z pour annuler)")) == QMessageBox::Yes)
            m_view->clearFolio();
    });
    fo->addAction(tr("&Supprimer…"), this, [this] {
        if (m_view->folioCount() <= 1) {
            QMessageBox::information(this, "Voltix", tr("Le projet doit garder au moins un folio."));
            return;
        }
        if (QMessageBox::question(this, "Voltix", tr("Supprimer définitivement ce folio ?"))
            == QMessageBox::Yes)
            m_view->removeFolio();
    });
    fo->addAction(tr("&Dupliquer"), this, [view] { view->duplicateFolio(); });
    fo->addSeparator();
    fo->addAction(tr("Co&pier à partir de…"), this, [this] {
        QStringList names;
        QList<int> idx;
        for (int i = 0; i < m_view->folioCount(); ++i)
            if (i != m_view->currentFolio()) {
                names << QString("%1 - %2").arg(i + 1, 2, 10, QChar('0')).arg(m_view->folioTitle(i));
                idx << i;
            }
        if (names.isEmpty()) {
            QMessageBox::information(this, "Voltix", tr("Il n'y a pas d'autre folio dans le projet."));
            return;
        }
        bool ok = false;
        const QString t = QInputDialog::getItem(this, tr("Copier à partir de"), tr("Ajouter à ce folio le contenu du folio :"), names, 0, false, &ok);
        if (ok) m_view->copyFolioFrom(idx.value(names.indexOf(t), -1));
    });
    fo->addSeparator();
    QMenu *showF = fo->addMenu(tr("&Afficher le folio"));
    connect(showF, &QMenu::aboutToShow, this, [this, showF] {
        showF->clear();
        for (int i = 0; i < m_view->folioCount(); ++i) {
            QAction *a = showF->addAction(QString("%1 - %2").arg(i + 1, 2, 10, QChar('0')).arg(m_view->folioTitle(i)),
                                          this, [this, i] { m_view->setFolio(i); });
            a->setCheckable(true);
            a->setChecked(i == m_view->currentFolio());
        }
    });
    fo->addAction(tr("Folio &précédent"), QKeySequence("Ctrl+PgUp"), this,
                  [this] { m_view->setFolio(m_view->currentFolio() - 1); });
    fo->addAction(tr("Folio &suivant"), QKeySequence("Ctrl+PgDown"), this,
                  [this] { m_view->setFolio(m_view->currentFolio() + 1); });
    fo->addSeparator();
    fo->addAction(tr("&Cadre, cartouche et format de feuille…"), this, [this] { editProject(); });

    // Menu Optimisation (électrotechnique) : numérotation, listes, vérification
    QMenu *om = menuBar()->addMenu(tr("O&ptimisation"));
    m_optMenu = om;
    QAction *numAct = om->addAction(toolIcon("number"), tr("&Numéroter le schéma…"), this, [this] { numberDialog(); });
    m_benchActs << numAct;
    m_benchActs << om->addAction(tr("&Liste des objets…"), QKeySequence(Qt::Key_F6), this, [this] { objectListDialog(false); });
    m_benchActs << om->addAction(tr("Liste des &références croisées…"), this, [this] { objectListDialog(true); });
    om->addSeparator();
    m_benchActs << om->addAction(tr("&Vérification du schéma"), this, [view] { view->verifyElectrical(); });

    // Menu Affichage : vues, module, bibliothèque, accueil
    QMenu *vm = menuBar()->addMenu(tr("&Affichage"));
    vm->addAction(tr("&Rafraîchir l'écran"), this, [view] { view->viewport()->update(); view->scene()->update(); });
    QAction *fitAct = vm->addAction(toolIcon("fit"), tr("Vue du &folio entier"), QKeySequence("Ctrl+0"), this, [view] { view->zoomFit(); });
    vm->addAction(tr("Vue du &schéma entier"), QKeySequence("Ctrl+Shift+0"), this, [view] { view->zoomAll(); });
    vm->addAction(tr("&Effacer les surbrillances (désélectionner)"), this, [view] { view->clearSelectionItems(); });
    vm->addSeparator();
    QMenu *mm = vm->addMenu(tr("&Module"));
    auto *mg = new QActionGroup(this);
    for (int i = 0; i < 3; ++i) {
        QAction *a = mm->addAction(moduleTitle(kMods[i]));
        a->setCheckable(true);
        mg->addAction(a);
        m_modActs << a;
        const int m = kMods[i];
        connect(a, &QAction::triggered, this, [this, m] { enterModule(m); });
    }
    QAction *dockAct = m_dock->toggleViewAction();
    dockAct->setText(tr("Panneau &bibliothèque"));
    vm->addAction(dockAct);
    vm->addSeparator();
    QAction *welcomeAct = vm->addAction(tr("Afficher l'écran d'accueil au démarrage"));
    welcomeAct->setCheckable(true);
    welcomeAct->setChecked(QSettings().value("ui/welcome", true).toBool());
    connect(welcomeAct, &QAction::toggled, this,
            [](bool on) { QSettings().setValue("ui/welcome", on); });

    // Menu Fenêtre : journal
    QMenu *wm = menuBar()->addMenu(tr("Fe&nêtre"));
    m_journal = new QPlainTextEdit;
    m_journal->setReadOnly(true);
    m_journal->setMaximumBlockCount(2000);
    m_journalDock = new QDockWidget(tr("Journal"), this);
    m_journalDock->setObjectName("journal");
    m_journalDock->setWidget(m_journal);
    addDockWidget(Qt::BottomDockWidgetArea, m_journalDock);
    m_journalDock->hide();
    QAction *jAct = m_journalDock->toggleViewAction();
    jAct->setText(tr("Afficher le &journal"));
    wm->addAction(jAct);
    QAction *tbAct = wm->addAction(tr("Barre d'&outils"));
    tbAct->setCheckable(true);
    tbAct->setChecked(true);
    connect(statusBar(), &QStatusBar::messageChanged, this, [this](const QString &t) { logLine(t); });

    // Barre d'outils façon WinRelais
    m_toolBar = new QToolBar(tr("Outils"), this);
    m_toolBar->setObjectName("tools");
    m_toolBar->setIconSize(QSize(22, 22));
    insertToolBar(m_wireBar, m_toolBar);
    insertToolBarBreak(m_wireBar);
    m_toolBar->addAction(newAct);
    m_toolBar->addAction(openAct);
    m_toolBar->addAction(saveAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(m_undoAct);
    m_toolBar->addAction(m_redoAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(cutAct);
    m_toolBar->addAction(copyAct);
    m_toolBar->addAction(pasteAct);
    m_toolBar->addAction(delAct);
    m_toolBar->addAction(rotAct);
    m_toolBar->addSeparator();
    QAction *selAct = m_toolBar->addAction(toolIcon("select"), tr("Sélection (Échap)"), this, [view] { view->setWireTool(false); });
    m_toolBar->addAction(m_wireToolAct);
    m_toolBar->addAction(linkAct);
    m_toolBar->addSeparator();
    m_toolBar->addAction(fitAct);
    m_toolBarElec << m_toolBar->addSeparator();
    m_toolBar->addAction(newFolioAct);
    m_toolBar->addAction(numAct);
    m_toolBarElec << newFolioAct << numAct;
    m_labAct = m_toolBar->addAction(toolIcon("lab"), tr("Laboratoire"), this, [this] { showLab(m_module); });
    m_labAct->setToolTip(tr("Ouvrir le laboratoire : expériences animées"));
    if (auto *b = qobject_cast<QToolButton *>(m_toolBar->widgetForAction(m_labAct)))
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);   // nom visible : c'est la seule entrée du laboratoire
    vm->addAction(m_labAct);
    m_labAct->setVisible(false);
    m_editActs << selAct;
    connect(tbAct, &QAction::toggled, m_toolBar, &QToolBar::setVisible);
    cutAct->setToolTip(tr("Couper (Ctrl+X)"));
    copyAct->setToolTip(tr("Copier (Ctrl+C)"));
    pasteAct->setToolTip(tr("Coller (Ctrl+V)"));
    delAct->setToolTip(tr("Supprimer (Suppr)"));
    rotAct->setToolTip(tr("Pivoter de 90° (R)"));
    m_wireToolAct->setToolTip(tr("Placer un conducteur (W) : clic = coin, clic sur une broche = fin, Échap = terminer"));
    linkAct->setToolTip(tr("Placer un renvoi de folio : sélectionnez d'abord les fils (clic, Ctrl+clic ou cadre), puis choisissez le folio où ils réapparaissent"));
    newFolioAct->setToolTip(tr("Nouveau folio"));
    numAct->setToolTip(tr("Numéroter le schéma"));
    fitAct->setToolTip(tr("Vue du folio entier (Ctrl+0)"));

    // Menu Simulation (SPICE : electronique seulement ; banc virtuel : electrotechnique seulement)
    QMenu *sm = menuBar()->addMenu(tr("&Simulation"));
    m_simActs << sm->addAction(tr("Point de fonctionnement &DC"), QKeySequence(Qt::Key_F5), this,
                                [view] { view->simulateDC(); });
    m_simActs << sm->addAction(tr("&Transitoire…"), QKeySequence(Qt::Key_F6), this,
                                [view] { view->simulateTran(); });
    m_simActs << sm->addAction(tr("&Balayage DC…"), QKeySequence(Qt::Key_F7), this,
                                [view] { view->simulateSweep(); });
    m_simActs << sm->addAction(tr("Analyse &AC (Bode)…"), QKeySequence(Qt::Key_F8), this,
                                [view] { view->simulateAC(); });
    // électrotechnique : schéma animé (boutons, contacteurs, moteurs, automates)
    m_simElecAct = sm->addAction(tr("▶  &Simuler le schéma (mode animé)"), QKeySequence("Ctrl+F5"), this, [this, view] {
        if (view->simRunning()) view->stopSim();
        else view->startSim();
    });
    m_simElecAct->setCheckable(true);
    m_benchActs << m_simElecAct;
    m_benchActs << sm->addAction(tr("Alimentation du schéma (bornes d'arrivée)…"), this, [view] { view->editSimSupply(); });
    QAction *simSep = sm->addSeparator();
    m_benchActs << simSep;
    m_benchActs << sm->addAction(tr("Banc &virtuel d'électrotechnique…"), QKeySequence("Ctrl+B"), this,
                                  [] { openBench(); });

    // Menu Outils
    QMenu *tm = menuBar()->addMenu(tr("&Outils"));
    tm->addAction(tr("&Vérifier le projet"), QKeySequence(Qt::Key_F9), this,
                  [view] { view->verifyElectrical(); });
    QAction *toolSep = tm->addSeparator();
    m_benchActs << toolSep;
    m_benchActs << tm->addAction(tr("Banc virtuel d'électrotechnique…"), this, [] { openBench(); });

    // Menu Aide + mises à jour
    auto *updater = new UpdateChecker(this);
    QMenu *hm = menuBar()->addMenu(tr("&Aide"));
    hm->addAction(tr("Rechercher des mises à jour…"), this, [updater] { updater->check(true); });

    QAction *autoAct = hm->addAction(tr("Vérifier automatiquement les mises à jour"));
    autoAct->setCheckable(true);
    autoAct->setChecked(QSettings().value("update/auto", true).toBool());
    connect(autoAct, &QAction::toggled, this,
            [](bool on) { QSettings().setValue("update/auto", on); });

    // Langues : le choix est mémorisé et appliqué au prochain démarrage (proposé tout de suite)
    QMenu *lm = hm->addMenu(tr("&Langues"));
    auto *lg = new QActionGroup(this);
    const QString curLang = QSettings().value("ui/lang", "fr").toString();
    // nom de chaque langue écrit dans la langue elle-même
    const QList<QPair<QString, QString>> langs = {
        {"fr", "Français"}, {"en", "English"}, {"es", "Español"}, {"de", "Deutsch"}, {"it", "Italiano"},
        {"pt", "Português"}, {"zh_CN", "中文 (简体)"}, {"ar", "العربية"}};
    for (const auto &l : langs) {
        QAction *a = lm->addAction(l.second);
        a->setCheckable(true);
        a->setChecked(l.first == curLang);
        lg->addAction(a);
        const QString code = l.first;
        connect(a, &QAction::triggered, this, [this, code] {
            if (QSettings().value("ui/lang", "fr").toString() == code) return;
            QSettings().setValue("ui/lang", code);
            if (QMessageBox::question(this, tr("Langues"),
                                      tr("La nouvelle langue sera utilisée au prochain démarrage de Voltix.\n"
                                         "Redémarrer Voltix maintenant ?")) == QMessageBox::Yes) {
                if (close())                          // demande d'enregistrer si besoin, puis relance
                    QProcess::startDetached(QCoreApplication::applicationFilePath(), {});
            }
        });
    }

    hm->addSeparator();
    hm->addAction(tr("À &propos de Voltix"), this, [this] {
        QMessageBox::about(this, tr("À propos de Voltix"),
                           "<b>Voltix</b> " + UpdateChecker::currentVersion() + "<br>"
                           + tr("Éditeur de schémas avec simulation.<br><br>"
                                                                                "Simulation : <a href='https://ngspice.sourceforge.io'>ngspice</a> (licence BSD).<br>"
                                                                                "Interface : <a href='https://www.qt.io'>Qt</a> (LGPL).<br>"
                                                                                "Les textes de licence sont dans le dossier « licenses »."));
    });

    connect(view, &SchemaView::stateChanged, this, &MainWindow::updateState);
    connect(view, &SchemaView::simMessage, this, [this](const QString &t) { statusBar()->showMessage(t, 8000); });
    connect(view, &SchemaView::simStateChanged, this, [this](bool on) {
        QSignalBlocker b(m_simElecAct);
        m_simElecAct->setChecked(on);
        m_simBtn->setText(on ? tr("■  Arrêter") : tr("▶  Simuler"));
        m_simBtn->setChecked(on);
        m_dock->setEnabled(!on);
        updateState();
    });
    // bouton de simulation dans la barre « Fils » (électrotechnique)
    m_wireBar->addSeparator();
    m_simBtn = new QToolButton;
    m_simBtn->setText(tr("▶  Simuler"));
    m_simBtn->setCheckable(true);
    m_simBtn->setToolTip(tr("Simulation animée du schéma : cliquez sur les boutons poussoirs, commutateurs et "
                         "disjoncteurs ; les contacteurs, voyants, moteurs et automates réagissent (Ctrl+F5)."));
    m_simBtn->setStyleSheet("QToolButton { font-weight: bold; padding: 3px 10px; }"
                            "QToolButton:checked { background: rgb(60,200,90); }");
    m_wireBar->addWidget(m_simBtn);
    connect(m_simBtn, &QToolButton::clicked, this, [view] {
        if (view->simRunning()) view->stopSim();
        else view->startSim();
    });
    rebuildTabs();
    updateState();

    // démarrage : écran d'accueil, ou directement le dernier module
    QSettings s;
    m_module = s.value("ui/module", ModElectronics).toInt();
    if (m_module != ModElectronics && m_module != ModElectrotech && m_module != ModElectromag)
        m_module = ModElectronics;
    if (s.value("ui/welcome", true).toBool())
        showWelcome();
    else
        enterModule(m_module);

    QTimer::singleShot(3000, this, [updater] { updater->check(false); });
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::enterModule(int module)
{
    m_view->stopSim();
    // Un schéma appartient à un module : en changer ne reprend jamais le schéma de l'autre module.
    // On propose d'enregistrer s'il a été modifié, puis on repart d'une feuille vide.
    if (m_docModule != 0 && m_docModule != module) {
        if (!maybeSave()) {                              // « Annuler » : on reste où l'on est
            for (int i = 0; i < m_modActs.size() && i < 3; ++i)
                m_modActs[i]->setChecked(kMods[i] == m_module);
            return;
        }
        m_view->clearAll();
        m_path.clear();
        updateState();
    }
    m_docModule = module;
    m_module = module;
    m_view->setModule(module);
    QSettings().setValue("ui/module", module);
    for (int i = 0; i < m_modActs.size() && i < 3; ++i)
        m_modActs[i]->setChecked(kMods[i] == module);

    const bool sheet = (module == ModElectrotech);     // folios et cartouche : électrotechnique seulement
    m_view->setSheetEnabled(sheet);
    m_tabs->setVisible(sheet);
    m_folioMenu->menuAction()->setVisible(sheet);
    m_optMenu->menuAction()->setVisible(sheet);
    m_wireBar->setVisible(sheet);
    m_toolBar->setVisible(true);
    for (QAction *a : m_toolBarElec)
        a->setVisible(sheet);

    m_labAct->setVisible(module == ModElectromag || module == ModElectronics);
    // Simulation SPICE : électronique seulement. Banc virtuel d'électrotechnique : électrotechnique seulement.
    for (QAction *a : m_simActs) {
        a->setVisible(module == ModElectronics);
        a->setEnabled(module == ModElectronics);
    }
    for (QAction *a : m_benchActs) {
        a->setVisible(module == ModElectrotech);
        a->setEnabled(module == ModElectrotech);
    }

    menuBar()->setVisible(true);
    m_stack->setCurrentWidget(m_editor);
    m_dock->show();
    m_lib->setModule(module);
    m_view->setFocus();
}

void MainWindow::showWelcome()
{
    m_view->stopSim();
    m_dock->hide();
    m_wireBar->hide();
    m_toolBar->hide();
    menuBar()->setVisible(false);                      // écran d'accueil sans la bande de menus
    m_stack->setCurrentWidget(m_welcome);
    statusBar()->clearMessage();
    m_welcome->setFocus();
}

// Le laboratoire ne touche pas au schéma ouvert : on le retrouve tel quel en revenant à son module.
void MainWindow::showLab(int module)
{
    m_view->stopSim();
    EmLab *&lab = (module == ModElectronics) ? m_labElec : m_lab;
    if (!lab) {
        lab = new EmLab(module == ModElectronics ? EmLab::Electronics : EmLab::Electromagnetics, this);
        lab->onHome = [this] { showWelcome(); };
        lab->onSchema = [this, module] { enterModule(module); };
        m_stack->addWidget(lab);
    }
    m_dock->hide();
    m_wireBar->hide();
    m_toolBar->hide();
    menuBar()->setVisible(false);
    m_stack->setCurrentWidget(lab);
    statusBar()->clearMessage();
}

void MainWindow::rebuildTabs()
{
    QSignalBlocker block(m_tabs);
    while (m_tabs->count() > 0)
        m_tabs->removeTab(0);
    for (int i = 0; i < m_view->folioCount(); ++i)
        m_tabs->addTab(QString("%1 · %2").arg(i + 1, 2, 10, QChar('0')).arg(m_view->folioTitle(i)));
    m_tabs->setCurrentIndex(m_view->currentFolio());
}

void MainWindow::renameFolio(int i)
{
    bool ok = false;
    const QString t = QInputDialog::getText(this, tr("Renommer le folio"), tr("Titre du folio :"),
                                            QLineEdit::Normal, m_view->folioTitle(i), &ok);
    if (ok)
        m_view->renameFolio(i, t);
}

void MainWindow::editProject()
{
    ProjectDialog dlg(m_view->project(), this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_view->setProject(dlg.info());
    while (m_view->folioCount() < dlg.foliosWanted())      // modèle « 2 folios »
        m_view->addFolio();
}

void MainWindow::exportPdf()
{
    QString base = m_path.isEmpty() ? QString("schema") : QFileInfo(m_path).completeBaseName();
    QString p = QFileDialog::getSaveFileName(this, tr("Exporter en PDF"), base + ".pdf", tr("PDF (*.pdf)"));
    if (p.isEmpty())
        return;
    if (!p.endsWith(".pdf", Qt::CaseInsensitive))
        p += ".pdf";
    if (m_view->exportPdf(p))
        statusBar()->showMessage(tr("PDF exporté : ") + p, 6000);
    else
        QMessageBox::warning(this, "Voltix", tr("Impossible d'écrire le PDF."));
}

void MainWindow::updateState()
{
    const QString name = m_path.isEmpty() ? QString(tr("Sans titre")) : QFileInfo(m_path).fileName();
    setWindowTitle(QString(tr("Voltix - %1%2")).arg(name, m_view->isModified() ? " *" : ""));
    m_undoAct->setEnabled(m_view->canUndo() && !m_view->simRunning());
    m_redoAct->setEnabled(m_view->canRedo() && !m_view->simRunning());
    for (QAction *a : m_editActs)
        a->setEnabled(!m_view->simRunning());
}

bool MainWindow::maybeSave()
{
    if (!m_view->isModified())
        return true;
    const auto r = QMessageBox::question(
        this, "Voltix", tr("Le projet a été modifié. Voulez-vous l'enregistrer ?"),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (r == QMessageBox::Save)
        return saveFile();
    return r == QMessageBox::Discard;
}

void MainWindow::closeEvent(QCloseEvent *e)
{
    if (maybeSave())
        e->accept();
    else
        e->ignore();
}

void MainWindow::newFile()
{
    m_view->stopSim();
    if (!maybeSave())
        return;
    m_view->clearAll();
    m_path.clear();
    updateState();
}

bool MainWindow::openPath(const QString &path)
{
    m_view->stopSim();
    // Un schéma appartient à un seul module : il ne s'ouvre que dans celui-ci.
    const int fm = SchemaView::fileModule(path);
    if (fm == 0) {
        QMessageBox::warning(this, "Voltix", tr("Impossible de lire ce fichier."));
        return false;
    }
    const bool inEditor = (m_stack->currentWidget() == m_editor);
    if (inEditor && fm != m_module) {
        const auto r = QMessageBox::question(
            this, "Voltix",
            QString(tr("Ce schéma a été créé dans le module %1.\n"
                    "Il ne peut pas être ouvert dans le module %2.\n\n"
                    "Basculer vers le module %1 pour l'ouvrir ?"))
                .arg(moduleTitle(fm), moduleTitle(m_module)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (r != QMessageBox::Yes)
            return false;
    }
    if (!maybeSave())
        return false;
    if (m_docModule != fm) {
        m_view->clearAll();                  // le schéma courant est déjà enregistré ou abandonné
        m_docModule = 0;
        enterModule(fm);
    }
    if (!m_view->loadFromFile(path)) {
        QMessageBox::warning(this, "Voltix", tr("Impossible de lire ce fichier."));
        return false;
    }
    m_view->setModule(fm);
    m_path = path;
    if (m_stack->currentWidget() != m_editor)
        enterModule(fm);
    updateState();
    return true;
}

void MainWindow::openFile()
{
    const QString p = QFileDialog::getOpenFileName(this, tr("Ouvrir un schéma"), QString(),
                                                   tr("Schéma Voltix (*.voltix)"));
    if (!p.isEmpty())
        openPath(p);
}

bool MainWindow::saveFile()
{
    if (m_path.isEmpty())
        return saveFileAs();
    if (!m_view->saveToFile(m_path)) {
        QMessageBox::warning(this, "Voltix", tr("Impossible d'écrire le fichier."));
        return false;
    }
    updateState();
    return true;
}

bool MainWindow::saveFileAs()
{
    QString p = QFileDialog::getSaveFileName(this, tr("Enregistrer le schéma"), QString(),
                                             tr("Schéma Voltix (*.voltix)"));
    if (p.isEmpty())
        return false;
    if (!p.endsWith(".voltix"))
        p += ".voltix";
    const QString old = m_path;
    m_path = p;
    if (!saveFile()) {
        m_path = old;
        updateState();
        return false;
    }
    return true;
}

// ------------------------------------------------------------------
//  Journal (Fenêtre > Afficher le journal)
// ------------------------------------------------------------------
void MainWindow::logLine(const QString &text)
{
    if (!m_journal || text.trimmed().isEmpty())
        return;
    m_journal->appendPlainText(QDateTime::currentDateTime().toString("HH:mm:ss  ") + text);
}

// ------------------------------------------------------------------
//  Optimisation > Numéroter le schéma (présentation de WinRelais : Méthode / Folio)
// ------------------------------------------------------------------
void MainWindow::numberDialog()
{
    QDialog d(this);
    d.setWindowTitle(tr("Numéroter le schéma"));
    d.resize(640, 380);
    auto *lay = new QVBoxLayout(&d);
    auto *row = new QHBoxLayout;
    auto *list = new QListWidget;
    list->addItems({tr("Méthode"), tr("Folio")});
    list->setMaximumWidth(150);
    auto *pages = new QStackedWidget;
    row->addWidget(list);
    row->addWidget(pages, 1);
    lay->addLayout(row, 1);

    // page Méthode
    auto *pm = new QWidget;
    auto *ml = new QVBoxLayout(pm);
    auto *g1 = new QGroupBox(tr("Méthode de numérotation"));
    auto *gl1 = new QVBoxLayout(g1);
    auto *byPos = new QRadioButton(tr("Par préfixe (KM, KA, Q, F, S, H, X...), dans l'ordre des folios,\n"
                                   "puis des colonnes, puis de haut en bas"));
    byPos->setChecked(true);
    gl1->addWidget(byPos);
    auto *note = new QLabel(tr("Un contacteur garde un seul repère pour sa bobine et tous ses contacts : "
                            "le repère est donné d'après l'emplacement de la bobine. Les champs « Bobine » "
                            "des contacts et les bornes d'arrivée de la simulation suivent la nouvelle numérotation."));
    note->setWordWrap(true);
    gl1->addWidget(note);
    ml->addWidget(g1);
    ml->addStretch(1);
    pages->addWidget(pm);

    // page Folio
    auto *pf = new QWidget;
    auto *fl = new QVBoxLayout(pf);
    auto *g2 = new QGroupBox(tr("Folio concerné"));
    auto *gl2 = new QVBoxLayout(g2);
    const int cur = m_view->currentFolio();
    auto *one = new QRadioButton(QString(tr("Le folio actuellement visible   ( %1 - %2 )"))
                                     .arg(cur + 1, 2, 10, QChar('0')).arg(m_view->folioTitle(cur)));
    auto *all = new QRadioButton(QString(tr("Tous les folios   ( %1 )")).arg(m_view->folioCount()));
    one->setChecked(true);
    gl2->addWidget(one);
    gl2->addWidget(all);
    auto *n2 = new QLabel(tr("Avec « folio actuellement visible », les repères utilisés dans les autres folios "
                          "sont conservés et ne sont pas réattribués."));
    n2->setWordWrap(true);
    gl2->addWidget(n2);
    fl->addWidget(g2);
    fl->addStretch(1);
    pages->addWidget(pf);

    connect(list, &QListWidget::currentRowChanged, pages, &QStackedWidget::setCurrentIndex);
    list->setCurrentRow(1);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::accepted, &d, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    if (d.exec() != QDialog::Accepted)
        return;
    const int n = m_view->renumber(all->isChecked());
    statusBar()->showMessage(n ? QString(tr("Numérotation terminée : %1 repère(s) modifié(s).")).arg(n)
                               : QString(tr("Numérotation : les repères étaient déjà dans l'ordre.")), 8000);
}

// ------------------------------------------------------------------
//  Optimisation > Liste des objets (F6) / Liste des références croisées
// ------------------------------------------------------------------
void MainWindow::objectListDialog(bool crossRefs)
{
    const QList<QStringList> rows = m_view->objectList();   // folio, colonne, repère, désignation, valeur, bobine, rôle
    QDialog d(this);
    d.setWindowTitle(crossRefs ? tr("Liste des références croisées") : tr("Liste des objets"));
    d.resize(860, 520);
    auto *lay = new QVBoxLayout(&d);
    auto *t = new QTableWidget;
    QList<QStringList> data;
    QList<int> folioOf;
    if (!crossRefs) {
        t->setColumnCount(6);
        t->setHorizontalHeaderLabels({tr("Folio"), tr("Colonne"), tr("Repère"), tr("Désignation"), tr("Valeur"), tr("Bobine")});
        for (const QStringList &r : rows) {
            data << r.mid(0, 6);
            folioOf << r[0].toInt() - 1;
        }
    } else {
        // une ligne par repère commandé : emplacement du maître, puis de chaque contact
        struct X { QString master, name; QStringList no, nc, power; int folio = -1; };
        QMap<QString, X> map;
        for (const QStringList &r : rows) {
            const QString role = r[6];
            if (role.isEmpty()) continue;
            const QString where = r[0] + " - " + r[1];
            const QString key = ((role == "coil" || role == "thermal" || role == "breaker") ? r[2] : (r[5].trimmed().isEmpty() ? r[2] : r[5])).trimmed().toUpper();
            if (key.isEmpty()) continue;
            X &x = map[key];
            if (role == "coil" || role == "thermal" || role == "breaker") {
                x.master = where;
                x.name = r[3];
                x.folio = r[0].toInt() - 1;
            } else if (role == "power") x.power << where;
            else if (r.value(7).contains("_nc") || r.value(7).contains("_of")) x.nc << where;
            else x.no << where;
            if (x.folio < 0) x.folio = r[0].toInt() - 1;
        }
        t->setColumnCount(6);
        t->setHorizontalHeaderLabels({tr("Repère"), tr("Bobine / relais"), tr("Emplacement"), tr("Pôles de puissance"), tr("Contacts NO"), tr("Contacts NF")});
        for (auto it = map.cbegin(); it != map.cend(); ++it) {
            const X &x = it.value();
            data << QStringList{it.key(), x.name, x.master.isEmpty() ? QString(tr("(pas de bobine !)")) : x.master,
                                x.power.join("  "), x.no.join("  "), x.nc.join("  ")};
            folioOf << x.folio;
        }
    }
    t->setRowCount(int(data.size()));
    for (int i = 0; i < data.size(); ++i)
        for (int c = 0; c < data[i].size(); ++c) {
            auto *it = new QTableWidgetItem(data[i][c]);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            it->setData(Qt::UserRole, folioOf.value(i));
            t->setItem(i, c, it);
        }
    t->setSortingEnabled(true);
    t->horizontalHeader()->setStretchLastSection(true);
    t->resizeColumnsToContents();
    t->verticalHeader()->hide();
    lay->addWidget(t, 1);
    auto *info = new QLabel(tr("%1 ligne(s). Double-clic sur une ligne : afficher son folio.").arg(data.size()));
    lay->addWidget(info);
    auto *bb = new QDialogButtonBox(QDialogButtonBox::Close);
    QPushButton *exp = bb->addButton(tr("Exporter le tableau (CSV)…"), QDialogButtonBox::ActionRole);
    lay->addWidget(bb);
    connect(bb, &QDialogButtonBox::rejected, &d, &QDialog::reject);
    connect(t, &QTableWidget::cellDoubleClicked, &d, [this, t, &d](int r, int) {
        const int f = t->item(r, 0)->data(Qt::UserRole).toInt();
        if (f >= 0) m_view->setFolio(f);
        d.accept();
    });
    connect(exp, &QPushButton::clicked, &d, [this, t, crossRefs] {
        const QString base = m_path.isEmpty() ? QString("schema") : QFileInfo(m_path).completeBaseName();
        QString p = QFileDialog::getSaveFileName(this, tr("Exporter le tableau"),
                                                 base + (crossRefs ? "_references.csv" : "_objets.csv"), tr("CSV (*.csv)"));
        if (p.isEmpty()) return;
        QFile f(p);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, "Voltix", tr("Impossible d'écrire le fichier."));
            return;
        }
        QTextStream out(&f);
        out.setGenerateByteOrderMark(true);              // Excel reconnaît l'UTF-8
        auto cell = [](QString v) { v.replace('"', "\"\""); return '"' + v + '"'; };
        QStringList h;
        for (int c = 0; c < t->columnCount(); ++c) h << cell(t->horizontalHeaderItem(c)->text());
        out << h.join(';') << "\n";
        for (int r = 0; r < t->rowCount(); ++r) {
            QStringList l;
            for (int c = 0; c < t->columnCount(); ++c) l << cell(t->item(r, c) ? t->item(r, c)->text() : QString());
            out << l.join(';') << "\n";
        }
        statusBar()->showMessage(tr("Tableau exporté : ") + p, 6000);
    });
    d.exec();
}
