#pragma once

#include "tablemodels.h"

#include <QList>
#include <QObject>
#include <QSqlDatabase>
#include <QSqlRelationalTableModel>
#include <QTableView>

class PurchasingViewController : public QObject
{
    Q_OBJECT

public:
    explicit PurchasingViewController(QObject *parent = nullptr);

    void setup(QTableView *articleView, QTableView *transactionView,
               QTableView *supplierView, const QSqlDatabase &database);
    void refresh();
    void clear();

private:
    void setupTable(QTableView *view, const QString &tableName,
                    bool typeAndDate, const QSqlDatabase &database);

    QList<QSqlRelationalTableModel *> m_models;
    QList<QTableView *> m_views;
};
