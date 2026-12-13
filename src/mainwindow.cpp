#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "redesign.h"
#include "theme.h"
#include "uihelpers.h"
#include "tablemodels.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QProcess>
#include <QPushButton>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QTextStream>
#include <QShortcut>
#include <QSettings>
#include <QStatusBar>
#include <QStringListModel>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QUrl>
#include <functional>

namespace {

// true if any row (modified or deleted) of the model has pending changes
bool modelDirty(const QSqlTableModel *m)
{
    if (!m)
        return false;
    for (int r = 0; r < m->rowCount(); ++r) {
        if (m->isDirty(m->index(r, 0)))
            return true;
    }
    return false;
}

class ActivityWatcher : public QObject
{
public:
    ActivityWatcher(QTimer *timer, QTimer *warnTimer, std::function<void()> onActivity, QObject *parent = nullptr)
        : QObject(parent), m_timer(timer), m_warn(warnTimer), m_onActivity(std::move(onActivity)) {}

protected:
    bool eventFilter(QObject *obj, QEvent *event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseMove:
        case QEvent::KeyPress:
        case QEvent::Wheel:
            if (m_timer && m_timer->isActive()) {
                m_timer->start();
                if (m_warn)
                    m_warn->start();
                if (m_onActivity)
                    m_onActivity();
            }
            break;
        default:
            break;
        }
        return QObject::eventFilter(obj, event);
    }

private:
    QTimer *m_timer = nullptr;
    QTimer *m_warn = nullptr;
    std::function<void()> m_onActivity;
};

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    UiRedesign::applyGlobalTheme(this);
    setMinimumSize(980, 640);
    resize(1320, 820);
    setWindowIcon(style()->standardIcon(QStyle::SP_ComputerIcon));

    const QString configPath = QCoreApplication::applicationDirPath() + "/config.ini";
    int timeoutMinutes = 15;
    QString dbError;

    const bool dbConnected = m_dbManager.connectFromConfig(configPath, timeoutMinutes, dbError);

    const int timeoutMs = timeoutMinutes * 60 * 1000;
    const int warnLeadMs = qMin(60 * 1000, timeoutMs / 2);

    auto *sessionTimer = new QTimer(this);
    sessionTimer->setObjectName("sessionTimeoutTimer");
    sessionTimer->setInterval(timeoutMs);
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

    auto *warnTimer = new QTimer(this);
    warnTimer->setObjectName("sessionWarnTimer");
    warnTimer->setInterval(timeoutMs - warnLeadMs);
    warnTimer->setSingleShot(true);
    connect(warnTimer, &QTimer::timeout, this, [this, warnLeadMs]() {
        if (currentPersonalNr.isEmpty())
            return;
        bool dirty = false;
        for (auto *m : models_list)
            dirty = dirty || (m && modelDirty(m));
        sessionWarningShown = true;
        statusBar()->showMessage(
            QString("Aus Sicherheitsgründen werden Sie in %1 Sekunden abgemeldet. Klicken Sie oder drücken Sie eine Taste, um angemeldet zu bleiben.%2")
                .arg(warnLeadMs / 1000)
                .arg(dirty ? " Nicht gespeicherte Änderungen gehen verloren!" : ""));
    });

    qApp->installEventFilter(new ActivityWatcher(sessionTimer, warnTimer, [this]() {
        if (sessionWarningShown) {
            sessionWarningShown = false;
            statusBar()->clearMessage();
        }
    }, this));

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
    dashboardStartupTimer = new QTimer(this);
    dashboardStartupTimer->setInterval(250);
    connect(dashboardStartupTimer, &QTimer::timeout,
            this, &MainWindow::checkInventoryDashboardStartup);
    prepareUi();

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
    stopInventoryDashboard();
    m_dbManager.disconnect();
    delete ui;
}

void MainWindow::setupTopUserBar()
{
    auto *cornerWidget = new QWidget(this);
    auto *layout = new QHBoxLayout(cornerWidget);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    userStatusLabel = new QLabel(cornerWidget);
    userStatusLabel->setObjectName("userLabel");

    auto *exportBtn = new QPushButton("CSV-Export", cornerWidget);
    exportBtn->setToolTip("Die aktuell angezeigte Tabelle als CSV-Datei speichern");

    auto *pwBtn = new QPushButton("Passwort ändern", cornerWidget);

    themeBtn = new QPushButton(Theme::isDark() ? "Helles Design" : "Dunkles Design", cornerWidget);
    themeBtn->setToolTip("Zwischen hellem und dunklem Design wechseln");

    dashboardBtn = new QPushButton("Lager-Dashboard", cornerWidget);
    dashboardBtn->setToolTip("Lager-Dashboard im Browser öffnen");
    dashboardBtn->setVisible(false);

    auto *logoutBtn = new QPushButton("Abmelden", cornerWidget);
    logoutBtn->setObjectName("dangerBtn");
    logoutBtn->setToolTip("Abmelden und zur Anmeldung zurückkehren");

    layout->addWidget(userStatusLabel);
    layout->addWidget(exportBtn);
    layout->addWidget(pwBtn);
    layout->addWidget(themeBtn);
    layout->addWidget(dashboardBtn);
    layout->addWidget(logoutBtn);

    menuBar()->setCornerWidget(cornerWidget, Qt::TopRightCorner);

    connect(exportBtn, &QPushButton::clicked, this, &MainWindow::exportCurrentTableToCsv);
    connect(pwBtn, &QPushButton::clicked, this, &MainWindow::passwortAendernDialog);
    connect(themeBtn, &QPushButton::clicked, this, &MainWindow::toggleTheme);
    connect(dashboardBtn, &QPushButton::clicked, this, &MainWindow::openInventoryDashboard);
    connect(logoutBtn, &QPushButton::clicked, this, &MainWindow::abmeldenUndWechseln);
}

