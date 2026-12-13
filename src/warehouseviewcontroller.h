#pragma once

#include "tablemodels.h"

#include <QObject>
#include <QSqlDatabase>
#include <QSqlRelationalTableModel>
#include <QTableView>

class WarehouseViewController : public QObject
{
    Q_OBJECT

public:
    explicit WarehouseViewController(QObject *parent = nullptr);

    void setup(QTableView *view, QWidget *page, const QString &personalNumber,
               const QSqlDatabase &database);
    void refresh();
    void selectArticle(const QString &articleId);
    void clear();

private:
    QSqlRelationalTableModel *m_model = nullptr;
    TableModels::SmartProxyModel *m_proxy = nullptr;
    QTableView *m_view = nullptr;
    QWidget *m_page = nullptr;
};
