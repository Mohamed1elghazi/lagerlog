#pragma once

#include "theme.h"
#include "uihelpers.h"
#include "ui_mainwindow.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTableView>
#include <QToolBox>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QVariant>

// Layout refinements applied at runtime on top of mainwindow.ui.
// Colours are NOT set here - see theme.h.
namespace UiRedesign {

inline void clearLayout(QWidget *w)
{
    if (QLayout *old = w->layout()) {
        while (QLayoutItem *item = old->takeAt(0))
            delete item;
        delete old;
    }
}

inline QWidget *wrapAsCard(const QString &title, const QString &subtitle, QWidget *contentWidget, int maxWidth = 720)
{
    UiHelpers::restructureFormPage(contentWidget);

    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto *container = new QWidget();
    container->setAttribute(Qt::WA_StyledBackground, false);
    auto *outer = new QVBoxLayout(container);
    outer->setContentsMargins(8, 8, 8, 8);
    outer->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

    auto *card = new QFrame(container);
    card->setObjectName("formCard");
    if (maxWidth > 0)
        card->setMaximumWidth(maxWidth);
    card->setMinimumWidth(qMin(520, maxWidth));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 28, 32, 28);
    cardLayout->setSpacing(10);

    auto *titleLbl = new QLabel(title, card);
    titleLbl->setObjectName("cardTitle");
    cardLayout->addWidget(titleLbl);

    if (!subtitle.isEmpty()) {
        auto *subLbl = new QLabel(subtitle, card);
        subLbl->setObjectName("cardSubtitle");
        subLbl->setWordWrap(true);
        cardLayout->addWidget(subLbl);
    }

    cardLayout->addWidget(contentWidget);
    outer->addWidget(card);
    scroll->setWidget(container);
    return scroll;
}

inline void applyGlobalTheme(QMainWindow *win)
{
    if (!win)
        return;
    Theme::loadAndApply();
}

inline QFrame *makeSidebar(QWidget *parent, const QString &subtitle, int width)
{
    auto *sidebar = new QFrame(parent);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(width);
    auto *lay = new QVBoxLayout(sidebar);
    lay->setContentsMargins(18, 22, 18, 18);
    lay->setSpacing(4);

    auto *brand = new QLabel("PRODUKTIONSLAGER", sidebar);
    brand->setObjectName("brandTitle");
    auto *sub = new QLabel(subtitle, sidebar);
    sub->setObjectName("brandSub");
    sub->setWordWrap(true);
    lay->addWidget(brand);
    lay->addWidget(sub);
    lay->addSpacing(16);
    return sidebar;
}

inline void addSidebarHint(QFrame *sidebar, const QString &text)
{
    auto *hint = new QLabel(text, sidebar);
    hint->setObjectName("sideHint");
    hint->setWordWrap(true);
    sidebar->layout()->addWidget(hint);
}

inline void transformAdminUI(Ui::MainWindow *ui, QWidget *adminPage)
{
    if (!ui || !adminPage || adminPage->property("redesigned").toBool())
        return;
    adminPage->setProperty("redesigned", true);
    clearLayout(adminPage);

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QFrame *sidebar = makeSidebar(adminPage, "Systemadministration", 250);
    auto *sideLayout = static_cast<QVBoxLayout *>(sidebar->layout());
    auto *secLbl = new QLabel("DATENBANK-TABELLEN", sidebar);
    secLbl->setObjectName("sideSection");
    sideLayout->addWidget(secLbl);
    ui->treeWidget->setHeaderHidden(true);
    ui->treeWidget->setToolTip("Doppelklick öffnet die Tabelle in einem neuen Tab");
    sideLayout->addWidget(ui->treeWidget, 1);
    addSidebarHint(sidebar, "Doppelklick: Tabelle öffnen\nStrg+S: Speichern\nEntf: Zeile löschen");

    auto *centerArea = new QWidget(adminPage);
    auto *centerLayout = new QVBoxLayout(centerArea);
    centerLayout->setContentsMargins(20, 18, 12, 18);
    ui->tabWidget->setDocumentMode(false);
    centerLayout->addWidget(ui->tabWidget, 1);

    auto *rightCard = new QFrame(adminPage);
    rightCard->setObjectName("formCard");
    rightCard->setFixedWidth(290);
    auto *rightLayout = new QVBoxLayout(rightCard);
    rightLayout->setContentsMargins(16, 18, 16, 16);
    rightLayout->setSpacing(12);

    auto *toolTitle = new QLabel("Tabellenwerkzeuge", rightCard);
    toolTitle->setObjectName("cardTitle");
    rightLayout->addWidget(toolTitle);

    auto *btnRow = new QHBoxLayout();
    ui->submit_5->setText("Speichern");
    ui->submit_5->setObjectName("primaryAction");
    ui->submit_5->setToolTip("Änderungen in die Datenbank schreiben (Strg+S)");
    ui->revert_5->setText("Verwerfen");
    ui->revert_5->setToolTip("Ungespeicherte Änderungen zurücknehmen");
    btnRow->addWidget(ui->submit_5);
    btnRow->addWidget(ui->revert_5);
    rightLayout->addLayout(btnRow);

    ui->toolBox_5->setItemText(0, "Spalten ein-/ausblenden");
    rightLayout->addWidget(ui->toolBox_5, 1);

    auto *rightWrapper = new QWidget(adminPage);
    auto *rightWrapLayout = new QVBoxLayout(rightWrapper);
    rightWrapLayout->setContentsMargins(0, 18, 20, 18);
    rightWrapLayout->addWidget(rightCard);

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(centerArea, 1);
    rootLayout->addWidget(rightWrapper);
    adminPage->setLayout(rootLayout);
}

