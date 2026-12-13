#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "redesign.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QPushButton>
#include <QRegularExpression>
#include <QTextStream>
#include <QTimer>

namespace {

class ActivityWatcher : public QObject
{
public:
    explicit ActivityWatcher(QTimer *timer, QObject *parent = nullptr)
        : QObject(parent), m_timer(timer) {}

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::KeyPress:
        case QEvent::Wheel:
            if (m_timer && m_timer->isActive()) {
                m_timer->start();
            }
            break;
        default:
            break;
        }
        return QObject::eventFilter(obj, event);
    }

private:
    QTimer *m_timer = nullptr;
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    UiRedesign::applyGlobalTheme(this);
    setMinimumSize(860, 580);
    setWindowIcon(style()->standardIcon(QStyle::SP_ComputerIcon));

    const QString configPath = QCoreApplication::applicationDirPath() + "/config.ini";
    int timeoutMinutes = 15;
    QString dbError;

    const bool dbConnected = m_dbManager.connectFromConfig(configPath, timeoutMinutes, dbError);

    auto *sessionTimer = new QTimer(this);
    sessionTimer->setObjectName("sessionTimeoutTimer");
    sessionTimer->setInterval(timeoutMinutes * 60 * 1000);
    sessionTimer->setSingleShot(true);
    connect(sessionTimer, &QTimer::timeout, this, [this]() {
        if (currentPersonalNr.isEmpty())
            return;
        resetSessionState();
        hide();
        anmeldeseite->clearInputs();
        anmeldeseite->open();
        QMessageBox::information(anmeldeseite, "Sitzung abgelaufen",
            "Sie wurden aus Sicherheitsgründen nach Inaktivität automatisch abgemeldet.");
    });
    qApp->installEventFilter(new ActivityWatcher(sessionTimer, this));

    anmeldeseite = new Anmeldeseite(this);
    connect(anmeldeseite, &Anmeldeseite::sende_anmelde_daten, this, &MainWindow::get_zugangsdaten);
    connect(anmeldeseite, &QDialog::rejected, qApp, &QApplication::quit);

    connect(ui->tabWidget, &QTabWidget::tabBarClicked, this, &MainWindow::tabWidget_tabBarClicked);
    connect(ui->submit_5, &QPushButton::clicked, this, &MainWindow::submit_clicked);
    connect(ui->revert_5, &QPushButton::clicked, this, &MainWindow::revert_clicked);

    connect(ui->tabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        if (index >= 0 && index < models_list.size()) {
            toolbox_widgets_erstellen(models_list.at(index));
        }
    });

    setupTopUserBar();

    if (dbConnected) {
        anmeldeseite->open();
    } else {
        QMessageBox::critical(this, "Datenbankfehler",
            "Die Verbindung zur Datenbank konnte nicht hergestellt werden (prüfen Sie config.ini):\n" + dbError);
        QTimer::singleShot(0, qApp, &QApplication::quit);
    }
}

MainWindow::~MainWindow()
{
    m_dbManager.disconnect();
    delete ui;
}

void MainWindow::setupTopUserBar()
{
    auto *cornerWidget = new QWidget(this);
    auto *layout = new QHBoxLayout(cornerWidget);
    layout->setContentsMargins(0, 2, 8, 2);
    layout->setSpacing(8);

    userStatusLabel = new QLabel(cornerWidget);
    userStatusLabel->setStyleSheet("font-weight: bold; color: #1e293b; padding-right: 6px;");

    auto *exportBtn = new QPushButton("CSV-Export", cornerWidget);
    exportBtn->setIcon(style()->standardIcon(QStyle::SP_DialogSaveButton));

    auto *pwBtn = new QPushButton("Passwort ändern", cornerWidget);
    pwBtn->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));

    auto *logoutBtn = new QPushButton("Benutzer wechseln / Abmelden", cornerWidget);
    logoutBtn->setIcon(style()->standardIcon(QStyle::SP_DialogCloseButton));
    logoutBtn->setStyleSheet(
        "QPushButton { background-color: #dc2626; color: white; border-radius: 4px; padding: 4px 10px; font-weight: bold; } "
        "QPushButton:hover { background-color: #b91c1c; }"
    );

    layout->addWidget(userStatusLabel);
    layout->addWidget(exportBtn);
    layout->addWidget(pwBtn);
    layout->addWidget(logoutBtn);

    menuBar()->setCornerWidget(cornerWidget, Qt::TopRightCorner);

    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::exportCurrentTableToCsv);
    connect(pwBtn, &QPushButton::clicked, this, &MainWindow::passwortAendernDialog);
    connect(logoutBtn, &QPushButton::clicked, this, &MainWindow::abmeldenUndWechseln);
}

