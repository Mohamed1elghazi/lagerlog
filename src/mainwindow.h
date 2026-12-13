#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QCheckBox>
#include <QColor>
#include <QDate>
#include <QEventLoop>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMessageBox>
#include <QModelIndex>
#include <QPalette>
#include <QPixmap>
#include <QSortFilterProxyModel>
#include <QSqlError>
#include <QSqlField>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QSqlRecord>
#include <QSqlRelationalTableModel>
#include <QSqlTableModel>
#include <QStringList>
#include <QStyle>
#include <QTableView>
#include <QTimer>
#include <QTreeWidget>
#include <QTreeWidgetItem>

#include "anmeldeseite.h"
#include "databasemanager.h"
#include "purchasingviewcontroller.h"
#include "sessioncontroller.h"
#include "tablemodels.h"
#include "warehouseviewcontroller.h"

class QPushButton;
class QProcess;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void closeEvent(QCloseEvent *event) override;
    void delay(int millisecondsWait);
    void setupLagermitarbeiterView();

private:
    void keyReleaseEvent(QKeyEvent *event) override;
    bool executeProcedure(const QString &sqlCall,
                          const QList<QLineEdit*> &inputs,
                          QLabel *resultLabel,
                          QLabel *iconLabel,
                          QWidget *groupBox = nullptr,
                          const QString &confirmText = QString());
    void setStatus(QLabel *resultLabel, QLabel *iconLabel, const QString &state,
                   const QString &message, const QString &detail = QString());
    void prepareUi();
    void fillPersonalNr();
    void loadIdCompleters();
    bool confirmDiscardChanges(const QString &title);
    void updateTabDirtyMarker(int index);
    void selectArticleInLager(const QString &artikelId);
    void saveTableLayouts();
    void toggleTheme();

    void setupTopUserBar();
    void resetSessionState();
    void abmeldenUndWechseln();
    void passwortAendernDialog();
    void exportCurrentTableToCsv();
    void openInventoryDashboard();
    void checkInventoryDashboardStartup();
    void stopInventoryDashboard();

    SessionController m_session;
    QLabel *userStatusLabel = nullptr;
    QPushButton *themeBtn = nullptr;
    QPushButton *dashboardBtn = nullptr;
    QProcess *dashboardProcess = nullptr;
    QTimer *dashboardStartupTimer = nullptr;
    QString dashboardProcessOutput;
    int dashboardStartupChecks{0};
    bool dashboardReady{false};
    PurchasingViewController m_purchasingView;
    WarehouseViewController m_warehouseView;
    bool sessionWarningShown{false};
    void refreshLagermitarbeiterTable();

public slots:
    void get_zugangsdaten(QString PersonalNr, QString Passwort);

private slots:
    QSqlRelationalTableModel* neu_tab_erstellen(QTreeWidgetItem *item, int column);
    void submit_clicked();
    void revert_clicked();
    void tabWidget_tabBarClicked(int index);
    void on_teilabbuchen_pushb_released();
    void on_rohstoffabbuchen_pb_5_released();
    void on_Normteilbestellen_pb_released();
    void on_rohstoff_bestellen_pb_4_released();
    void on_baugroupenverkauf_pb_2_released();
    void on_einkaufsartikel_lbestellen_pb_3_released();
    void on_Verkaufpaenderen_pb_5_released();
    void toolbox_widgets_erstellen(QSqlRelationalTableModel *model);
    void columnBox_stateChanged();
    void search_filter_changed();
    void add_edit_released();
    void on_treeWidget_itemDoubleClicked(QTreeWidgetItem *item, int column);
    void on_NEinkTE_pb_6_released();
    void table_data_changed();
    void on_zubuchen_pb_released();
    void on_tabWidget_tabCloseRequested(int index);

private:
    Ui::MainWindow *ui;
    DatabaseManager m_dbManager;
    Anmeldeseite *anmeldeseite = nullptr;
    QList<QString> list_tables{};
    QList<QTableView*> Table_views{};
    QList<QString> open_tables{};
    QList<QSqlRelationalTableModel*> models_list{};
    QList<QLineEdit*> list_fieldname_add{};

    int clicked_index{0};
    int models_list_count{-1};
    bool Ncurtab_click_drag{false};
    bool Ncurtab_click_Ndrag{true};
    bool admin{false};
};

#endif // MAINWINDOW_H