void MainWindow::get_zugangsdaten(QString PersonalNr, QString Passwort)
{
    const AuthResult auth = m_dbManager.authenticateUser(PersonalNr, Passwort);
    if (!auth.success) {
        anmeldeseite->showError(auth.errorMessage);
        return;
    }

    currentPersonalNr = PersonalNr.trimmed();
    currentUserTyp = auth.userTyp;
    if (dashboardBtn) {
        dashboardBtn->setVisible(
            currentUserTyp == "admin" || currentUserTyp == "Kaufleute");
    }
    anmeldeseite->rememberLogin(currentPersonalNr);
    fillPersonalNr();
    if (currentUserTyp != "admin")
        loadIdCompleters();

    if (userStatusLabel) {
        const QString displayName = auth.fullName.isEmpty() ? currentPersonalNr : auth.fullName;
        userStatusLabel->setText(QString("Angemeldet: %1 (%2)").arg(displayName, currentUserTyp));
    }

    if (auto *timer = findChild<QTimer*>("sessionTimeoutTimer"))
        timer->start();
    if (auto *warn = findChild<QTimer*>("sessionWarnTimer"))
        warn->start();
    sessionWarningShown = false;

    anmeldeseite->accept();
    anmeldeseite->close();
    show();
    statusBar()->showMessage("Angemeldet als " + (auth.fullName.isEmpty() ? currentPersonalNr : auth.fullName), 5000);

    auto setupReadOnlyTable = [this](QTableView *view, const QString &tableName, bool typeAndDate) {
        view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        view->setSelectionBehavior(QAbstractItemView::SelectRows);
        view->setSelectionMode(QAbstractItemView::SingleSelection);
        view->setTabKeyNavigation(true);
        view->setSortingEnabled(true);
        view->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
        UiHelpers::polishTable(view);

        auto *model = new QSqlRelationalTableModel(view, m_dbManager.database());
        model->setTable(tableName);
        model->select();
        while (model->canFetchMore())
            model->fetchMore();
        kaufModels.append(model);

        auto *proxyModel = new TableModels::SmartProxyModel(model);
        if (typeAndDate) {
            proxyModel->setTypeColumn("typ");
            proxyModel->setDateColumn("datum");
        }
        proxyModel->setSourceModel(model);
        proxyModel->setHighlightLowStock(tableName == "artikel");
        view->setModel(proxyModel);
        view->resizeColumnsToContents();
        UiHelpers::restoreHeaderState(view, "kauf_" + tableName);
        view->horizontalHeader()->setStretchLastSection(true);

        // search / filter strip above the table
        if (QWidget *tabPage = view->parentWidget()) {
            if (!tabPage->property("filterLayout").toBool()) {
                UiRedesign::clearLayout(tabPage);
                auto *v = new QVBoxLayout(tabPage);
                v->setContentsMargins(12, 12, 12, 12);
                v->setSpacing(10);
                v->addWidget(view, 1);
                tabPage->setProperty("filterLayout", true);
            }
            if (QFrame *old = tabPage->findChild<QFrame*>("kpiCard", Qt::FindDirectChildrenOnly)) {
                tabPage->layout()->removeWidget(old);
                old->hide();
                old->deleteLater();
            }
            QFrame *bar = TableModels::buildFilterBar(proxyModel, typeAndDate);
            bar->setObjectName("tableFilterBar");
            bar->setParent(tabPage);
            static_cast<QVBoxLayout*>(tabPage->layout())->insertWidget(0, bar);
        }
    };

    if (currentUserTyp == "admin") {
        UiRedesign::transformAdminUI(ui, ui->stackedWidget->widget(0));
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
        setupReadOnlyTable(ui->artikel_View, "artikel", false);
        setupReadOnlyTable(ui->transaktionen_View, "transaktionen", true);
        setupReadOnlyTable(ui->lieferanten_View, "lieferanten", false);
    }
}

void MainWindow::resetSessionState()
{
    stopInventoryDashboard();
    saveTableLayouts();
    if (auto *warn = findChild<QTimer*>("sessionWarnTimer"))
        warn->stop();
    sessionWarningShown = false;
    statusBar()->clearMessage();
    if (auto *timer = findChild<QTimer*>("sessionTimeoutTimer"))
        timer->stop();

    list_tables.clear();
    Table_views.clear();
    open_tables.clear();
    models_list.clear();
    list_fieldname_add.clear();

    for (QSqlRelationalTableModel *model : kaufModels) {
        if (!model)
            continue;
        if (auto *view = qobject_cast<QTableView *>(model->parent()))
            view->setModel(nullptr);
        delete model;
    }
    kaufModels.clear();

    for (QTableView *view : {ui->artikel_View, ui->transaktionen_View, ui->lieferanten_View}) {
        view->setModel(nullptr);
        if (QWidget *tabPage = view->parentWidget()) {
            for (QFrame *bar : tabPage->findChildren<QFrame*>("tableFilterBar",
                                                              Qt::FindDirectChildrenOnly)) {
                if (QLayout *layout = tabPage->layout())
                    layout->removeWidget(bar);
                delete bar;
            }
            tabPage->setProperty("filterLayout", false);
        }
    }

    if (lagerArtikelModel) {
        ui->tableView_user2->setModel(nullptr);
        delete lagerArtikelModel;
        lagerArtikelModel = nullptr;
    }
    lagerProxy = nullptr;

    ui->tableView_user2->setProperty("layoutRestored", false);

    ui->treeWidget->clear();
    while (ui->tabWidget->count() > 0) {
        QWidget *page = ui->tabWidget->widget(0);
        ui->tabWidget->removeTab(0);
        delete page;
    }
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
    if (dashboardBtn)
        dashboardBtn->setVisible(false);

    clicked_index = 0;
    models_list_count = -1;
    Ncurtab_click_drag = false;
    Ncurtab_click_Ndrag = true;
}