void MainWindow::get_zugangsdaten(QString PersonalNr, QString Passwort)
{
    const AuthResult auth = m_dbManager.authenticateUser(PersonalNr, Passwort);
    if (!auth.success) {
        QMessageBox::warning(anmeldeseite, "Einloggen", auth.errorMessage);
        return;
    }

    currentPersonalNr = PersonalNr.trimmed();
    currentUserTyp = auth.userTyp;
    UiRedesign::transformAdminUI(ui, ui->stackedWidget->widget(0));

    if (userStatusLabel) {
        const QString displayName = auth.fullName.isEmpty() ? currentPersonalNr : auth.fullName;
        userStatusLabel->setText(QString("Angemeldet: %1 (%2)").arg(displayName, currentUserTyp));
    }

    if (auto *timer = findChild<QTimer*>("sessionTimeoutTimer"))
        timer->start();

    anmeldeseite->accept();
    anmeldeseite->close();
    show();

    auto setupReadOnlyTable = [this](QTableView *view, const QString &tableName) {
        view->setAlternatingRowColors(true);
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setTabKeyNavigation(true);
        view->setSortingEnabled(true);
        view->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        view->horizontalHeader()->setStretchLastSection(true);
        view->verticalHeader()->setVisible(false);

        auto *model = new QSqlRelationalTableModel(view, m_dbManager.database());
        model->setTable(tableName);
        model->select();
        while (model->canFetchMore())
            model->fetchMore();

        auto *proxyModel = new QSortFilterProxyModel(model);
        proxyModel->setSourceModel(model);
        view->setModel(proxyModel);
    };

    if (currentUserTyp == "admin") {
        setWindowTitle("Produktionslager — Administrator");
        ui->stackedWidget->setCurrentIndex(0);
        const QStringList tables = m_dbManager.fetchTableNames();
        for (const QString &tableName : tables) {
            list_tables.append(tableName);
            auto *item = new QTreeWidgetItem(ui->treeWidget);
            item->setText(0, tableName);
            item->setIcon(0, style()->standardIcon(QStyle::SP_FileDialogDetailedView));
        }
    } else if (currentUserTyp == "Lagermitarbeiter") {
        ui->stackedWidget->setCurrentIndex(1);
        setupLagermitarbeiterView();
    } else if (currentUserTyp == "Kaufleute") {
        UiRedesign::transformKaufleuteUI(ui, ui->stackedWidget->widget(2));
        setWindowTitle("Produktionslager — Kaufleute");
        ui->stackedWidget->setCurrentIndex(2);
        setupReadOnlyTable(ui->artikel_View, "artikel");
        setupReadOnlyTable(ui->transaktionen_View, "transaktionen");
        setupReadOnlyTable(ui->lieferanten_View, "lieferanten");
    }
}

void MainWindow::resetSessionState()
{
    if (auto *timer = findChild<QTimer*>("sessionTimeoutTimer"))
        timer->stop();

    list_tables.clear();
    Table_views.clear();
    open_tables.clear();
    models_list.clear();
    list_fieldname_add.clear();
    lagerArtikelModel = nullptr;

    ui->treeWidget->clear();
    ui->tabWidget->clear();
    ui->submit_5->setEnabled(false);
    ui->revert_5->setEnabled(false);

    qDeleteAll(ui->toolBox_5->findChildren<QLabel*>());
    qDeleteAll(ui->toolBox_5->findChildren<QLineEdit*>());
    qDeleteAll(ui->toolBox_5->findChildren<QCheckBox*>());
    qDeleteAll(ui->toolBox_5->findChildren<QPushButton*>());

    for (QLineEdit *le : findChildren<QLineEdit*>())
        le->clear();

    currentPersonalNr.clear();
    currentUserTyp.clear();
    if (userStatusLabel)
        userStatusLabel->clear();

    clicked_index = 0;
    models_list_count = -1;
    Ncurtab_click_drag = false;
    Ncurtab_click_Ndrag = true;
}

void MainWindow::abmeldenUndWechseln()
{
    const auto reply = QMessageBox::question(
        this,
        "Benutzer wechseln",
        "Möchten Sie sich abmelden und zur Anmeldung zurückkehren?\n(Nicht gespeicherte Tabellenänderungen gehen verloren.)",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::Yes
    );

    if (reply != QMessageBox::Yes)
        return;

    resetSessionState();
    hide();
    anmeldeseite->clearInputs();
    anmeldeseite->open();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    const auto resBtn = QMessageBox::question(
        this,
        "Programm beenden",
        tr("Möchten Sie das Programm wirklich komplett beenden?\n"),
        QMessageBox::No | QMessageBox::Yes,
        QMessageBox::No
    );

    if (resBtn != QMessageBox::Yes) {
        event->ignore();
        return;
    }

    resetSessionState();
    event->accept();
    qApp->quit();
}