inline QPushButton *addNavButton(QFrame *sidebar, QButtonGroup *group, const QString &label, int idx)
{
    auto *btn = new QPushButton(label, sidebar);
    btn->setObjectName("navBtn");
    btn->setCheckable(true);
    btn->setCursor(Qt::PointingHandCursor);
    if (idx == 0)
        btn->setChecked(true);
    group->addButton(btn, idx);
    sidebar->layout()->addWidget(btn);
    return btn;
}

inline void addSideSection(QFrame *sidebar, const QString &text)
{
    auto *l = new QLabel(text, sidebar);
    l->setObjectName("sideSection");
    sidebar->layout()->addWidget(l);
}

inline void transformKaufleuteUI(Ui::MainWindow *ui, QWidget *kaufPage)
{
    if (!ui || !kaufPage || kaufPage->property("redesigned").toBool())
        return;
    kaufPage->setProperty("redesigned", true);

    QList<QWidget *> pages;
    while (ui->tabWidget_2->count() > 0) {
        pages.append(ui->tabWidget_2->widget(0));
        ui->tabWidget_2->removeTab(0);
    }
    ui->tabWidget_2->hide();
    ui->tabWidget_user3->setDocumentMode(false);
    clearLayout(kaufPage);

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QFrame *sidebar = makeSidebar(kaufPage, "Einkauf, Verkauf & Stammdaten", 250);
    auto *navGroup = new QButtonGroup(sidebar);
    navGroup->setExclusive(true);

    addNavButton(sidebar, navGroup, "Bestands- & Umsatzlisten", 0);
    addSideSection(sidebar, "BESTELLUNG & VERKAUF");
    addNavButton(sidebar, navGroup, "Normteile bestellen", 1);
    addNavButton(sidebar, navGroup, "Rohstoffe bestellen", 2);
    addNavButton(sidebar, navGroup, "Baugruppen verkaufen", 3);
    addSideSection(sidebar, "STAMMDATEN & PREISE");
    addNavButton(sidebar, navGroup, "Einkaufsartikel anlegen", 4);
    addNavButton(sidebar, navGroup, "Verkaufspreis ändern", 5);
    addNavButton(sidebar, navGroup, "Eigenfertigungsteil anlegen", 6);
    static_cast<QVBoxLayout *>(sidebar->layout())->addStretch();
    addSidebarHint(sidebar, "Strg+F: Suche\nF5: Listen aktualisieren");

    auto *contentArea = new QWidget(kaufPage);
    auto *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(20, 18, 20, 18);
    auto *stack = new QStackedWidget(contentArea);

    const QStringList titles = {
        "", "Normteile bestellen", "Rohstoffe bestellen", "Baugruppenverkauf erfassen",
        "Neuen Einkaufsartikel anlegen", "Verkaufspreis aktualisieren", "Eigenfertigungsteil anlegen"};
    const QStringList subtitles = {
        "",
        "Löst eine Bestellung für Normteile beim Lieferanten aus. Der Bestand wird sofort erhöht.",
        "Löst eine Rohstoffbestellung beim Lieferanten aus. Der Bestand wird sofort erhöht.",
        "Verbucht den Verkauf fertiger Baugruppen inklusive Speditionszuordnung.",
        "Legt einen neuen Einkaufsartikel mit Preis und Regalplatz an (Anfangsbestand 0).",
        "Aktualisiert den Verkaufspreis einer bestehenden Baugruppe.",
        "Registriert ein intern gefertigtes Teil mit Regalplatz im Artikelstamm."};

    for (int i = 0; i < pages.size(); ++i) {
        QWidget *p = pages.at(i);
        p->show();
        if (i == 0)
            stack->addWidget(p);
        else
            stack->addWidget(wrapAsCard(i < titles.size() ? titles.at(i) : "Formular",
                                        i < subtitles.size() ? subtitles.at(i) : "", p));
    }

    contentLayout->addWidget(stack, 1);
    QObject::connect(navGroup, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);

    for (QPushButton *pb : {ui->Normteilbestellen_pb, ui->rohstoff_bestellen_pb_4, ui->baugroupenverkauf_pb_2,
                            ui->einkaufsartikel_lbestellen_pb_3, ui->Verkaufpaenderen_pb_5, ui->NEinkTE_pb_6}) {
        if (pb) {
            pb->setObjectName("primaryAction");
            pb->setCursor(Qt::PointingHandCursor);
        }
    }

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(contentArea, 1);
    kaufPage->setLayout(rootLayout);
}

