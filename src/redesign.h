#pragma once

#include "ui_mainwindow.h"
#include <QButtonGroup>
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

namespace UiRedesign {

inline QWidget* wrapAsCard(const QString &title, const QString &subtitle, QWidget *contentWidget, int maxWidth = 680)
{
    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setStyleSheet("QScrollArea { background: transparent; }");

    auto *container = new QWidget();
    container->setStyleSheet("background: transparent;");
    auto *outer = new QVBoxLayout(container);
    outer->setContentsMargins(24, 24, 24, 24);
    outer->setAlignment(Qt::AlignTop | Qt::AlignHCenter);

    auto *card = new QFrame(container);
    card->setObjectName("formCard");
    if (maxWidth > 0)
        card->setMaximumWidth(maxWidth);
    card->setMinimumWidth(qMin(500, maxWidth));

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 24, 28, 24);
    cardLayout->setSpacing(12);

    auto *titleLbl = new QLabel(title, card);
    titleLbl->setStyleSheet("font-size: 14pt; font-weight: 700; color: #0f172a;");
    cardLayout->addWidget(titleLbl);

    if (!subtitle.isEmpty()) {
        auto *subLbl = new QLabel(subtitle, card);
        subLbl->setWordWrap(true);
        subLbl->setStyleSheet("font-size: 9.5pt; color: #64748b; margin-bottom: 8px;");
        cardLayout->addWidget(subLbl);
    }

    contentWidget->setStyleSheet("QGroupBox { border: none; margin: 0; padding: 0; background: transparent; } "
                                 "QGroupBox::title { color: transparent; }");
    cardLayout->addWidget(contentWidget);

    outer->addWidget(card);
    scroll->setWidget(container);
    return scroll;
}

inline void applyGlobalTheme(QMainWindow *win)
{
    if (!win)
        return;

    win->setStyleSheet(R"(
        QMainWindow, QWidget#centralwidget {
            background-color: #f1f5f9;
            font-family: "Segoe UI", Arial, sans-serif;
            font-size: 10pt;
            color: #0f172a;
        }
        QFrame#sidebar {
            background-color: #0f172a;
            border-right: 1px solid #1e293b;
        }
        QLabel#brandTitle {
            color: #ffffff;
            font-size: 13pt;
            font-weight: 700;
            padding: 4px 0;
        }
        QLabel#brandSub {
            color: #94a3b8;
            font-size: 8.5pt;
        }
        QLabel#sideSection {
            color: #64748b;
            font-size: 8pt;
            font-weight: 700;
            padding-top: 8px;
        }
        QPushButton#navBtn {
            background-color: transparent;
            color: #cbd5e1;
            border: none;
            border-radius: 8px;
            padding: 10px 14px;
            text-align: left;
            font-size: 10pt;
            font-weight: 600;
        }
        QPushButton#navBtn:hover {
            background-color: #1e293b;
            color: #ffffff;
        }
        QPushButton#navBtn:checked {
            background-color: #2563eb;
            color: #ffffff;
        }
        QFrame#formCard, QFrame#kpiCard {
            background-color: #ffffff;
            border: 1px solid #e2e8f0;
            border-radius: 12px;
        }
        QLineEdit, QComboBox {
            background-color: #f8fafc;
            color: #0f172a;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            padding: 8px 12px;
            min-height: 22px;
            font-size: 10pt;
        }
        QLineEdit:focus, QComboBox:focus {
            background-color: #ffffff;
            border: 2px solid #2563eb;
        }
        QLineEdit:read-only {
            background-color: #e2e8f0;
            color: #475569;
        }
        QPushButton {
            background-color: #ffffff;
            color: #1e293b;
            border: 1px solid #cbd5e1;
            border-radius: 8px;
            padding: 8px 16px;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #f8fafc;
            border-color: #94a3b8;
        }
        QPushButton#primaryAction {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            padding: 10px 20px;
            font-size: 10.5pt;
            font-weight: 700;
        }
        QPushButton#primaryAction:hover {
            background-color: #1d4ed8;
        }
        QTableView {
            background-color: #ffffff;
            alternate-background-color: #f8fafc;
            color: #0f172a;
            gridline-color: #f1f5f9;
            border: 1px solid #e2e8f0;
            border-radius: 10px;
            selection-background-color: #dbeafe;
            selection-color: #1e3a8a;
        }
        QHeaderView::section {
            background-color: #f8fafc;
            color: #475569;
            font-weight: 700;
            padding: 9px 12px;
            border: none;
            border-bottom: 1px solid #e2e8f0;
        }
        QToolBox::tab {
            background-color: #e2e8f0;
            color: #1e293b;
            border-radius: 6px;
            padding: 6px 10px;
            font-weight: 600;
        }
        QToolBox::tab:selected {
            background-color: #2563eb;
            color: #ffffff;
        }
    )");
}