void MainWindow::passwortAendernDialog()
{
    if (currentPersonalNr.isEmpty())
        return;

    QDialog dlg(this);
    dlg.setWindowTitle("Passwort ändern");
    QFormLayout form(&dlg);

    auto *altEdit  = new QLineEdit(&dlg);
    auto *neuEdit1 = new QLineEdit(&dlg);
    auto *neuEdit2 = new QLineEdit(&dlg);
    altEdit->setEchoMode(QLineEdit::Password);
    neuEdit1->setEchoMode(QLineEdit::Password);
    neuEdit2->setEchoMode(QLineEdit::Password);

    form.addRow("Aktuelles Passwort:", altEdit);
    form.addRow("Neues Passwort:", neuEdit1);
    form.addRow("Neues Passwort (Wdh.):", neuEdit2);

    QDialogButtonBox buttons(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form.addRow(&buttons);
    connect(&buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(&buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted)
        return;

    if (neuEdit1->text().isEmpty() || neuEdit1->text() != neuEdit2->text()) {
        QMessageBox::warning(this, "Fehler", "Die neuen Passwörter stimmen nicht überein oder sind leer.");
        return;
    }

    QString err;
    if (m_dbManager.changePassword(currentPersonalNr, altEdit->text(), neuEdit1->text(), err)) {
        QMessageBox::information(this, "Erfolg", "Ihr Passwort wurde erfolgreich geändert.");
    } else {
        QMessageBox::warning(this, "Fehler", err);
    }
}

void MainWindow::exportCurrentTableToCsv()
{
    QTableView *activeView = nullptr;
    const int pageIdx = ui->stackedWidget->currentIndex();

    if (pageIdx == 0) {
        const int tabIdx = ui->tabWidget->currentIndex();
        if (tabIdx >= 0 && tabIdx < Table_views.size())
            activeView = Table_views.at(tabIdx);
    } else if (pageIdx == 1) {
        activeView = ui->tableView_user2;
    } else if (pageIdx == 2) {
        const int subTab = ui->tabWidget_user3->currentIndex();
        if (subTab == 0) activeView = ui->artikel_View;
        else if (subTab == 1) activeView = ui->transaktionen_View;
        else if (subTab == 2) activeView = ui->lieferanten_View;
    }

    if (!activeView || !activeView->model()) {
        QMessageBox::information(this, "CSV-Export", "Bitte zuerst eine Tabelle öffnen.");
        return;
    }

    const QString fileName = QFileDialog::getSaveFileName(
        this, "Tabelle als CSV speichern", "export.csv", "CSV-Dateien (*.csv)");
    if (fileName.isEmpty())
        return;

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Fehler", "Datei konnte nicht geschrieben werden.");
        return;
    }

    file.write("\xEF\xBB\xBF");
    QTextStream out(&file);
    QAbstractItemModel *m = activeView->model();

    QStringList headers;
    for (int c = 0; c < m->columnCount(); ++c)
        headers << "\"" + m->headerData(c, Qt::Horizontal).toString().replace("\"", "\"\"") + "\"";
    out << headers.join(';') << "\n";

    for (int r = 0; r < m->rowCount(); ++r) {
        QStringList rowValues;
        for (int c = 0; c < m->columnCount(); ++c)
            rowValues << "\"" + m->data(m->index(r, c)).toString().replace("\"", "\"\"") + "\"";
        out << rowValues.join(';') << "\n";
    }

    QMessageBox::information(this, "CSV-Export", "Export erfolgreich gespeichert.");
}

void MainWindow::delay(int millisecondsWait)
{
    QEventLoop loop;
    QTimer::singleShot(millisecondsWait, &loop, &QEventLoop::quit);
    loop.exec();
}

bool MainWindow::executeProcedure(const QString &sqlCall,
                                  const QList<QLineEdit*> &inputs,
                                  QLabel *resultLabel,
                                  QLabel *iconLabel,
                                  QWidget *groupBox)
{
    QVariantList params;
    for (QLineEdit *edit : inputs) {
        if (edit->text().trimmed().isEmpty()) {
            resultLabel->setText("Bitte alle Felder ausfüllen.");
            iconLabel->setPixmap(style()->standardPixmap(QStyle::SP_DialogCancelButton));
            if (groupBox) groupBox->setStyleSheet("QGroupBox { border: 1px solid #dc2626; }");
            return false;
        }
        QString val = edit->text().trimmed();
        val.replace(',', '.');
        params.append(val);
    }

    QString procError;
    if (m_dbManager.callProcedure(sqlCall, params, procError)) {
        resultLabel->setText("Buchung erfolgreich ausgeführt");
        iconLabel->setPixmap(style()->standardPixmap(QStyle::SP_DialogApplyButton));
        if (groupBox) groupBox->setStyleSheet("");

        for (QLineEdit *edit : inputs)
            edit->clear();

        resultLabel->setStyleSheet("background-color: #dcfce7; color: #166534; padding: 4px; border-radius: 4px;");
        QTimer::singleShot(1800, resultLabel, [resultLabel, iconLabel]() {
            resultLabel->setStyleSheet("");
            resultLabel->clear();
            iconLabel->clear();
        });
        return true;
    } else {
        iconLabel->setPixmap(style()->standardPixmap(QStyle::SP_DialogCancelButton));
        if (groupBox) groupBox->setStyleSheet("QGroupBox { border: 1px solid #dc2626; }");
        resultLabel->setText("Fehler:\n" + procError);
        return false;
    }
}

void MainWindow::on_Normteilbestellen_pb_released()
{
    executeProcedure(
        "CALL NTbestellen(?, ?, ?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit, ui->ArtikelNrN_user3_lineeedit,
          ui->anzahl_user3_lineeedit, ui->betrag_user3_lineeedit,
          ui->SpeditionsNr_user3_lineeedit, ui->LieferantNrGroupbox_user3_lineeedit },
        ui->result_label_user3_nrbestellen,
        ui->icon_label_user_3_normteilbestellen,
        ui->eingabeparameter
    );
}

void MainWindow::on_rohstoff_bestellen_pb_4_released()
{
    executeProcedure(
        "CALL RSbestellen(?, ?, ?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit_4, ui->ArtikelNrN_user3_lineeedit_4,
          ui->anzahl_user3_lineeedit_4, ui->betrag_user3_lineeedit_4,
          ui->SpeditionsNr_user3_lineeedit_4, ui->LieferantNrGroupbox_user3_lineeedit_4 },
        ui->result_label_user3_nrbestellen_4,
        ui->icon_label_user_3_normteilbestellen_4,
        ui->eingabeparameter_4
    );
}

