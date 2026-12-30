#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QList>
#include <QMainWindow>
#include <QString>

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class SchemaView;
class WelcomePage;
class EmLab;
class LibraryPanel;
class QStackedWidget;
class QDockWidget;
class QTabBar;
class QToolBar;
class QAction;
class QToolButton;
class QCloseEvent;
class QMenu;
class QPlainTextEdit;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    bool openPath(const QString &path);     // ouvre un fichier .voltix

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    Ui::MainWindow *ui;
    SchemaView *m_view = nullptr;
    WelcomePage *m_welcome = nullptr;
    EmLab *m_lab = nullptr;       // laboratoires d'électromagnétisme et d'électronique (créés à la première ouverture)
    EmLab *m_labElec = nullptr;
    LibraryPanel *m_lib = nullptr;
    QStackedWidget *m_stack = nullptr;
    QWidget *m_editor = nullptr;
    QTabBar *m_tabs = nullptr;
    QToolBar *m_wireBar = nullptr;
    QDockWidget *m_dock = nullptr;
    QString m_path;
    int m_module = 1;
    int m_docModule = 0;          // module du schéma ouvert (0 = aucun)
    bool m_fitted = false;
    QAction *m_undoAct = nullptr;
    QAction *m_redoAct = nullptr;
    QList<QAction *> m_modActs;
    QMenu *m_folioMenu = nullptr;
    QList<QAction *> m_simActs;     // simulation SPICE : visible en electronique seulement
    QList<QAction *> m_benchActs;
    QAction *m_simElecAct = nullptr;  // simulation animée du schéma d'électrotechnique
    QAction *m_labAct = nullptr;      // ouvre le laboratoire du module affiché
    QToolButton *m_simBtn = nullptr;   // banc virtuel d'electrotechnique : visible en electrotechnique seulement
    QAction *m_wireToolAct = nullptr;  // outil « Placer un conducteur »
    QList<QAction *> m_editActs;       // actions d'édition (inactives pendant la simulation)
    QMenu *m_optMenu = nullptr;        // menu Optimisation (électrotechnique)
    QToolBar *m_toolBar = nullptr;     // barre d'outils principale
    QList<QAction *> m_toolBarElec;    // boutons propres à l'électrotechnique
    QPlainTextEdit *m_journal = nullptr;
    QDockWidget *m_journalDock = nullptr;

    void numberDialog();               // Optimisation > Numéroter le schéma
    void objectListDialog(bool crossRefs);
    void logLine(const QString &text);

    void enterModule(int module);
    void showWelcome();
    void showLab(int module);          // laboratoire du module électronique ou électromagnétique
    void rebuildTabs();
    void renameFolio(int i);
    void editProject();
    void exportPdf();
    void updateState();
    bool maybeSave();
    void newFile();
    void openFile();
    bool saveFile();
    bool saveFileAs();
};
#endif // MAINWINDOW_H