void MainWindow::openInventoryDashboard()
{
    if (currentPersonalNr.isEmpty() ||
        (currentUserTyp != "admin" && currentUserTyp != "Kaufleute")) {
        return;
    }

    const QUrl dashboardUrl("http://127.0.0.1:8501");
    if (dashboardProcess && dashboardProcess->state() != QProcess::NotRunning) {
        if (dashboardReady && !QDesktopServices::openUrl(dashboardUrl)) {
            QMessageBox::information(
                this, "Lager-Dashboard",
                "Öffnen Sie das Dashboard im Browser unter " + dashboardUrl.toString());
        }
        return;
    }

    const QString appDirectory = QCoreApplication::applicationDirPath();
    const QString dashboardPath = appDirectory + "/streamlit_app.py";
    if (!QFile::exists(dashboardPath)) {
        QMessageBox::warning(
            this, "Lager-Dashboard nicht gefunden",
            "streamlit_app.py fehlt neben der Anwendung. Erstellen Sie das Programm "
            "mit CMake neu oder starten Sie das Dashboard über VS Code.");
        return;
    }

    QTcpSocket existingServerProbe;
    existingServerProbe.connectToHost(QHostAddress::LocalHost, 8501);
    if (existingServerProbe.waitForConnected(100)) {
        if (!QDesktopServices::openUrl(dashboardUrl)) {
            QMessageBox::information(
                this, "Lager-Dashboard",
                "Öffnen Sie das Dashboard im Browser unter " + dashboardUrl.toString());
        } else {
            statusBar()->showMessage("Lager-Dashboard geöffnet.", 5000);
        }
        return;
    }

    QTcpServer portCheck;
    if (!portCheck.listen(QHostAddress::LocalHost, 8501)) {
        QMessageBox::warning(
            this, "Lager-Dashboard nicht verfügbar",
            "Port 8501 wird bereits verwendet. Schließen Sie das andere Dashboard "
            "oder beenden Sie den Prozess, der den Port belegt.");
        return;
    }
    portCheck.close();

    QString python = qEnvironmentVariable("STREAMLIT_PYTHON").trimmed();
    QStringList arguments;
    if (python.isEmpty()) {
        python = QStandardPaths::findExecutable("py");
        if (!python.isEmpty()) {
            arguments.append("-3");
        } else {
            python = QStandardPaths::findExecutable("python");
            if (python.isEmpty())
                python = QStandardPaths::findExecutable("python3");
        }
    }
    if (python.isEmpty()) {
        QMessageBox::warning(
            this, "Python nicht gefunden",
            "Installieren Sie Python oder setzen Sie die Umgebungsvariable "
            "STREAMLIT_PYTHON auf den Pfad Ihres Python-Interpreters.");
        return;
    }

    arguments << "-m" << "streamlit" << "run" << dashboardPath
              << "--server.address=127.0.0.1"
              << "--server.port=8501";

    dashboardProcessOutput.clear();
    dashboardStartupChecks = 0;
    dashboardReady = false;
    dashboardProcess = new QProcess(this);
    dashboardProcess->setProgram(python);
    dashboardProcess->setArguments(arguments);
    dashboardProcess->setWorkingDirectory(appDirectory);
    dashboardProcess->setProcessChannelMode(QProcess::MergedChannels);

    QProcess *process = dashboardProcess;
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process]() {
        if (dashboardProcess != process)
            return;
        dashboardProcessOutput += QString::fromLocal8Bit(process->readAllStandardOutput());
        if (dashboardProcessOutput.size() > 4000)
            dashboardProcessOutput = dashboardProcessOutput.right(4000);
    });
    connect(process, &QProcess::errorOccurred, this,
            [this, process](QProcess::ProcessError error) {
        if (error != QProcess::FailedToStart || dashboardProcess != process)
            return;

        dashboardStartupTimer->stop();
        dashboardProcess = nullptr;
        if (dashboardBtn) {
            dashboardBtn->setText("Lager-Dashboard");
            dashboardBtn->setEnabled(true);
        }
        QMessageBox::warning(
            this, "Python konnte nicht gestartet werden",
            process->errorString() +
            "\nPrüfen Sie Python und setzen Sie bei Bedarf STREAMLIT_PYTHON.");
        process->deleteLater();
    });
    connect(process, &QProcess::finished, this,
            [this, process](int exitCode, QProcess::ExitStatus) {
        if (dashboardProcess != process)
            return;

        const bool failedDuringStartup = !dashboardReady;
        dashboardStartupTimer->stop();
        dashboardProcessOutput += QString::fromLocal8Bit(process->readAllStandardOutput());
        dashboardReady = false;
        dashboardProcess = nullptr;
        if (dashboardBtn) {
            dashboardBtn->setText("Lager-Dashboard");
            dashboardBtn->setEnabled(true);
        }

        const QString output = dashboardProcessOutput.trimmed();
        process->deleteLater();
        if (currentPersonalNr.isEmpty())
            return;
        if (failedDuringStartup) {
            QMessageBox::warning(
                this, "Lager-Dashboard konnte nicht gestartet werden",
                QString("Streamlit wurde mit Exit-Code %1 beendet. Installieren Sie "
                        "die Abhängigkeiten über die VS-Code-Aufgabe.\n\n%2")
                    .arg(exitCode)
                    .arg(output));
        } else {
            statusBar()->showMessage("Das Lager-Dashboard wurde beendet.", 5000);
        }
    });

    dashboardBtn->setEnabled(false);
    dashboardBtn->setText("Dashboard startet …");
    statusBar()->showMessage("Lager-Dashboard wird gestartet …");
    dashboardStartupTimer->start();
    process->start();
}