void MainWindow::on_baugroupenverkauf_pb_2_released()
{
    executeProcedure(
        "CALL Baugruppeverkaufen(?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit_2, ui->ArtikelNrN_user3_lineeedit_2,
          ui->anzahl_user3_lineeedit_2, ui->SpeditionsNr_user3_lineeedit_2 },
        ui->result_label_user3_bgverkauf_2,
        ui->icon_label_user_3_bgverkauf_2,
        ui->eingabeparameter_2
    );
}

void MainWindow::on_einkaufsartikel_lbestellen_pb_3_released()
{
    executeProcedure(
        "CALL ekArtErst(?, ?, ?, ?, ?);",
        { ui->nr_user3_lineeedit_3, ui->bz_user3_lineeedit_3,
          ui->masse_user3_lineeedit_3, ui->preis_user3_lineeedit_3,
          ui->regal_user3_lineeedit_3 },
        ui->result_label_user3_nrbestellen_3,
        ui->icon_label_user_3_normteilbestellen_3,
        ui->eingabeparameter_3
    );
}

void MainWindow::on_Verkaufpaenderen_pb_5_released()
{
    executeProcedure(
        "CALL verkPrAendern(?, ?);",
        { ui->nr_user3_lineeedit_5, ui->preis_user3_lineeedit_5 },
        ui->result_label_user3_changeprise_5,
        ui->icon_label_user_3_changeprise_5,
        ui->eingabeparameter_5
    );
}

void MainWindow::on_NEinkTE_pb_6_released()
{
    executeProcedure(
        "CALL teilErst(?, ?, ?);",
        { ui->nr_user3_lineeedit_6, ui->bz_user3_lineeedit_6, ui->regalnr_user3_lineeedit_6 },
        ui->result_label_user3__NETeilbestellen_6,
        ui->icon_label_user_3_NETeilbestellen_6,
        ui->eingabeparameter_6
    );
}

void MainWindow::on_treeWidget_itemDoubleClicked(QTreeWidgetItem *item, int column)
{
    const QString tableName = item->text(column);
    if (!open_tables.contains(tableName)) {
        open_tables.append(tableName);
        auto *model = neu_tab_erstellen(item, column);
        toolbox_widgets_erstellen(model);
    } else {
        ui->tabWidget->setCurrentIndex(open_tables.indexOf(tableName));
    }
    ui->toolBox_5->setCurrentIndex(0);
}

QSqlRelationalTableModel* MainWindow::neu_tab_erstellen(QTreeWidgetItem *item, int column)
{
    const QString tableName = item->text(column);
    auto *widget = new QWidget(ui->tabWidget->tabBar());
    const int index = ui->tabWidget->addTab(widget, style()->standardIcon(QStyle::SP_FileDialogDetailedView), tableName);
    widget->setObjectName(tableName);

    auto *layout = new QHBoxLayout(widget);
    widget->setLayout(layout);

    auto *tableView = new QTableView(widget);
    tableView->setAlternatingRowColors(true);
    tableView->setEditTriggers(QAbstractItemView::DoubleClicked);
    tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView->setSelectionMode(QAbstractItemView::SingleSelection);
    tableView->setTabKeyNavigation(true);
    tableView->setAutoScroll(false);
    tableView->setSortingEnabled(true);
    tableView->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    tableView->horizontalHeader()->setStretchLastSection(true);
    tableView->verticalHeader()->setVisible(false);
    tableView->setObjectName(tableName);

    auto *model = new QSqlRelationalTableModel(widget, m_dbManager.database());
    models_list.append(model);
    Table_views.append(tableView);

    auto *proxyModel = new QSortFilterProxyModel(tableView);
    proxyModel->setSourceModel(model);
    tableView->setModel(proxyModel);

    layout->addWidget(tableView);
    ui->tabWidget->setCurrentIndex(index);
    ui->tabWidget->setStyleSheet("QTabBar::tab {min-width: 150px;max-width: 400px;}");

    model->setObjectName(tableName);
    connect(model, &QSqlRelationalTableModel::dataChanged, this, &MainWindow::table_data_changed);
    model->setTable(tableName);
    model->setEditStrategy(QSqlRelationalTableModel::OnManualSubmit);
    model->select();
    while (model->canFetchMore())
        model->fetchMore();

    return model;
}

