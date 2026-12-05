#pragma once
#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include "elib_spec.h"
#include "elib_data.h"
#include <QList>
#include <QString>

enum Module { ModElectronics = 1, ModElectrotech = 2, ModElectromag = 4, ModAll = 7 };

struct CatalogEntry {
    QString id;       // identifiant utilisé par makeSymbol()
    QString name;     // nom affiché
    QString group;    // groupe dans la bibliothèque
    int modules;      // modules où il apparaît
};

// appareils à plusieurs pôles : identifiant de la forme « mcb_3p »
struct PoleType {
    QString id, title, prefix, group;
    int module;
    int mask;         // bit n = existe en n pôles
};

inline const QList<PoleType> &poleTypes()
{
    static const QList<PoleType> t = {
                                       {"mcb",        "Disjoncteur magnétothermique",   "Q",  "Protection",                   ModElectrotech, 0x1E},
                                       {"mpcb",       "Disjoncteur moteur",             "Q",  "Protection",                   ModElectrotech, 0x08},
                                       {"rcd",        "Interrupteur différentiel",      "Q",  "Protection",                   ModElectrotech, 0x14},
                                       {"rcbo",       "Disjoncteur différentiel",       "Q",  "Protection",                   ModElectrotech, 0x14},
                                       {"surge",      "Parafoudre",                     "F",  "Protection",                   ModElectrotech, 0x1E},
                                       {"fuseholder", "Porte-fusible",                  "F",  "Protection",                   ModElectrotech, 0x0E},
                                       {"fusedisc",   "Sectionneur porte-fusible",      "Q",  "Protection",                   ModElectrotech, 0x0E},
                                       {"disc",       "Sectionneur",                    "Q",  "Sectionnement et commutation", ModElectrotech, 0x1E},
                                       {"swdisc",     "Interrupteur-sectionneur",       "Q",  "Sectionnement et commutation", ModElectrotech, 0x1E},
                                       {"sw",         "Interrupteur",                   "Q",  "Sectionnement et commutation", ModElectrotech, 0x1E},
                                       {"contactor",  "Contacteur (pôles de puissance)","KM", "Contacteurs et relais",        ModElectrotech, 0x1E},
                                       };
    return t;
}

inline const PoleType *poleType(const QString &id)
{
    for (const PoleType &t : poleTypes())
        if (t.id == id)
            return &t;
    return nullptr;
}