inline void transformAdminUI(Ui::MainWindow *ui, QWidget *adminPage)
{
    if (!ui || !adminPage || adminPage->property("redesigned").toBool())
        return;
    adminPage->setProperty("redesigned", true);

    if (QLayout *oldLayout = adminPage->layout()) {
        QLayoutItem *item = nullptr;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item;
        }
        delete oldLayout;
    }

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // 1. Dunkle Sidebar mit Tabellenbaum
    auto *sidebar = new QFrame(adminPage);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(250);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 20, 16, 20);
    sideLayout->setSpacing(8);

    auto *brand = new QLabel("PRODUKTIONSLAGER", sidebar);
    brand->setObjectName("brandTitle");
    auto *sub = new QLabel("Systemadministration", sidebar);
    sub->setObjectName("brandSub");
    sideLayout->addWidget(brand);
    sideLayout->addWidget(sub);

    auto *secLbl = new QLabel("DATENBANK-TABELLEN", sidebar);
    secLbl->setObjectName("sideSection");
    sideLayout->addWidget(secLbl);

    ui->treeWidget->setHeaderHidden(true);
    ui->treeWidget->setStyleSheet(
        "QTreeWidget { background-color: #1e293b; color: #f8fafc; border: 1px solid #334155; "
        "border-radius: 8px; padding: 6px; font-size: 10pt; }"
        "QTreeWidget::item { padding: 6px 8px; border-radius: 6px; }"
        "QTreeWidget::item:hover { background-color: #334155; }"
        "QTreeWidget::item:selected { background-color: #2563eb; color: #ffffff; }"
    );
    sideLayout->addWidget(ui->treeWidget, 1);

    // 2. Mittlerer Tabellenbereich
    auto *centerArea = new QWidget(adminPage);
    auto *centerLayout = new QVBoxLayout(centerArea);
    centerLayout->setContentsMargins(16, 16, 12, 16);
    centerLayout->setSpacing(12);
    centerLayout->addWidget(ui->tabWidget, 1);

    // 3. Rechte Werkzeug-Karte (Submit / Revert / Filter / Neu)
    auto *rightCard = new QFrame(adminPage);
    rightCard->setObjectName("formCard");
    rightCard->setFixedWidth(280);
    auto *rightLayout = new QVBoxLayout(rightCard);
    rightLayout->setContentsMargins(14, 16, 14, 16);
    rightLayout->setSpacing(10);

    auto *toolTitle = new QLabel("Tabellenwerkzeuge", rightCard);
    toolTitle->setStyleSheet("font-size: 11pt; font-weight: 700; color: #0f172a;");
    rightLayout->addWidget(toolTitle);

    auto *btnRow = new QHBoxLayout();
    ui->submit_5->setText("Speichern");
    ui->submit_5->setObjectName("primaryAction");
    ui->revert_5->setText("Verwerfen");
    btnRow->addWidget(ui->submit_5);
    btnRow->addWidget(ui->revert_5);
    rightLayout->addLayout(btnRow);

    ui->toolBox_5->setItemText(0, "Spalten ein-/ausblenden");
    rightLayout->addWidget(ui->toolBox_5, 1);

    auto *rightWrapper = new QWidget(adminPage);
    auto *rightWrapLayout = new QVBoxLayout(rightWrapper);
    rightWrapLayout->setContentsMargins(0, 16, 16, 16);
    rightWrapLayout->addWidget(rightCard);

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(centerArea, 1);
    rootLayout->addWidget(rightWrapper);
    adminPage->setLayout(rootLayout);
}