void MainWindow::toolbox_widgets_erstellen(QSqlRelationalTableModel *model)
{
    if (!model)
        return;

    list_fieldname_add.clear();
    qDeleteAll(ui->toolBox_5->findChildren<QLabel*>());
    qDeleteAll(ui->toolBox_5->findChildren<QLineEdit*>());
    qDeleteAll(ui->toolBox_5->findChildren<QCheckBox*>());
    qDeleteAll(ui->toolBox_5->findChildren<QPushButton*>());

    ui->toolBox_5->widget(0)->layout()->setAlignment(Qt::AlignTop);
    ui->toolBox_5->widget(1)->layout()->setAlignment(Qt::AlignTop);
    ui->toolBox_5->widget(2)->layout()->setAlignment(Qt::AlignTop);

    const int tabIndex = ui->tabWidget->currentIndex();
    const int fieldCount = model->record().count();

    for (int i = 0; i < fieldCount; ++i) {
        auto *checkbox = new QCheckBox();
        checkbox->setText(model->record().fieldName(i));

        bool isVisible = true;
        if (tabIndex >= 0 && tabIndex < Table_views.size())
            isVisible = !Table_views.at(tabIndex)->isColumnHidden(i);

        checkbox->setChecked(isVisible);
        ui->toolBox_5->widget(0)->layout()->addWidget(checkbox);
        connect(checkbox, &QCheckBox::toggled, this, &MainWindow::columnBox_stateChanged);
    }

    for (int i = 0; i < fieldCount; ++i) {
        auto *searchEdit = new QLineEdit(ui->toolBox_5->widget(1));
        searchEdit->setPlaceholderText("Suchwert eingeben...");
        searchEdit->setObjectName(model->record().fieldName(i) + QString("search"));
        connect(searchEdit, &QLineEdit::returnPressed, this, &MainWindow::search_filter_changed);
        ui->toolBox_5->widget(1)->layout()->addWidget(new QLabel(model->record().fieldName(i)));
        ui->toolBox_5->widget(1)->layout()->addWidget(searchEdit);
    }
    auto *searchBtn = new QPushButton("Suchen", ui->toolBox_5->widget(1));
    ui->toolBox_5->widget(1)->layout()->addWidget(searchBtn);
    connect(searchBtn, &QPushButton::released, this, &MainWindow::search_filter_changed);

    for (int i = 0; i < fieldCount; ++i) {
        auto *addEdit = new QLineEdit();
        addEdit->setObjectName(model->record().fieldName(i) + QString("addrow"));
        ui->toolBox_5->widget(2)->layout()->addWidget(new QLabel(model->record().fieldName(i)));
        ui->toolBox_5->widget(2)->layout()->addWidget(addEdit);
        list_fieldname_add.append(addEdit);
    }
    auto *addBtn = new QPushButton("Hinzufügen");
    connect(addBtn, &QPushButton::released, this, &MainWindow::add_edit_released);
    addBtn->setIcon(style()->standardIcon(QStyle::SP_DialogApplyButton));
    ui->toolBox_5->widget(2)->layout()->addWidget(addBtn);
}

void MainWindow::submit_clicked()
{
    const int index = ui->tabWidget->currentIndex();
    if (index < 0 || index >= models_list.size())
        return;

    if (models_list.at(index)->submitAll()) {
        ui->revert_5->setEnabled(false);
        ui->submit_5->setEnabled(false);
        models_list.at(index)->select();
        while (models_list.at(index)->canFetchMore())
            models_list.at(index)->fetchMore();
    } else {
        QMessageBox::warning(this, "Speichern fehlgeschlagen",
            "Änderungen konnten nicht gespeichert werden:\n" + models_list.at(index)->lastError().text());
    }
}

void MainWindow::revert_clicked()
{
    const int index = ui->tabWidget->currentIndex();
    if (index < 0 || index >= models_list.size())
        return;

    models_list.at(index)->revertAll();
    ui->revert_5->setEnabled(false);
    ui->submit_5->setEnabled(false);

    for (int r = 0; r < models_list.at(index)->rowCount(); ++r) {
        Table_views.at(index)->showRow(r);
    }
    models_list.at(index)->select();
    while (models_list.at(index)->canFetchMore())
        models_list.at(index)->fetchMore();
}

void MainWindow::tabWidget_tabBarClicked(int index)
{
    if (index != -1 && ui->tabWidget->currentIndex() != index && index < models_list.size()) {
        toolbox_widgets_erstellen(models_list.at(index));
        models_list.at(index)->select();
        while (models_list.at(index)->canFetchMore())
            models_list.at(index)->fetchMore();
        Ncurtab_click_drag = true;
        Ncurtab_click_Ndrag = true;
    } else {
        Ncurtab_click_drag = false;
    }
    clicked_index = index;
    models_list_count = models_list.count();
}

void MainWindow::columnBox_stateChanged()
{
    auto *buttonSender = qobject_cast<QCheckBox*>(sender());
    if (!buttonSender)
        return;

    const int index = ui->tabWidget->currentIndex();
    if (index < 0 || index >= models_list.size() || index >= Table_views.size())
        return;

    const int fieldIndex = models_list.at(index)->fieldIndex(buttonSender->text());
    Table_views.at(index)->setColumnHidden(fieldIndex, !buttonSender->isChecked());
}