inline void transformLagermitarbeiterUI(Ui::MainWindow *ui, QWidget *lagerPage)
{
    if (!ui || !lagerPage || lagerPage->property("redesigned").toBool())
        return;
    lagerPage->setProperty("redesigned", true);

    auto *innerTabs = lagerPage->findChild<QTabWidget *>();
    if (!innerTabs || innerTabs->count() < 4)
        return;

    QWidget *tabTable = innerTabs->widget(0);
    QWidget *tabZubuchen = innerTabs->widget(1);
    QWidget *tabTeilAb = innerTabs->widget(2);
    QWidget *tabRohstoff = innerTabs->widget(3);

    while (innerTabs->count() > 0)
        innerTabs->removeTab(0);
    innerTabs->hide();

    auto *colBox = lagerPage->findChild<QComboBox *>("lagerColBox");
    auto *searchEdit = lagerPage->findChild<QLineEdit *>("lagerSearchEdit");
    auto *infoLbl = lagerPage->findChild<QLabel *>("lagerInfoLabel");
    auto *lowOnly = lagerPage->findChild<QCheckBox *>("lagerLowOnly");
    QPushButton *refreshBtn = nullptr;
    for (QPushButton *b : lagerPage->findChildren<QPushButton *>()) {
        if (b && b->text() == "Aktualisieren") {
            refreshBtn = b;
            break;
        }
    }

    clearLayout(lagerPage);

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    QFrame *sidebar = makeSidebar(lagerPage, "Logistik & Bestandsführung", 235);
    auto *navGroup = new QButtonGroup(sidebar);
    navGroup->setExclusive(true);
    addNavButton(sidebar, navGroup, "Artikelbestand", 0);
    addNavButton(sidebar, navGroup, "Artikel zubuchen", 1);
    addNavButton(sidebar, navGroup, "Teil abbuchen", 2);
    addNavButton(sidebar, navGroup, "Rohstoff abbuchen", 3);
    static_cast<QVBoxLayout *>(sidebar->layout())->addStretch();
    addSidebarHint(sidebar, "Strg+F: Suche\nF5: Aktualisieren\nKlick auf eine Zeile übernimmt die Artikelnummer in die Formulare");

    auto *contentArea = new QWidget(lagerPage);
    auto *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(20, 18, 20, 18);
    contentLayout->setSpacing(14);

    auto *topCard = new QFrame(contentArea);
    topCard->setObjectName("kpiCard");
    auto *topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(14, 10, 14, 10);
    topLayout->setSpacing(10);
    if (colBox) topLayout->addWidget(colBox);
    if (searchEdit) topLayout->addWidget(searchEdit, 1);
    if (lowOnly) topLayout->addWidget(lowOnly);
    if (infoLbl) topLayout->addWidget(infoLbl);
    if (refreshBtn) topLayout->addWidget(refreshBtn);

    auto *stack = new QStackedWidget(contentArea);
    QWidget *tablePage = new QWidget(stack);
    auto *tableLayout = new QVBoxLayout(tablePage);
    tableLayout->setContentsMargins(0, 0, 0, 0);
    tableLayout->setSpacing(14);
    tableLayout->addWidget(topCard);
    if (tabTable) {
        tabTable->show();
        tableLayout->addWidget(tabTable, 1);
    }
    stack->addWidget(tablePage);

    if (tabZubuchen) {
        tabZubuchen->show();
        stack->addWidget(wrapAsCard("Wareneingang / Artikel zubuchen",
                                    "Erhöht den Lagerbestand eines Artikels. Tipp: Klicken Sie in der Tabelle auf einen Artikel.",
                                    tabZubuchen));
    }
    if (tabTeilAb) {
        tabTeilAb->show();
        stack->addWidget(wrapAsCard("Teileentnahme für Baugruppe",
                                    "Bucht benötigte Einzelteile für eine Baugruppenfertigung aus dem Lager ab.",
                                    tabTeilAb));
    }
    if (tabRohstoff) {
        tabRohstoff->show();
        stack->addWidget(wrapAsCard("Rohstoffentnahme",
                                    "Bucht Rohmaterial für die Teilefertigung aus dem Bestand ab.",
                                    tabRohstoff));
    }

    contentLayout->addWidget(stack, 1);
    QObject::connect(navGroup, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);

    for (QPushButton *pb : {ui->zubuchen_pb, ui->teilabbuchen_pushb, ui->rohstoffabbuchen_pb_5}) {
        if (pb) {
            pb->setObjectName("primaryAction");
            pb->setCursor(Qt::PointingHandCursor);
        }
    }

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(contentArea, 1);
    lagerPage->setLayout(rootLayout);
}

} // namespace UiRedesign
