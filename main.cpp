#include "mainwindow.h"

#include <QApplication>
#include <QIcon>
#include <QLocale>
#include <QStringList>
#include <QTranslator>
#include <QSettings>
#include <QLibraryInfo>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("Voltix");
    QCoreApplication::setApplicationName("Voltix");
    QApplication::setWindowIcon(QIcon(":/img/voltix.png"));   // icône des fenêtres (Linux, macOS ; Windows : voltix.rc)

    // Langue de l'interface : choisie dans Aide > Langues (français par défaut, langue d'origine du code)
    const QString lang = QSettings().value("ui/lang", "fr").toString();
    QLocale::setDefault(QLocale(lang));
    // traductions fournies par Qt (boutons OK / Annuler / Appliquer, boîtes de dialogue standard...)
    static QTranslator qtTr, appTr;
    const QString qtDir = QLibraryInfo::path(QLibraryInfo::TranslationsPath);
    const QString appDir = QCoreApplication::applicationDirPath() + "/translations";
    if (qtTr.load("qtbase_" + lang, qtDir) || qtTr.load("qtbase_" + lang, appDir)
        || qtTr.load("qtbase_" + lang.left(2), qtDir) || qtTr.load("qtbase_" + lang.left(2), appDir))
        a.installTranslator(&qtTr);
    // traductions de Voltix (intégrées à l'exécutable par qt_add_translations)
    if (lang != "fr" && appTr.load(":/i18n/Voltix_" + lang))
        a.installTranslator(&appTr);
    if (lang == "ar")                                    // écriture de droite à gauche
        a.setLayoutDirection(Qt::RightToLeft);

    MainWindow w;
    w.show();

    const QStringList args = QCoreApplication::arguments();
    if (args.size() > 1 && args[1].endsWith(".voltix", Qt::CaseInsensitive))
        w.openPath(args[1]);

    return a.exec();
}