void MainWindow::search_filter_changed()
{
    const int tabIndex = ui->tabWidget->currentIndex();
    if (tabIndex < 0 || tabIndex >= models_list.size())
        return;

    QSqlRelationalTableModel *model = models_list.at(tabIndex);
    const QSqlRecord record = model->record();

    QStringList conditions;
    bool hasInvalidInput = false;

    for (int i = 0; i < record.count(); ++i) {
        const QSqlField field = record.field(i);
        const QString fieldName = field.name();
        auto *searchEdit = ui->toolBox_5->findChild<QLineEdit*>(fieldName + "search");

        if (!searchEdit)
            continue;

        QString searchText = searchEdit->text().trimmed();
        if (searchText.isEmpty()) {
            searchEdit->setStyleSheet("");
            searchEdit->setToolTip("");
            continue;
        }

        const int typeId = field.metaType().id();
        bool isValid = true;
        QString errorHint;
        QString sqlCondition;

        if (typeId == QMetaType::Int || typeId == QMetaType::UInt ||
            typeId == QMetaType::LongLong || typeId == QMetaType::ULongLong) {
            const int num = searchText.toInt(&isValid);
            if (!isValid)
                errorHint = "Ungültige Eingabe: Bitte eine genaue ganze Zahl eingeben.";
            else
                sqlCondition = QString("`%1` = %2").arg(fieldName).arg(num);
        } else if (typeId == QMetaType::Double || typeId == QMetaType::Float) {
            searchText.replace(',', '.');
            const double val = searchText.toDouble(&isValid);
            if (!isValid)
                errorHint = "Ungültige Eingabe: Bitte eine gültige Zahl eingeben (z. B. 19.99).";
            else
                sqlCondition = QString("`%1` = %2").arg(fieldName).arg(val);
        } else if (typeId == QMetaType::QDate || typeId == QMetaType::QDateTime) {
            for (QChar ch : searchText) {
                if (!ch.isDigit() && ch != '-' && ch != '.' && ch != ':' && ch != ' ') {
                    isValid = false;
                    errorHint = "Ungültiges Datum: Bitte Format JJJJ-MM-TT verwenden.";
                    break;
                }
            }
            if (isValid) {
                searchText.replace("'", "''");
                sqlCondition = QString("CAST(`%1` AS CHAR) LIKE '%%2%'").arg(fieldName, searchText);
            }
        } else {
            searchText.replace("\\", "\\\\").replace("'", "''");
            sqlCondition = QString("`%1` LIKE '%%2%'").arg(fieldName, searchText);
        }

        if (!isValid) {
            searchEdit->setStyleSheet("QLineEdit { border: 1.5px solid #dc2626; background-color: #fef2f2; }");
            searchEdit->setToolTip(errorHint);
            hasInvalidInput = true;
        } else {
            searchEdit->setStyleSheet("");
            searchEdit->setToolTip("");
            conditions.append(sqlCondition);
        }
    }

    if (hasInvalidInput)
        return;

    const QString whereClause = conditions.join(" AND ");
    model->setFilter(whereClause);
    model->select();
    while (model->canFetchMore())
        model->fetchMore();

    if (!whereClause.isEmpty() && model->rowCount() == 0) {
        QMessageBox::information(this, "Keine Treffer",
            "Es wurden keine Datensätze zu Ihrer Suche gefunden.");
    }
}

void MainWindow::add_edit_released()
{
    const int index = ui->tabWidget->currentIndex();
    if (index < 0 || index >= models_list.size())
        return;

    QSqlRelationalTableModel *model = models_list.at(index);
    QSqlRecord record = model->record();
    const int fieldCount = record.count();

    if (list_fieldname_add.size() < fieldCount) {
        QMessageBox::warning(this, "Fehler", "Eingabefelder passen nicht zur aktuellen Tabelle.");
        return;
    }

    for (int i = 0; i < fieldCount; ++i) {
        const QSqlField field = record.field(i);
        const QString fieldName = field.name();
        QString val = list_fieldname_add.at(i)->text().trimmed();

        if (val.isEmpty()) {
            if (field.isAutoValue() ||
                ((fieldName.endsWith("_id", Qt::CaseInsensitive) || fieldName.endsWith("Nr", Qt::CaseInsensitive)) && i == 0)) {
                continue;
            }

            if (field.requiredStatus() == QSqlField::Required) {
                QMessageBox::warning(this, "Fehlende Eingabe",
                    QString("Das Pflichtfeld '%1' darf nicht leer sein.").arg(fieldName));
                list_fieldname_add.at(i)->setFocus();
                return;
            }
            continue;
        }

        const int typeId = field.metaType().id();
        if (typeId == QMetaType::Int || typeId == QMetaType::UInt ||
            typeId == QMetaType::LongLong || typeId == QMetaType::ULongLong) {
            bool ok = false;
            const int num = val.toInt(&ok);
            if (!ok) {
                QMessageBox::warning(this, "Falsches Format",
                    QString("Im Feld '%1' ist nur eine ganze Zahl erlaubt (Eingabe: '%2').").arg(fieldName, val));
                list_fieldname_add.at(i)->setFocus();
                return;
            }
            record.setValue(i, num);
        } else if (typeId == QMetaType::Double || typeId == QMetaType::Float) {
            val.replace(',', '.');
            bool ok = false;
            const double d = val.toDouble(&ok);
            if (!ok) {
                QMessageBox::warning(this, "Falsches Format",
                    QString("Im Feld '%1' ist nur eine Dezimalzahl erlaubt (z. B. 19.99).").arg(fieldName));
                list_fieldname_add.at(i)->setFocus();
                return;
            }
            record.setValue(i, d);
        } else {
            record.setValue(i, val);
        }
    }

    if (model->insertRecord(-1, record) && model->submitAll()) {
        for (int i = 0; i < fieldCount; ++i)
            list_fieldname_add.at(i)->clear();
    } else {
        const QString err = model->lastError().text();
        model->revertAll();
        QMessageBox::warning(this, "Speichern abgebrochen",
            "Die Datenbank hat die Daten abgelehnt (z. B. doppelte ID oder ungültige Fremdschlüssel-ID):\n\n" + err);
    }

    model->select();
    while (model->canFetchMore())
        model->fetchMore();
}

