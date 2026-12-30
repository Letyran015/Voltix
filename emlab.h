#pragma once
// Laboratoires d'électromagnétisme et d'électronique : expériences animées, réglages, courbes et relevés.
#include "emlab_core.h"

class QLabel;
class QTableWidget;
class QTextBrowser;
class QTreeWidget;
class QScrollArea;
class QTimer;
class QElapsedTimer;
class QPushButton;
class EmScene;

class EmLab : public QWidget
{
public:
    enum Kind { Electromagnetics, Electronics };
    explicit EmLab(Kind kind, QWidget *parent = nullptr);
    ~EmLab() override;
    std::function<void()> onHome, onSchema;                    // boutons « Accueil » et « Schéma »

    int count() const { return int(m_entries.size()); }
    void select(int i);
    void advance(double dt);                                   // une étape de calcul et d'affichage

protected:
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override;

private:
    void record();                                             // ajoute une ligne au tableau de mesures
    void refresh();
    std::vector<em::Entry> m_entries;
    std::unique_ptr<em::Experiment> m_exp;
    std::unique_ptr<em::Controls> m_ctl;
    std::unique_ptr<QElapsedTimer> m_clock;
    int m_index = -1;
    bool m_paused = false;
    EmScene *m_scene;
    em::Plot *m_plot;
    QTreeWidget *m_list;
    QScrollArea *m_ctlArea;
    QLabel *m_title, *m_values;
    QTextBrowser *m_help;
    QTableWidget *m_table;
    QPushButton *m_pause;
    QTimer *m_timer;
};
