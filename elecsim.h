// Voltix - simulation interactive des schémas d'électrotechnique (à la manière de Schémaplic)
// Modèle logique : chaque appareil relie ou non ses broches (contacts, disjoncteurs, bornes...),
// les sources posent des potentiels (L1 L2 L3 N, + / 0 V...), un récepteur est alimenté quand ses
// deux bornes voient deux potentiels compatibles d'une même source. Les bobines alimentées font
// basculer les contacts qui portent leur repère, jusqu'à un état stable. Les automates exécutent
// leur programme (Grafcet + Ladder) à chaque cycle.
#pragma once
#include "plc.h"

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVector>
#include <functional>

class SymbolItem;
class WireItem;
class AutomateItem;

class ElecSim : public QObject
{
    Q_OBJECT
public:
    // contenu d'un folio : symboles et fils (objets de la scène pour le folio affiché, temporaires sinon)
    struct Folio {
        QList<SymbolItem *> syms;
        QList<WireItem *> wires;
        bool shown = false;           // folio affiché : on met à jour l'aspect de ses objets
    };

    explicit ElecSim(QObject *parent = nullptr);
    ~ElecSim() override;

    void setFolios(const QList<Folio> &folios);   // (re)construit le modèle ; l'état manoeuvré est conservé
    void start();
    void stop();
    bool running() const { return m_running; }

    // souris : appui / relâchement sur un symbole (poussoirs fugitifs, commutateurs, disjoncteurs...)
    bool press(SymbolItem *s);
    void release();
    bool isManual(SymbolItem *s) const;

    QString status() const { return m_status; }

    // Alimentation par bornier : un schema sans symbole « Arrivee reseau » est alimente par les bornes
    // d'arrivee (bornier dont un cote n'est relie a rien). Cle « X1:2 » = borne 2 du bornier X1.
    struct SupplyTerm { QString key, guess; };
    bool hasSource() const;
    QList<SupplyTerm> supplyCandidates() const;
    void setSupplyMap(const QHash<QString, QString> &m) { m_supplyMap = m; if (m_running) { solve(); applyVisuals(); } }
    // automate : programme courant et mémoire (pour l'éditeur en visualisation dynamique)
    PlcRuntime *plcRuntime(int index) { return m_plc.contains(index) ? &m_plc[index] : nullptr; }
    void reloadPlc(int index);                    // programme modifié pendant la simulation

signals:
    void changed();                               // l'aspect des objets a changé
    void message(const QString &text);            // barre d'état

private:
    enum Kind { KNone, KBridge, KSwitch, KProtect, KSlave, KThermal, KCoil, KLoad, KLamp, KMotor3, KMotor6,
                KMotorDC, KSource, KSupply, KTransfo, KTransfo3, KPlc, KCounter,
                KPhase };                                 // KPhase : relais de contrôle de phases
    struct Pole { int a = -1, b = -1, c = -1; bool restClosed = false; };   // c >= 0 : inverseur (a commun, b NF, c NO)
    struct Comp {
        SymbolItem *sym = nullptr;
        int folio = 0, index = 0;
        QString kind, ref, master;               // master : repère de la bobine qui commande (esclave)
        Kind k = KNone;
        bool push = false;                        // poussoir fugitif
        bool sel3 = false;                        // commutateur 3 positions P1 - 0 - P2
        int timer = 0;                            // 1 : temporisé au travail ; 2 : au repos
        QList<Pole> poles;
        QList<QList<int>> bridges;                // broches toujours reliées entre elles
        QList<QPair<int, int>> loads;             // récepteurs : couples de broches
        QStringList pinNames;
        QVector<int> node;                        // noeud de chaque broche
        bool powered = false;
        int dir = 0;
        QString text;
    };

    void classify(Comp &c);
    bool contactActuated(const Comp &c) const;
    bool poleConducts(const Comp &c, const Pole &p, bool act) const;
    void solve();
    void applyVisuals();
    void tick();
    int delayMs(const QString &master) const;

    // potentiels
    struct Pot { QString sys; QString ph; };          // ph : 1 2 3 N PE + 0
    static bool compatible(const Pot &a, const Pot &b);

    QList<Folio> m_folios;
    QList<Comp> m_comps;
    QHash<SymbolItem *, int> m_bySym;
    QVector<int> m_wireNode;                          // noeud de chaque fil (tous folios à la suite)
    QList<WireItem *> m_allWires;
    QList<int> m_wireFolio;
    int m_nodes = 0;
    QList<QPair<int, int>> m_linkPairs;               // renvois de folio de même nom : noeuds reliés

    // résultat du dernier calcul
    QVector<int> m_group;                              // noeud -> groupe (union-find)
    QHash<int, QList<Pot>> m_pots;                     // groupe -> potentiels présents
    QSet<int> m_shortGroups;

    // état conservé
    QHash<QString, bool> m_user;                       // repère -> manoeuvré par l'utilisateur
    QHash<QString, int> m_sel3;                        // commutateur 3 positions : 0, 1 = P1, 2 = 0, 3 = P2
    QSet<int> m_phaseBad;                              // relais de contrôle : ordre des phases incorrect
    QHash<QString, int> m_breakers;                    // repère (minuscules) -> disjoncteur maître de contacts auxiliaires
    QHash<QString, bool> m_coil;                       // repère (minuscules) -> bobine alimentée
    QHash<QString, qint64> m_since;                    // repère -> instant du dernier changement d'état
    QSet<QString> m_tripped;                           // relais thermiques déclenchés
    QHash<int, PlcRuntime> m_plc;                      // index -> mémoire de l'automate
    QHash<int, PlcProgram> m_prog;
    QHash<int, bool> m_plcOn;
    QHash<int, bool> m_supplyOn;                       // alimentations / transformateurs : entrée alimentée
    QHash<QString, QString> m_supplyMap;               // borne d'arrivee -> potentiel (L1, L2, L3, N, PE, +24V, 0V)
    QVector<int> m_nodeUse;                            // nombre de broches et de fils sur chaque noeud
    int m_pressed = -1;

    bool m_running = false;
    QString m_status;
    QElapsedTimer m_clock;
    qint64 m_lastScan = 0;
    QTimer m_timer;
};