void MainWindow::table_data_changed()
{
    ui->revert_5->setEnabled(true);
    ui->submit_5->setEnabled(true);
}

void MainWindow::on_tabWidget_tabCloseRequested(int index)
{
    if (index < 0 || index >= models_list.size())
        return;

    ui->tabWidget->removeTab(index);
    open_tables.removeAt(index);
    models_list.removeAt(index);
    Table_views.removeAt(index);
    list_fieldname_add.clear();

    const int newIndex = ui->tabWidget->currentIndex();
    if (newIndex >= 0 && newIndex < models_list.size()) {
        toolbox_widgets_erstellen(models_list.at(newIndex));
        ui->toolBox_5->setCurrentIndex(0);
    } else {
        qDeleteAll(ui->toolBox_5->findChildren<QLabel*>());
        qDeleteAll(ui->toolBox_5->findChildren<QLineEdit*>());
        qDeleteAll(ui->toolBox_5->findChildren<QCheckBox*>());
        qDeleteAll(ui->toolBox_5->findChildren<QPushButton*>());
    }
}

void MainWindow::keyReleaseEvent(QKeyEvent *event)
{
    const int tabIndex = ui->tabWidget->currentIndex();
    if (tabIndex < 0 || tabIndex >= Table_views.size() || tabIndex >= models_list.size())
        return;

    QTableView *view = Table_views.at(tabIndex);
    if (event->key() == Qt::Key_Delete && view->selectionModel()->hasSelection()) {
        QModelIndex selectedIdx = view->selectionModel()->selectedIndexes().at(0);
        if (auto *proxy = qobject_cast<QSortFilterProxyModel*>(view->model()))
            selectedIdx = proxy->mapToSource(selectedIdx);

        const int row = selectedIdx.row();
        const auto reply = QMessageBox::question(
            this, "Bestätigen", QString("Zeile %1 löschen?").arg(row + 1),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::Yes) {
            if (models_list.at(tabIndex)->removeRow(row)) {
                view->hideRow(view->selectionModel()->selectedIndexes().at(0).row());
                ui->revert_5->setEnabled(true);
                ui->submit_5->setEnabled(true);
            }
        }
    }
}

void MainWindow::refreshLagermitarbeiterTable()
{
    if (!lagerArtikelModel)
        return;

    lagerArtikelModel->select();
    while (lagerArtikelModel->canFetchMore())
        lagerArtikelModel->fetchMore();

    ui->tableView_user2->resizeColumnsToContents();

    const int total = lagerArtikelModel->rowCount();
    int lowStock = 0;
    const int bestandCol = lagerArtikelModel->fieldIndex("Bestand");
    const int minCol     = lagerArtikelModel->fieldIndex("Mindestbestand");

    if (bestandCol >= 0 && minCol >= 0) {
        for (int r = 0; r < total; ++r) {
            if (lagerArtikelModel->record(r).value(bestandCol).toInt() <
                lagerArtikelModel->record(r).value(minCol).toInt()) {
                ++lowStock;
            }
        }
    }

    if (auto *lbl = ui->stackedWidget->widget(1)->findChild<QLabel*>("lagerInfoLabel"))
        lbl->setText(QString("Artikel: %1  |  Knapper Bestand: %2").arg(total).arg(lowStock));
}