inline const QList<CatalogEntry> &catalog()
{
    static const QList<CatalogEntry> c = [] {
        QList<CatalogEntry> v = {

                                  {"resistor",    "Résistance",        "Composants passifs", ModAll},
                                  {"rheostat", "Résistance variable (rhéostat)", "Composants passifs", ModAll},
                                  {"pot",     "Potentiomètre",              "Composants passifs", ModAll},
                                  {"ntc",     "Thermistance CTN",           "Composants passifs", ModAll},
                                  {"ldr",      "Photorésistance (LDR)",          "Composants passifs", ModAll},
                                  {"inductor",    "Inductance",        "Composants passifs", ModAll},
                                  {"ind_fe",   "Inductance à noyau de fer",      "Composants passifs", ModAll},
                                  {"ind_var",  "Inductance variable",            "Composants passifs", ModAll},
                                  {"transformer", "Transformateur",    "Composants passifs", ModAll},
                                  {"transformer_iec", "Transformateur (deux cercles)", "Composants passifs", ModElectrotech | ModElectromag},
                                  {"transformer_ip", "Transformateur (secondaire en phase)",          "Composants passifs", ModAll},
                                  {"transformer_op", "Transformateur (secondaire en opposition de phase)", "Composants passifs", ModAll},
                                  {"capacitor",   "Condensateur",      "Composants passifs", ModAll},
                                  {"cap_pol",  "Condensateur polarisé",          "Composants passifs", ModAll},
                                  {"cap_var",  "Condensateur variable",          "Composants passifs", ModAll},
                                  {"quartz",  "Quartz",       "Composants passifs", ModElectronics},
                                  {"speaker", "Haut-parleur", "Composants passifs", ModAll},
                                  {"bell",     "Sonnerie",                       "Composants passifs", ModAll},
                                  {"bulb",     "Lampe",                          "Composants passifs", ModAll},

                                  {"vsource", "Source de tension DC", "Sources et repères", ModAll},
                                  {"vsin",    "Source sinus",      "Sources et repères", ModAll},
                                  {"vpulse",  "Source impulsion",  "Sources et repères", ModElectronics | ModElectromag},
                                  {"triangle", "Source triangle",  "Sources et repères", ModAll},
                                  {"ground",  "Masse",             "Sources et repères", ModAll},

                                  {"vmeter",  "Voltmètre",         "Mesure", ModAll},
                                  {"ammeter", "Ampèremètre",       "Mesure", ModAll},

                                  {"diode", "Diode",          "Semi-conducteurs", ModElectronics},
                                  {"npn",   "Transistor NPN", "Semi-conducteurs", ModElectronics},
                                  {"pnp",   "Transistor PNP", "Semi-conducteurs", ModElectronics},
                                  {"opamp", "Ampli-op",       "Semi-conducteurs", ModElectronics},
                                  {"zener",    "Diode Zener",     "Semi-conducteurs", ModElectronics},
                                  {"led",      "LED",             "Semi-conducteurs", ModElectronics},
                                  {"schottky", "Diode Schottky",  "Semi-conducteurs", ModElectronics},
                                  {"nmos",     "MOSFET canal N",  "Semi-conducteurs", ModElectronics},
                                  {"pmos",     "MOSFET canal P",  "Semi-conducteurs", ModElectronics},
                                  {"njfet",    "JFET canal N",    "Semi-conducteurs", ModElectronics},
                                  {"pjfet",    "JFET canal P",    "Semi-conducteurs", ModElectronics},
                                  {"thyristor","Thyristor",       "Semi-conducteurs", ModAll},
                                  {"triac",    "Triac",           "Semi-conducteurs", ModAll},
                                  {"diac",     "Diac",            "Semi-conducteurs", ModAll},
                                  {"bridge",   "Pont redresseur", "Semi-conducteurs", ModAll},
                                  {"photodiode","Photodiode",     "Semi-conducteurs", ModElectronics},
                                  {"tunnel",   "Diode tunnel",    "Semi-conducteurs", ModElectronics},


                                  {"lsrc",   "Entrée logique (0/1)", "Entrées / sorties logiques", ModElectronics},
                                  {"clock",  "Horloge",              "Entrées / sorties logiques", ModElectronics},
                                  {"lprobe", "Sonde logique",        "Entrées / sorties logiques", ModElectronics},



                                  {"summer",     "Sommateur",         "Blocs de commande", ModAll},
                                  {"gain",       "Gain",              "Blocs de commande", ModAll},
                                  {"comparator", "Comparateur",       "Blocs de commande", ModAll},
                                  {"vswitch",    "Interrupteur commandé", "Blocs de commande", ModAll},

                                  {"timer555", "Temporisateur 555",   "Circuits intégrés", ModElectronics},
                                  {"tl431",    "TL431",               "Circuits intégrés", ModElectronics},
                                  {"opto",     "Optocoupleur",        "Circuits intégrés", ModElectronics},

                                  {"igbt",     "IGBT (interrupteur commandé)", "Semi-conducteurs", ModAll},

                                  {"isource", "Source de courant DC",       "Sources et repères", ModAll},
                                  {"vcvs",    "Source tension / tension",   "Sources commandées", ModElectronics},
                                  {"vccs",    "Source courant / tension",   "Sources commandées", ModElectronics},
                                  {"cccs",    "Source courant / courant",   "Sources commandées", ModElectronics},
                                  {"ccvs",    "Source tension / courant",   "Sources commandées", ModElectronics},

                                  {"grid3", "Réseau triphasé",            "Alimentation et terre", ModElectrotech},
                                  {"earth", "Terre (PE)",                 "Alimentation et terre", ModElectrotech},
                                  {"psu",   "Alimentation AC/DC",         "Alimentation et terre", ModElectrotech},
                                  };
        auto addPoles = [&v](const QString &group) {
            for (const PoleType &t : poleTypes())
                if (t.group == group)
                    for (int n = 1; n <= 4; ++n)
                        if (t.mask & (1 << n))
                            v.append({QString("%1_%2p").arg(t.id).arg(n),
                                      QString("%1 %2P").arg(t.title).arg(n), t.group, t.module});
        };

        addPoles("Protection");
        v.append({"fuse",    "Fusible",                          "Protection", ModElectrotech});
        v.append({"thermal3", "Relais thermique (puissance)",    "Protection", ModElectrotech});

        addPoles("Sectionnement et commutation");

        addPoles("Contacteurs et relais");
        const QString g = "Contacteurs et relais";
        v.append({"coil",          "Bobine de contacteur",       g, ModElectrotech});
        v.append({"relay",         "Bobine de relais",           g, ModElectrotech});
        v.append({"timer_coil",    "Relais temporisé (bobine)",  g, ModElectrotech});
        v.append({"contact_no",    "Contact NO",                 g, ModElectrotech});
        v.append({"contact_nc",    "Contact NC",                 g, ModElectrotech});
        v.append({"contact_co",    "Contact inverseur",          g, ModElectrotech});
        v.append({"contact_td_no", "Contact NO temporisé",       g, ModElectrotech});
        v.append({"contact_td_nc", "Contact NC temporisé",       g, ModElectrotech});
        v.append({"thermal_nc",    "Contact thermique (NC)",     g, ModElectrotech});

        const QString m = "Moteurs et charges";
        v.append({"motor3",  "Moteur triphasé",             m, ModElectrotech});
        v.append({"motor1",  "Moteur monophasé",            m, ModElectrotech});
        v.append({"motordc", "Moteur à courant continu",    m, ModElectrotech});
        v.append({"valve",   "Électrovanne",                m, ModElectrotech});
        v.append({"heater",  "Résistance chauffante",       m, ModElectrotech});

        v.append({"plc", "Automate programmable", "Automate", ModElectrotech});

        v.append({"terminal", "Bornier", "Raccordement", ModElectrotech});

        const QString s = "Capteurs";
        v.append({"limit_no", "Fin de course NO",          s, ModElectrotech});
        v.append({"limit_nc", "Fin de course NC",          s, ModElectrotech});
        v.append({"level_no", "Détecteur de niveau",       s, ModElectrotech});
        v.append({"press_no", "Pressostat",                s, ModElectrotech});
        v.append({"therm_no", "Thermostat",                s, ModElectrotech});
        v.append({"sens_ind", "Capteur inductif (3 fils)", s, ModElectrotech});
        v.append({"sens_cap", "Capteur capacitif (3 fils)",s, ModElectrotech});
        v.append({"sens_pho", "Capteur photoélectrique (3 fils)", s, ModElectrotech});

        const QString k = "Commande et signalisation";
        v.append({"pushbutton_no", "Bouton poussoir NO",   k, ModElectrotech});
        v.append({"pushbutton_nc", "Bouton poussoir NC",   k, ModElectrotech});
        v.append({"estop",         "Arrêt d'urgence",      k, ModElectrotech});
        v.append({"selector",      "Commutateur à clé / sélecteur", k, ModElectrotech});
        v.append({"lamp",          "Voyant",               k, ModElectrotech});
        v.append({"buzzer",        "Avertisseur sonore",   k, ModElectrotech});
        // Électrotechnique : la bibliothèque affichée est celle de elib_data.h (dossiers façon WinRelais).
        // Les anciens symboles restent connus (ouverture des anciens schémas) mais ne sont plus proposés.
        for (CatalogEntry &e : v) {
            if (e.modules == ModElectrotech)
                e.modules = 0;
            else if (e.modules == (ModElectrotech | ModElectromag))
                e.modules = ModElectromag;
        }
        for (int i = 0; i < kLibCount; ++i)
            v.append({QString::fromUtf8(kLib[i].id), QString::fromUtf8(kLib[i].name),
                      QString::fromUtf8(kLib[i].group), ModElectrotech});
        // automates programmables (programme Grafcet + Ladder, double-clic pour programmer) et renvois de folio,
        // rangés à leur place alphabétique dans la liste des groupes (le panneau garde l'ordre du catalogue)
        auto insertGroup = [&v](const QString &g, const QList<CatalogEntry> &items) {
            int at = int(v.size());
            for (int k = 0; k < v.size(); ++k)
                if (v[k].id.startsWith("e_") && !v[k].group.startsWith('-')
                    && QString::localeAwareCompare(v[k].group, g) > 0) { at = k; break; }
            for (int i = int(items.size()) - 1; i >= 0; --i)
                v.insert(at, items[i]);
        };
        insertGroup("Automates programmables", {
            {"e_plc_16", "Automate 16 E/S (9 E / 7 S relais)", "Automates programmables", ModElectrotech},
            {"e_plc_24", "Automate 24 E/S (14 E / 10 S relais)", "Automates programmables", ModElectrotech},
            {"e_plc_40", "Automate 40 E/S (24 E / 16 S relais)", "Automates programmables", ModElectrotech}});
        insertGroup("Renvois de folio", {
            {"e_renvoi", "Renvoi de folio", "Renvois de folio", ModElectrotech}});
        return v;
    }();
    return c;
}