inline void transformKaufleuteUI(Ui::MainWindow *ui, QWidget *kaufPage)
{
    if (!ui || !kaufPage || kaufPage->property("redesigned").toBool())
        return;
    kaufPage->setProperty("redesigned", true);

    // Bestehende 7 Tabs aus tabWidget_2 entnehmen
    QList<QWidget*> pages;
    while (ui->tabWidget_2->count() > 0) {
        pages.append(ui->tabWidget_2->widget(0));
        ui->tabWidget_2->removeTab(0);
    }
    ui->tabWidget_2->hide();

    if (QLayout *oldLayout = kaufPage->layout()) {
        QLayoutItem *item = nullptr;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item;
        }
        delete oldLayout;
    }

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    // Dunkle Sidebar
    auto *sidebar = new QFrame(kaufPage);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(245);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 20, 16, 20);
    sideLayout->setSpacing(5);

    auto *brand = new QLabel("PRODUKTIONSLAGER", sidebar);
    brand->setObjectName("brandTitle");
    auto *sub = new QLabel("Einkauf, Verkauf & Stammdaten", sidebar);
    sub->setObjectName("brandSub");
    sideLayout->addWidget(brand);
    sideLayout->addWidget(sub);
    sideLayout->addSpacing(14);

    auto *navGroup = new QButtonGroup(sidebar);
    navGroup->setExclusive(true);

    auto addNav = [&](const QString &label, int idx) {
        auto *btn = new QPushButton(label, sidebar);
        btn->setObjectName("navBtn");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        if (idx == 0) btn->setChecked(true);
        navGroup->addButton(btn, idx);
        sideLayout->addWidget(btn);
    };

    addNav("  Bestands- & Umsatzlisten", 0);
    auto *secOrder = new QLabel("BESTELLUNG & VERKAUF", sidebar);
    secOrder->setObjectName("sideSection");
    sideLayout->addWidget(secOrder);
    addNav("  Normteile bestellen", 1);
    addNav("  Rohstoffe bestellen", 2);
    addNav("  Baugruppen verkaufen", 3);

    auto *secMaster = new QLabel("STAMMDATEN & PREISE", sidebar);
    secMaster->setObjectName("sideSection");
    sideLayout->addWidget(secMaster);
    addNav("  Einkaufsartikel anlegen", 4);
    addNav("  Verkaufspreis ändern", 5);
    addNav("  Eigenfertigungsteil anlegen", 6);
    sideLayout->addStretch();

    // Arbeitsbereich
    auto *contentArea = new QWidget(kaufPage);
    auto *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(20, 16, 20, 16);

    auto *stack = new QStackedWidget(contentArea);

    const QStringList titles = {
        "",
        "Normteile bestellen",
        "Rohstoffe bestellen",
        "Baugruppenverkauf erfassen",
        "Neuen Einkaufsartikel anlegen",
        "Verkaufspreis aktualisieren",
        "Nicht-Einkaufsteil erstellen"
    };
    const QStringList subtitles = {
        "",
        "Löst eine Bestellung für Normteile beim Lieferanten über die Stored Procedure NTbestellen aus.",
        "Löst eine Rohstoffbestellung beim Lieferanten über RSbestellen aus.",
        "Verbucht den Verkauf von fertigen Baugruppen an Kunden inkl. Speditionszuordnung.",
        "Legt einen neuen Einkaufsartikel inkl. Anfangsbestand, Preis und Regalplatz an.",
        "Aktualisiert den Verkaufspreis eines bestehenden Artikels in der Datenbank.",
        "Registriert ein intern gefertigtes Teil mit Lagerregal im Artikelstamm."
    };

    for (int i = 0; i < pages.size(); ++i) {
        QWidget *p = pages.at(i);
        p->show();
        if (i == 0) {
            stack->addWidget(p);
        } else {
            const QString t = (i < titles.size()) ? titles.at(i) : "Formular";
            const QString s = (i < subtitles.size()) ? subtitles.at(i) : "";
            stack->addWidget(wrapAsCard(t, s, p, 720));
        }
    }

    contentLayout->addWidget(stack, 1);
    QObject::connect(navGroup, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);

    for (QPushButton *pb : {
             ui->Normteilbestellen_pb,
             ui->rohstoff_bestellen_pb_4,
             ui->baugroupenverkauf_pb_2,
             ui->einkaufsartikel_lbestellen_pb_3,
             ui->Verkaufpaenderen_pb_5,
             ui->NEinkTE_pb_6
         }) {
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

    auto *innerTabs = lagerPage->findChild<QTabWidget*>();
    if (!innerTabs || innerTabs->count() < 4)
        return;

    QWidget *tabTable    = innerTabs->widget(0);
    QWidget *tabZubuchen = innerTabs->widget(1);
    QWidget *tabTeilAb   = innerTabs->widget(2);
    QWidget *tabRohstoff = innerTabs->widget(3);

    while (innerTabs->count() > 0) {
        innerTabs->removeTab(0);
    }
    innerTabs->hide();

    auto *colBox     = lagerPage->findChild<QComboBox*>("lagerColBox");
    auto *searchEdit = lagerPage->findChild<QLineEdit*>("lagerSearchEdit");
    auto *infoLbl    = lagerPage->findChild<QLabel*>("lagerInfoLabel");
    QPushButton *refreshBtn = nullptr;
    for (QPushButton *b : lagerPage->findChildren<QPushButton*>()) {
        if (b && b->text() == "Aktualisieren") {
            refreshBtn = b;
            break;
        }
    }

    if (QLayout *oldLayout = lagerPage->layout()) {
        QLayoutItem *item = nullptr;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item;
        }
        delete oldLayout;
    }

    auto *rootLayout = new QHBoxLayout();
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    auto *sidebar = new QFrame(lagerPage);
    sidebar->setObjectName("sidebar");
    sidebar->setFixedWidth(235);
    auto *sideLayout = new QVBoxLayout(sidebar);
    sideLayout->setContentsMargins(16, 20, 16, 20);
    sideLayout->setSpacing(6);

    auto *brand = new QLabel("PRODUKTIONSLAGER", sidebar);
    brand->setObjectName("brandTitle");
    auto *sub = new QLabel("Logistik & Bestandsführung", sidebar);
    sub->setObjectName("brandSub");
    sideLayout->addWidget(brand);
    sideLayout->addWidget(sub);
    sideLayout->addSpacing(18);

    auto *navGroup = new QButtonGroup(sidebar);
    navGroup->setExclusive(true);

    auto addNavButton = [&](const QString &text, int pageIdx) {
        auto *btn = new QPushButton(text, sidebar);
        btn->setObjectName("navBtn");
        btn->setCheckable(true);
        btn->setCursor(Qt::PointingHandCursor);
        if (pageIdx == 0) btn->setChecked(true);
        navGroup->addButton(btn, pageIdx);
        sideLayout->addWidget(btn);
    };

    addNavButton("  Artikelbestand", 0);
    addNavButton("  Artikel zubuchen", 1);
    addNavButton("  Teil abbuchen", 2);
    addNavButton("  Rohstoff abbuchen", 3);
    sideLayout->addStretch();

    auto *contentArea = new QWidget(lagerPage);
    auto *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(20, 16, 20, 16);
    contentLayout->setSpacing(14);

    auto *topCard = new QFrame(contentArea);
    topCard->setObjectName("kpiCard");
    auto *topLayout = new QHBoxLayout(topCard);
    topLayout->setContentsMargins(14, 10, 14, 10);

    if (colBox)     topLayout->addWidget(colBox);
    if (searchEdit) topLayout->addWidget(searchEdit, 1);
    if (infoLbl) {
        infoLbl->setStyleSheet("background-color: #fef3c7; color: #92400e; border-radius: 12px; padding: 5px 12px; font-weight: 700;");
        topLayout->addWidget(infoLbl);
    }
    if (refreshBtn) topLayout->addWidget(refreshBtn);
    contentLayout->addWidget(topCard);

    auto *stack = new QStackedWidget(contentArea);
    if (tabTable) {
        tabTable->show();
        stack->addWidget(tabTable);
    }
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

    for (QPushButton *pb : { ui->zubuchen_pb, ui->teilabbuchen_pushb, ui->rohstoffabbuchen_pb_5 }) {
        if (pb) {
            pb->setObjectName("primaryAction");
            pb->setCursor(Qt::PointingHandCursor);
        }
    }
    for (QLineEdit *pnr : { ui->persnr_2, ui->persnr_5, ui->Personal_nr }) {
        if (pnr) {
            pnr->setReadOnly(true);
        }
    }

    rootLayout->addWidget(sidebar);
    rootLayout->addWidget(contentArea, 1);
    lagerPage->setLayout(rootLayout);
}

} // namespace UiRedesign