void MainWindow::setupLagermitarbeiterView()
{
    setWindowTitle("Produktionslager — Lagermitarbeiter");

    QWidget *lagerPage = ui->stackedWidget->widget(1);
    QLayout *pageLayout = lagerPage->layout();

    if (auto *innerTabs = lagerPage->findChild<QTabWidget*>())
        innerTabs->setTabText(0, "Artikeltabelle");

    ui->persnr_2->setText(currentPersonalNr);
    ui->persnr_5->setText(currentPersonalNr);
    ui->Personal_nr->setText(currentPersonalNr);

    ui->tableView_user2->setAlternatingRowColors(true);
    ui->tableView_user2->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableView_user2->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView_user2->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView_user2->setSortingEnabled(true);
    ui->tableView_user2->verticalHeader()->setVisible(false);

    lagerArtikelModel = new QSqlRelationalTableModel(ui->tableView_user2, m_dbManager.database());
    lagerArtikelModel->setTable("artikel");

    if (!lagerPage->findChild<QLineEdit*>("lagerSearchEdit") && pageLayout) {
        auto *topBar = new QHBoxLayout();

        auto *colBox = new QComboBox(lagerPage);
        colBox->setObjectName("lagerColBox");
        colBox->addItem("Alle Spalten", -1);

        const int idxArtikelNr   = lagerArtikelModel->fieldIndex("artikel_id");
        const int idxBezeichnung = lagerArtikelModel->fieldIndex("Bezeichnung");
        const int idxBestand     = lagerArtikelModel->fieldIndex("Bestand");
        const int idxRegalNr     = lagerArtikelModel->fieldIndex("regal_nr");
        const int idxLieferantNr = lagerArtikelModel->fieldIndex("lieferant_id");
        const int idxKategorie   = lagerArtikelModel->fieldIndex("Kategorie");

        if (idxArtikelNr >= 0)   colBox->addItem("ArtikelNr (exakt)", idxArtikelNr);
        if (idxBezeichnung >= 0) colBox->addItem("Bezeichnung", idxBezeichnung);
        if (idxBestand >= 0)     colBox->addItem("Bestand", idxBestand);
        if (idxRegalNr >= 0)     colBox->addItem("RegalNr", idxRegalNr);
        if (idxLieferantNr >= 0) colBox->addItem("LieferantNr", idxLieferantNr);
        if (idxKategorie >= 0)   colBox->addItem("Kategorie", idxKategorie);

        auto *searchEdit = new QLineEdit(lagerPage);
        searchEdit->setObjectName("lagerSearchEdit");
        searchEdit->setPlaceholderText("Suchbegriff eingeben...");
        searchEdit->setClearButtonEnabled(true);

        auto *refreshBtn = new QPushButton("Aktualisieren", lagerPage);
        refreshBtn->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));

        auto *infoLabel = new QLabel(lagerPage);
        infoLabel->setObjectName("lagerInfoLabel");
        infoLabel->setStyleSheet("font-weight: bold; color: #334155; padding: 0 8px;");

        topBar->addWidget(colBox);
        topBar->addWidget(searchEdit, 1);
        topBar->addWidget(infoLabel);
        topBar->addWidget(refreshBtn);

        if (auto *boxLayout = qobject_cast<QBoxLayout*>(pageLayout))
            boxLayout->insertLayout(0, topBar);

        connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshLagermitarbeiterTable);
    }

    auto *proxyModel = new QSortFilterProxyModel(lagerArtikelModel);
    proxyModel->setSourceModel(lagerArtikelModel);
    proxyModel->setFilterCaseSensitivity(Qt::CaseInsensitive);
    proxyModel->setFilterKeyColumn(-1);

    ui->tableView_user2->setModel(proxyModel);
    refreshLagermitarbeiterTable();

    const int artikelNrCol = lagerArtikelModel->fieldIndex("artikel_id");
    auto applyFilter = [lagerPage, proxyModel, artikelNrCol]() {
        auto *edit = lagerPage->findChild<QLineEdit*>("lagerSearchEdit");
        auto *box  = lagerPage->findChild<QComboBox*>("lagerColBox");
        if (!edit || !box) return;

        const int col = box->currentData().toInt();
        const QString text = edit->text().trimmed();
        proxyModel->setFilterKeyColumn(col);

        if (col == artikelNrCol && artikelNrCol >= 0 && !text.isEmpty())
            proxyModel->setFilterRegularExpression(QRegularExpression("^" + QRegularExpression::escape(text) + "$"));
        else
            proxyModel->setFilterFixedString(text);
    };

    if (auto *searchEdit = lagerPage->findChild<QLineEdit*>("lagerSearchEdit")) {
        disconnect(searchEdit, &QLineEdit::textChanged, nullptr, nullptr);
        connect(searchEdit, &QLineEdit::textChanged, proxyModel, applyFilter);
    }
    if (auto *colBox = lagerPage->findChild<QComboBox*>("lagerColBox")) {
        disconnect(colBox, &QComboBox::currentIndexChanged, nullptr, nullptr);
        connect(colBox, &QComboBox::currentIndexChanged, proxyModel, applyFilter);
    }

    disconnect(ui->tableView_user2, &QTableView::clicked, nullptr, nullptr);
    connect(ui->tableView_user2, &QTableView::clicked, this, [this, proxyModel](const QModelIndex &proxyIdx) {
        const QModelIndex sourceIdx = proxyModel->mapToSource(proxyIdx);
        const QString artNr = lagerArtikelModel->record(sourceIdx.row()).value("artikel_id").toString();

        ui->teilnr_2->setText(artNr);
        ui->artikel_nr->setText(artNr);
        ui->anzahl_2->setFocus();
    });
    UiRedesign::transformLagermitarbeiterUI(ui, ui->stackedWidget->widget(1));
}

void MainWindow::on_teilabbuchen_pushb_released()
{
    if (executeProcedure("CALL teilabbuchen(?, ?, ?, ?);",
                         { ui->teilnr_2, ui->anzahl_2, ui->bgnr_2, ui->persnr_2 },
                         ui->result_label_2, ui->icon_label_2)) {
        ui->persnr_2->setText(currentPersonalNr);
        refreshLagermitarbeiterTable();
    }
}

void MainWindow::on_rohstoffabbuchen_pb_5_released()
{
    if (executeProcedure("CALL rohstoffabbuchen(?, ?, ?, ?);",
                         { ui->RohstoffNr_5, ui->anzahl_5, ui->TeilNr_5, ui->persnr_5 },
                         ui->result_label_5, ui->icon_label_5)) {
        ui->persnr_5->setText(currentPersonalNr);
        refreshLagermitarbeiterTable();
    }
}

void MainWindow::on_zubuchen_pb_released()
{
    if (executeProcedure("CALL zubuchen(?, ?, ?);",
                         { ui->artikel_nr, ui->anzahl, ui->Personal_nr },
                         ui->result_label, ui->icon_label)) {
        ui->Personal_nr->setText(currentPersonalNr);
        refreshLagermitarbeiterTable();
    }
}