void MainWindow::checkInventoryDashboardStartup()
{
    if (!dashboardProcess || dashboardProcess->state() == QProcess::NotRunning)
        return;

    QTcpSocket probe;
    probe.connectToHost(QHostAddress::LocalHost, 8501);
    if (probe.waitForConnected(100)) {
        dashboardStartupTimer->stop();
        dashboardReady = true;
        if (dashboardBtn) {
            dashboardBtn->setText("Lager-Dashboard");
            dashboardBtn->setEnabled(true);
        }
        statusBar()->showMessage("Lager-Dashboard geöffnet.", 5000);
        if (!QDesktopServices::openUrl(QUrl("http://127.0.0.1:8501"))) {
            QMessageBox::information(
                this, "Lager-Dashboard",
                "Öffnen Sie das Dashboard im Browser unter http://127.0.0.1:8501.");
        }
        return;
    }

    if (++dashboardStartupChecks >= 80) {
        dashboardStartupTimer->stop();
        const QString output = dashboardProcessOutput.trimmed();
        stopInventoryDashboard();
        QMessageBox::warning(
            this, "Lager-Dashboard antwortet nicht",
            "Streamlit hat nach 20 Sekunden nicht auf Port 8501 geantwortet. "
            "Prüfen Sie, ob Streamlit installiert ist.\n\n" + output);
    }
}

void MainWindow::stopInventoryDashboard()
{
    if (dashboardStartupTimer)
        dashboardStartupTimer->stop();
    dashboardReady = false;

    if (dashboardProcess) {
        QProcess *process = dashboardProcess;
        dashboardProcess = nullptr;
        disconnect(process, nullptr, this, nullptr);
        if (process->state() != QProcess::NotRunning) {
            process->terminate();
            if (!process->waitForFinished(2000)) {
                process->kill();
                process->waitForFinished(1000);
            }
        }
        process->deleteLater();
    }

    if (dashboardBtn) {
        dashboardBtn->setText("Lager-Dashboard");
        dashboardBtn->setEnabled(true);
    }
}