// Nom d'un groupe ou d'un composant de la bibliothèque dans la langue de l'interface (contexte « Lib »).
// Les repères en fin de nom (bornes 13-14, 3P, + N, NO, NC…) ne se traduisent pas : on les retire un à un
// jusqu'à trouver une traduction, puis on les remet tels quels (« Contact NO 13-14 » -> « Contact » + « NO 13-14 »).
inline QString libTr(const QString &s)
{
    static QHash<QString, QString> cache;
    const auto it = cache.constFind(s);
    if (it != cache.constEnd())
        return it.value();
    auto tr = [](const QString &t) { return QCoreApplication::translate("Lib", t.toUtf8().constData()); };
    QString res = tr(s);
    if (res == s) {
        static const QRegularExpression code(R"(^(?=.*\d)[0-9A-Za-z+/\-]+$|^\+$|^(N|Ph|PE|T|NO|NC)$)");
        const QStringList w = s.split(' ');
        for (int k = int(w.size()) - 1; k >= 1 && code.match(w[k]).hasMatch(); --k) {
            const QString head = w.mid(0, k).join(' ');
            const QString t = tr(head);
            if (t != head) {
                res = t + ' ' + w.mid(k).join(' ');
                break;
            }
        }
    }
    cache.insert(s, res);
    return res;
}

inline QString entryName(const QString &id)
{
    for (const CatalogEntry &e : catalog())
        if (e.id == id)
            return e.name;
    return id;
}

inline QString moduleTitle(int m)
{
    switch (m) {
    case ModElectronics: return QCoreApplication::translate("Voltix", "Électronique");
    case ModElectrotech: return QCoreApplication::translate("Voltix", "Électrotechnique");
    case ModElectromag:  return QCoreApplication::translate("Voltix", "Électromagnétique");
    default:             return QCoreApplication::translate("Voltix", "Tous les modules");
    }
}