void MainWindow::abmeldenUndWechseln()
{
    if (!confirmDiscardChanges("Benutzer wechseln"))
        return;

    const auto reply = QMessageBox::question(
        this,
        "Benutzer wechseln",
        "Möchten Sie sich abmelden und zur Anmeldung zurückkehren?",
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

    if (!confirmDiscardChanges("Programm beenden")) {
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

void MainWindow::setStatus(QLabel *resultLabel, QLabel *iconLabel, const QString &state,
                           const QString &message, const QString &detail)
{
    if (!resultLabel)
        return;
    resultLabel->setText(message);
    resultLabel->setToolTip(detail);
    UiHelpers::setStyleProp(resultLabel, "state", state);

    if (iconLabel) {
        if (state == "ok")
            iconLabel->setPixmap(style()->standardPixmap(QStyle::SP_DialogApplyButton));
        else if (state == "error")
            iconLabel->setPixmap(style()->standardPixmap(QStyle::SP_DialogCancelButton));
        else
            iconLabel->clear();
    }

    const int gen = resultLabel->property("statusGen").toInt() + 1;
    resultLabel->setProperty("statusGen", gen);
    if (state == "ok") {
        QTimer::singleShot(5000, resultLabel, [resultLabel, iconLabel, gen]() {
            if (resultLabel->property("statusGen").toInt() != gen)
                return;
            resultLabel->clear();
            resultLabel->setToolTip(QString());
            UiHelpers::setStyleProp(resultLabel, "state", QString());
            if (iconLabel)
                iconLabel->clear();
        });
    }
}

bool MainWindow::executeProcedure(const QString &sqlCall,
                                  const QList<QLineEdit*> &inputs,
                                  QLabel *resultLabel,
                                  QLabel *iconLabel,
                                  QWidget *groupBox,
                                  const QString &confirmText)
{
    Q_UNUSED(groupBox);

    for (QLineEdit *e : inputs)
        UiHelpers::markInvalid(e, false);

    auto fail = [&](QLineEdit *field, const QString &msg) {
        UiHelpers::markInvalid(field, true);
        field->setFocus();
        setStatus(resultLabel, iconLabel, "error", msg);
        return false;
    };

    QVariantList params;
    for (QLineEdit *edit : inputs) {
        const QString type = edit->property("fieldType").toString();
        const int minValue = edit->property("minValue").toInt();
        const QString raw = edit->text().trimmed();

        if (raw.isEmpty())
            return fail(edit, "Bitte alle Felder ausfüllen.");

        QString val = raw;
        if (type == "id") {
            val = UiHelpers::idFromInput(raw);
            if (!UiHelpers::isInteger(val))
                return fail(edit, "Bitte eine Nummer eingeben oder einen Eintrag aus der Liste wählen.");
        } else if (type == "int") {
            bool ok = false;
            const int n = raw.toInt(&ok);
            if (!ok || n < minValue)
                return fail(edit, minValue > 0 ? QString("Bitte eine ganze Zahl ab %1 eingeben.").arg(minValue)
                                               : QString("Bitte eine ganze Zahl eingeben."));
            val = QString::number(n);
        } else if (type == "decimal") {
            val.replace(',', '.');
            bool ok = false;
            const double d = val.toDouble(&ok);
            if (!ok || d < 0)
                return fail(edit, "Bitte einen gültigen Betrag eingeben (z. B. 19,90).");
        }
        params.append(val);
    }

    if (!confirmText.isEmpty()) {
        const auto reply = QMessageBox::question(this, "Bitte bestätigen", confirmText,
                                                 QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (reply != QMessageBox::Yes) {
            setStatus(resultLabel, iconLabel, "info", "Vorgang abgebrochen.");
            return false;
        }
    }

    QString procError;
    if (m_dbManager.callProcedure(sqlCall, params, procError)) {
        for (QLineEdit *edit : inputs) {
            if (!edit->isReadOnly())
                edit->clear();
        }
        for (QLineEdit *edit : inputs) {
            if (!edit->isReadOnly()) {
                edit->setFocus();
                break;
            }
        }
        setStatus(resultLabel, iconLabel, "ok", "Buchung erfolgreich ausgeführt.");
        statusBar()->showMessage("Buchung erfolgreich ausgeführt.", 4000);
        return true;
    }

    setStatus(resultLabel, iconLabel, "error", UiHelpers::friendlyDbError(procError), procError);
    return false;
}

void MainWindow::on_Normteilbestellen_pb_released()
{
    const QString confirm = QString("Bestellung auslösen?\n\nArtikel: %1\nMenge: %2\nBetrag: %3 €\nLieferant: %4\nSpedition: %5")
        .arg(ui->ArtikelNrN_user3_lineeedit->text().trimmed(), ui->anzahl_user3_lineeedit->text().trimmed(),
             ui->betrag_user3_lineeedit->text().trimmed(), ui->LieferantNrGroupbox_user3_lineeedit->text().trimmed(),
             ui->SpeditionsNr_user3_lineeedit->text().trimmed());
    executeProcedure(
        "CALL NTbestellen(?, ?, ?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit, ui->ArtikelNrN_user3_lineeedit,
          ui->anzahl_user3_lineeedit, ui->betrag_user3_lineeedit,
          ui->SpeditionsNr_user3_lineeedit, ui->LieferantNrGroupbox_user3_lineeedit },
        ui->result_label_user3_nrbestellen,
        ui->icon_label_user_3_normteilbestellen,
        ui->eingabeparameter,
        confirm
    );
}

void MainWindow::on_rohstoff_bestellen_pb_4_released()
{
    const QString confirm = QString("Bestellung auslösen?\n\nRohstoff: %1\nMenge: %2\nBetrag: %3 €\nLieferant: %4\nSpedition: %5")
        .arg(ui->ArtikelNrN_user3_lineeedit_4->text().trimmed(), ui->anzahl_user3_lineeedit_4->text().trimmed(),
             ui->betrag_user3_lineeedit_4->text().trimmed(), ui->LieferantNrGroupbox_user3_lineeedit_4->text().trimmed(),
             ui->SpeditionsNr_user3_lineeedit_4->text().trimmed());
    executeProcedure(
        "CALL RSbestellen(?, ?, ?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit_4, ui->ArtikelNrN_user3_lineeedit_4,
          ui->anzahl_user3_lineeedit_4, ui->betrag_user3_lineeedit_4,
          ui->SpeditionsNr_user3_lineeedit_4, ui->LieferantNrGroupbox_user3_lineeedit_4 },
        ui->result_label_user3_nrbestellen_4,
        ui->icon_label_user_3_normteilbestellen_4,
        ui->eingabeparameter_4,
        confirm
    );
}

void MainWindow::on_baugroupenverkauf_pb_2_released()
{
    const QString confirm = QString("Verkauf buchen?\n\nBaugruppe: %1\nMenge: %2\nSpedition: %3")
        .arg(ui->ArtikelNrN_user3_lineeedit_2->text().trimmed(), ui->anzahl_user3_lineeedit_2->text().trimmed(),
             ui->SpeditionsNr_user3_lineeedit_2->text().trimmed());
    executeProcedure(
        "CALL Baugruppeverkaufen(?, ?, ?, ?);",
        { ui->persnr_user3_lineeedit_2, ui->ArtikelNrN_user3_lineeedit_2,
          ui->anzahl_user3_lineeedit_2, ui->SpeditionsNr_user3_lineeedit_2 },
        ui->result_label_user3_bgverkauf_2,
        ui->icon_label_user_3_bgverkauf_2,
        ui->eingabeparameter_2,
        confirm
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
    const QString confirm = QString("Verkaufspreis der Baugruppe %1 auf %2 € ändern?")
        .arg(ui->nr_user3_lineeedit_5->text().trimmed(), ui->preis_user3_lineeedit_5->text().trimmed());
    executeProcedure(
        "CALL verkPrAendern(?, ?);",
        { ui->nr_user3_lineeedit_5, ui->preis_user3_lineeedit_5 },
        ui->result_label_user3_changeprise_5,
        ui->icon_label_user_3_changeprise_5,
        ui->eingabeparameter_5,
        confirm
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
    UiHelpers::polishTable(tableView);

    auto *model = new QSqlRelationalTableModel(widget, m_dbManager.database());
    models_list.append(model);
    Table_views.append(tableView);

    auto *proxyModel = new QSortFilterProxyModel(tableView);
    proxyModel->setSourceModel(model);
    tableView->setModel(proxyModel);

    layout->addWidget(tableView);
    ui->tabWidget->setCurrentIndex(index);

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
        updateTabDirtyMarker(index);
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
    updateTabDirtyMarker(index);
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
            UiHelpers::markInvalid(searchEdit, false);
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
            UiHelpers::markInvalid(searchEdit, true);
            searchEdit->setToolTip(errorHint);
            hasInvalidInput = true;
        } else {
            UiHelpers::markInvalid(searchEdit, false);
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
    if (auto *m = qobject_cast<QSqlRelationalTableModel*>(sender()))
        updateTabDirtyMarker(models_list.indexOf(m));
}

void MainWindow::on_tabWidget_tabCloseRequested(int index)
{
    if (index < 0 || index >= models_list.size())
        return;

    if (ui->tabWidget->count() == 1) {
        statusBar()->showMessage(
            "Der letzte geöffnete Tabellenreiter bleibt offen.", 5000);
        return;
    }

    if (modelDirty(models_list.at(index))) {
        const auto reply = QMessageBox::question(
            this, "Ungespeicherte Änderungen",
            QString("Die Tabelle \"%1\" hat ungespeicherte Änderungen.\nMöchten Sie diese speichern?").arg(open_tables.value(index)),
            QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
        if (reply == QMessageBox::Cancel)
            return;
        if (reply == QMessageBox::Save && !models_list.at(index)->submitAll()) {
            QMessageBox::warning(this, "Speichern fehlgeschlagen",
                "Änderungen konnten nicht gespeichert werden:\n" + models_list.at(index)->lastError().text());
            return;
        }
    }

    QWidget *tabPage = ui->tabWidget->widget(index);
    ui->tabWidget->removeTab(index);
    open_tables.removeAt(index);
    models_list.removeAt(index);
    Table_views.removeAt(index);
    list_fieldname_add.clear();
    delete tabPage;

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
        const int proxyRow = view->selectionModel()->selectedIndexes().at(0).row();
        const auto reply = QMessageBox::question(
            this, "Bestätigen", QString("Zeile %1 löschen?").arg(row + 1),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply == QMessageBox::Yes) {
            if (models_list.at(tabIndex)->removeRow(row)) {
                view->hideRow(proxyRow);
                updateTabDirtyMarker(tabIndex);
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

    if (!ui->tableView_user2->property("layoutRestored").toBool())
        ui->tableView_user2->resizeColumnsToContents();

    const int total = lagerArtikelModel->rowCount();
    const int lowStock = lagerProxy ? lagerProxy->lowStockCount() : 0;

    if (auto *lbl = ui->stackedWidget->widget(1)->findChild<QLabel*>("lagerInfoLabel")) {
        lbl->setText(QString("%1 Artikel  ·  %2 unter Mindestbestand").arg(total).arg(lowStock));
        UiHelpers::setStyleProp(lbl, "state", QString(lowStock > 0 ? "warn" : "ok"));
    }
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
        searchEdit->setPlaceholderText("Suchen …  (Strg+F)");
        searchEdit->setClearButtonEnabled(true);

        auto *refreshBtn = new QPushButton("Aktualisieren", lagerPage);
        refreshBtn->setIcon(style()->standardIcon(QStyle::SP_BrowserReload));

        auto *lowOnlyChk = new QCheckBox("Nur knapper Bestand", lagerPage);
        lowOnlyChk->setObjectName("lagerLowOnly");
        lowOnlyChk->setToolTip("Nur Artikel unter dem Mindestbestand anzeigen");

        auto *infoLabel = new QLabel(lagerPage);
        infoLabel->setObjectName("lagerInfoLabel");
        infoLabel->setProperty("role", "chip");

        topBar->addWidget(colBox);
        topBar->addWidget(searchEdit, 1);
        topBar->addWidget(lowOnlyChk);
        topBar->addWidget(infoLabel);
        topBar->addWidget(refreshBtn);

        if (auto *boxLayout = qobject_cast<QBoxLayout*>(pageLayout))
            boxLayout->insertLayout(0, topBar);

        connect(refreshBtn, &QPushButton::clicked, this, &MainWindow::refreshLagermitarbeiterTable);
    }

    auto *proxyModel = new TableModels::SmartProxyModel(lagerArtikelModel);
    proxyModel->setSourceModel(lagerArtikelModel);
    proxyModel->setHighlightLowStock(true);
    lagerProxy = proxyModel;

    UiHelpers::polishTable(ui->tableView_user2);
    ui->tableView_user2->setModel(proxyModel);
    refreshLagermitarbeiterTable();
    UiHelpers::restoreHeaderState(ui->tableView_user2, "lager");

    if (auto *chk = lagerPage->findChild<QCheckBox*>("lagerLowOnly")) {
        chk->setChecked(false);
        disconnect(chk, &QCheckBox::toggled, nullptr, nullptr);
        connect(chk, &QCheckBox::toggled, proxyModel, [proxyModel](bool on) { proxyModel->setOnlyLowStock(on); });
    }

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
    const QString artId = UiHelpers::idFromInput(ui->teilnr_2->text());
    if (executeProcedure("CALL teilabbuchen(?, ?, ?, ?);",
                         { ui->teilnr_2, ui->anzahl_2, ui->bgnr_2, ui->persnr_2 },
                         ui->result_label_2, ui->icon_label_2)) {
        refreshLagermitarbeiterTable();
        selectArticleInLager(artId);
    }
}

void MainWindow::on_rohstoffabbuchen_pb_5_released()
{
    if (executeProcedure("CALL rohstoffabbuchen(?, ?, ?, ?);",
                         { ui->RohstoffNr_5, ui->anzahl_5, ui->TeilNr_5, ui->persnr_5 },
                         ui->result_label_5, ui->icon_label_5)) {
        refreshLagermitarbeiterTable();
    }
}

void MainWindow::on_zubuchen_pb_released()
{
    const QString artId = UiHelpers::idFromInput(ui->artikel_nr->text());
    if (executeProcedure("CALL zubuchen(?, ?, ?);",
                         { ui->artikel_nr, ui->anzahl, ui->Personal_nr },
                         ui->result_label, ui->icon_label)) {
        refreshLagermitarbeiterTable();
        selectArticleInLager(artId);
    }
}

void MainWindow::selectArticleInLager(const QString &artikelId)
{
    if (!lagerProxy || !lagerArtikelModel || artikelId.isEmpty())
        return;
    const int col = lagerArtikelModel->fieldIndex("artikel_id");
    if (col < 0)
        return;
    for (int r = 0; r < lagerProxy->rowCount(); ++r) {
        const QModelIndex idx = lagerProxy->index(r, col);
        if (idx.data().toString() == artikelId) {
            ui->tableView_user2->selectRow(r);
            ui->tableView_user2->scrollTo(idx, QAbstractItemView::PositionAtCenter);
            return;
        }
    }
}

void MainWindow::fillPersonalNr()
{
    const QList<QLineEdit*> edits = {
        ui->persnr_2, ui->persnr_5, ui->Personal_nr,
        ui->persnr_user3_lineeedit, ui->persnr_user3_lineeedit_2, ui->persnr_user3_lineeedit_4
    };
    for (QLineEdit *e : edits) {
        e->setText(currentPersonalNr);
        e->setReadOnly(true);
        e->setToolTip("Ihre Personalnummer (wird automatisch eingetragen)");
    }
}

void MainWindow::loadIdCompleters()
{
    const QSqlDatabase db = m_dbManager.database();
    const QStringList artikel = UiHelpers::loadIdLabels(db, "SELECT artikel_id, bezeichnung FROM artikel ORDER BY artikel_id");
    const QStringList rohstoffe = UiHelpers::loadIdLabels(db, "SELECT rohstoff_id, bezeichnung FROM rohstoffe ORDER BY rohstoff_id");
    const QStringList baugruppen = UiHelpers::loadIdLabels(db, "SELECT baugruppe_id, bezeichnung FROM baugruppen ORDER BY baugruppe_id");
    const QStringList lieferanten = UiHelpers::loadIdLabels(db, "SELECT lieferant_id, name FROM lieferanten ORDER BY lieferant_id");
    const QStringList speditionen = UiHelpers::loadIdLabels(db, "SELECT spedition_id, name FROM speditionen ORDER BY spedition_id");

    for (QLineEdit *e : {ui->artikel_nr, ui->teilnr_2, ui->TeilNr_5, ui->ArtikelNrN_user3_lineeedit})
        UiHelpers::attachCompleter(e, artikel);
    for (QLineEdit *e : {ui->RohstoffNr_5, ui->ArtikelNrN_user3_lineeedit_4})
        UiHelpers::attachCompleter(e, rohstoffe);
    for (QLineEdit *e : {ui->bgnr_2, ui->ArtikelNrN_user3_lineeedit_2, ui->nr_user3_lineeedit_5})
        UiHelpers::attachCompleter(e, baugruppen);
    for (QLineEdit *e : {ui->LieferantNrGroupbox_user3_lineeedit, ui->LieferantNrGroupbox_user3_lineeedit_4})
        UiHelpers::attachCompleter(e, lieferanten);
    for (QLineEdit *e : {ui->SpeditionsNr_user3_lineeedit, ui->SpeditionsNr_user3_lineeedit_4, ui->SpeditionsNr_user3_lineeedit_2})
        UiHelpers::attachCompleter(e, speditionen);
}

void MainWindow::prepareUi()
{
    using UiHelpers::setFieldType;

    // Designer preset values must not leak into the running app
    for (QLineEdit *le : ui->stackedWidget->findChildren<QLineEdit*>())
        le->clear();
    ui->tabWidget->setDocumentMode(false);
    ui->tabWidget_user3->setDocumentMode(false);

    // Warehouse forms
    setFieldType(ui->artikel_nr, "id");   setFieldType(ui->anzahl, "int", 1);   setFieldType(ui->Personal_nr, "id");
    setFieldType(ui->teilnr_2, "id");     setFieldType(ui->anzahl_2, "int", 1); setFieldType(ui->bgnr_2, "id");
    setFieldType(ui->persnr_2, "id");
    setFieldType(ui->RohstoffNr_5, "id"); setFieldType(ui->anzahl_5, "int", 1); setFieldType(ui->TeilNr_5, "id");
    setFieldType(ui->persnr_5, "id");

    // Purchasing: order standard parts
    setFieldType(ui->persnr_user3_lineeedit, "id");
    setFieldType(ui->ArtikelNrN_user3_lineeedit, "id");
    setFieldType(ui->anzahl_user3_lineeedit, "int", 1);
    setFieldType(ui->betrag_user3_lineeedit, "decimal");
    setFieldType(ui->SpeditionsNr_user3_lineeedit, "id");
    setFieldType(ui->LieferantNrGroupbox_user3_lineeedit, "id");
    // Purchasing: order raw materials
    setFieldType(ui->persnr_user3_lineeedit_4, "id");
    setFieldType(ui->ArtikelNrN_user3_lineeedit_4, "id");
    setFieldType(ui->anzahl_user3_lineeedit_4, "int", 1);
    setFieldType(ui->betrag_user3_lineeedit_4, "decimal");
    setFieldType(ui->SpeditionsNr_user3_lineeedit_4, "id");
    setFieldType(ui->LieferantNrGroupbox_user3_lineeedit_4, "id");
    // Sales: sell assemblies
    setFieldType(ui->persnr_user3_lineeedit_2, "id");
    setFieldType(ui->ArtikelNrN_user3_lineeedit_2, "id");
    setFieldType(ui->anzahl_user3_lineeedit_2, "int", 1);
    setFieldType(ui->SpeditionsNr_user3_lineeedit_2, "id");
    // Master data
    setFieldType(ui->nr_user3_lineeedit_3, "int", 1);
    setFieldType(ui->masse_user3_lineeedit_3, "decimal");
    setFieldType(ui->preis_user3_lineeedit_3, "decimal");
    setFieldType(ui->nr_user3_lineeedit_5, "id");
    setFieldType(ui->preis_user3_lineeedit_5, "decimal");
    setFieldType(ui->nr_user3_lineeedit_6, "int", 1);
    ui->bz_user3_lineeedit_3->setPlaceholderText("Bezeichnung");
    ui->regal_user3_lineeedit_3->setPlaceholderText("z. B. A-12");
    ui->bz_user3_lineeedit_6->setPlaceholderText("Bezeichnung");
    ui->regalnr_user3_lineeedit_6->setPlaceholderText("z. B. A-12");

    // Enter = next field, Enter in the last field = submit
    using UiHelpers::wireEnterKey;
    wireEnterKey({ui->artikel_nr, ui->anzahl, ui->Personal_nr}, ui->zubuchen_pb);
    wireEnterKey({ui->teilnr_2, ui->anzahl_2, ui->bgnr_2, ui->persnr_2}, ui->teilabbuchen_pushb);
    wireEnterKey({ui->RohstoffNr_5, ui->anzahl_5, ui->TeilNr_5, ui->persnr_5}, ui->rohstoffabbuchen_pb_5);
    wireEnterKey({ui->persnr_user3_lineeedit, ui->ArtikelNrN_user3_lineeedit, ui->anzahl_user3_lineeedit,
                  ui->betrag_user3_lineeedit, ui->SpeditionsNr_user3_lineeedit,
                  ui->LieferantNrGroupbox_user3_lineeedit}, ui->Normteilbestellen_pb);
    wireEnterKey({ui->persnr_user3_lineeedit_4, ui->ArtikelNrN_user3_lineeedit_4, ui->anzahl_user3_lineeedit_4,
                  ui->betrag_user3_lineeedit_4, ui->SpeditionsNr_user3_lineeedit_4,
                  ui->LieferantNrGroupbox_user3_lineeedit_4}, ui->rohstoff_bestellen_pb_4);
    wireEnterKey({ui->persnr_user3_lineeedit_2, ui->ArtikelNrN_user3_lineeedit_2, ui->anzahl_user3_lineeedit_2,
                  ui->SpeditionsNr_user3_lineeedit_2}, ui->baugroupenverkauf_pb_2);
    wireEnterKey({ui->nr_user3_lineeedit_3, ui->bz_user3_lineeedit_3, ui->masse_user3_lineeedit_3,
                  ui->preis_user3_lineeedit_3, ui->regal_user3_lineeedit_3}, ui->einkaufsartikel_lbestellen_pb_3);
    wireEnterKey({ui->nr_user3_lineeedit_5, ui->preis_user3_lineeedit_5}, ui->Verkaufpaenderen_pb_5);
    wireEnterKey({ui->nr_user3_lineeedit_6, ui->bz_user3_lineeedit_6, ui->regalnr_user3_lineeedit_6}, ui->NEinkTE_pb_6);

    // Keyboard shortcuts
    auto *scFind = new QShortcut(QKeySequence::Find, this);
    connect(scFind, &QShortcut::activated, this, [this]() {
        QLineEdit *target = nullptr;
        const int page = ui->stackedWidget->currentIndex();
        if (page == 1) {
            target = ui->stackedWidget->widget(1)->findChild<QLineEdit*>("lagerSearchEdit");
        } else if (page == 2) {
            if (QWidget *tab = ui->tabWidget_user3->currentWidget())
                target = tab->findChild<QLineEdit*>("filterSearchEdit");
        } else if (page == 0) {
            ui->toolBox_5->setCurrentIndex(1);
        }
        if (target) {
            target->setFocus();
            target->selectAll();
        }
    });

    auto *scRefresh = new QShortcut(QKeySequence(Qt::Key_F5), this);
    connect(scRefresh, &QShortcut::activated, this, [this]() {
        const int page = ui->stackedWidget->currentIndex();
        if (page == 1) {
            refreshLagermitarbeiterTable();
        } else if (page == 2) {
            for (auto *m : kaufModels) {
                m->select();
                while (m->canFetchMore())
                    m->fetchMore();
            }
        }
        statusBar()->showMessage("Daten aktualisiert.", 3000);
    });

    auto *scSave = new QShortcut(QKeySequence::Save, this);
    connect(scSave, &QShortcut::activated, this, [this]() {
        if (ui->stackedWidget->currentIndex() == 0 && ui->submit_5->isEnabled())
            submit_clicked();
    });
}

bool MainWindow::confirmDiscardChanges(const QString &title)
{
    bool anyDirty = false;
    for (auto *m : models_list)
        anyDirty = anyDirty || (m && modelDirty(m));
    if (!anyDirty)
        return true;

    QMessageBox box(this);
    box.setIcon(QMessageBox::Question);
    box.setWindowTitle(title);
    box.setText("Es gibt nicht gespeicherte Änderungen in den geöffneten Tabellen.");
    box.setInformativeText("Möchten Sie die Änderungen speichern?");
    box.setStandardButtons(QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    box.setDefaultButton(QMessageBox::Save);

    const int res = box.exec();
    if (res == QMessageBox::Cancel)
        return false;
    if (res == QMessageBox::Save) {
        for (auto *m : models_list) {
            if (m && modelDirty(m) && !m->submitAll()) {
                QMessageBox::warning(this, "Speichern fehlgeschlagen",
                    "Änderungen konnten nicht gespeichert werden:\n" + m->lastError().text());
                return false;
            }
        }
    }
    return true;
}

void MainWindow::updateTabDirtyMarker(int index)
{
    if (index < 0 || index >= models_list.size() || index >= open_tables.size() || index >= ui->tabWidget->count())
        return;
    const bool dirty = modelDirty(models_list.at(index));
    ui->tabWidget->setTabText(index, open_tables.at(index) + (dirty ? QString(" •") : QString()));
}

void MainWindow::saveTableLayouts()
{
    if (currentUserTyp == "Lagermitarbeiter") {
        UiHelpers::saveHeaderState(ui->tableView_user2, "lager");
    } else if (currentUserTyp == "Kaufleute") {
        UiHelpers::saveHeaderState(ui->artikel_View, "kauf_artikel");
        UiHelpers::saveHeaderState(ui->transaktionen_View, "kauf_transaktionen");
        UiHelpers::saveHeaderState(ui->lieferanten_View, "kauf_lieferanten");
    }
}

void MainWindow::toggleTheme()
{
    const bool dark = !Theme::isDark();
    Theme::apply(dark);
    Theme::saveMode(dark);
    if (themeBtn)
        themeBtn->setText(dark ? "Helles Design" : "Dunkles Design");
    for (QTableView *v : findChildren<QTableView*>())
        v->viewport()->update();
}
