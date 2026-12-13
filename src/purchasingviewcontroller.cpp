#include "purchasingviewcontroller.h"

#include "redesign.h"
#include "uihelpers.h"

#include <QAbstractItemView>
#include <QFrame>
#include <QHeaderView>
#include <QVBoxLayout>

PurchasingViewController::PurchasingViewController(QObject *parent)
    : QObject(parent)
{
}

void PurchasingViewController::setup(QTableView *articleView, QTableView *transactionView,
                                     QTableView *supplierView, const QSqlDatabase &database)
{
    clear();
    m_views = {articleView, transactionView, supplierView};
    setupTable(articleView, "artikel", false, database);
    setupTable(transactionView, "transaktionen", true, database);
    setupTable(supplierView, "lieferanten", false, database);
}

void PurchasingViewController::refresh()
{
    for (QSqlRelationalTableModel *model : m_models) {
        if (!model)
            continue;
        model->select();
        while (model->canFetchMore())
            model->fetchMore();
    }
}

void PurchasingViewController::clear()
{
    for (QSqlRelationalTableModel *model : m_models) {
        if (!model)
            continue;
        if (auto *view = qobject_cast<QTableView *>(model->parent()))
            view->setModel(nullptr);
        delete model;
    }
    m_models.clear();

    for (QTableView *view : m_views) {
        if (!view)
            continue;
        view->setModel(nullptr);
        if (QWidget *tabPage = view->parentWidget()) {
            for (QFrame *bar : tabPage->findChildren<QFrame *>(
                     "tableFilterBar", Qt::FindDirectChildrenOnly)) {
                if (QLayout *layout = tabPage->layout())
                    layout->removeWidget(bar);
                delete bar;
            }
            tabPage->setProperty("filterLayout", false);
        }
        m_views.clear();
    }
}

void PurchasingViewController::setupTable(QTableView *view, const QString &tableName,
                                          bool typeAndDate, const QSqlDatabase &database)
{
    if (!view)
        return;

    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setTabKeyNavigation(true);
    view->setSortingEnabled(true);
    view->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
    UiHelpers::polishTable(view);

    auto *model = new QSqlRelationalTableModel(view, database);
    model->setTable(tableName);
    model->select();
    while (model->canFetchMore())
        model->fetchMore();
    m_models.append(model);

    auto *proxy = new TableModels::SmartProxyModel(model);
    if (typeAndDate) {
        proxy->setTypeColumn("typ");
        proxy->setDateColumn("datum");
    }
    proxy->setSourceModel(model);
    proxy->setHighlightLowStock(tableName == "artikel");
    view->setModel(proxy);
    view->resizeColumnsToContents();
    UiHelpers::restoreHeaderState(view, "kauf_" + tableName);
    view->horizontalHeader()->setStretchLastSection(true);

    QWidget *tabPage = view->parentWidget();
    if (!tabPage)
        return;

    if (!tabPage->property("filterLayout").toBool()) {
        UiRedesign::clearLayout(tabPage);
        auto *layout = new QVBoxLayout(tabPage);
        layout->setContentsMargins(12, 12, 12, 12);
        layout->setSpacing(10);
        layout->addWidget(view, 1);
        tabPage->setProperty("filterLayout", true);
    }

    if (QFrame *old = tabPage->findChild<QFrame *>(
            "kpiCard", Qt::FindDirectChildrenOnly)) {
        tabPage->layout()->removeWidget(old);
        old->hide();
        old->deleteLater();
    }

    auto *bar = TableModels::buildFilterBar(proxy, typeAndDate);
    bar->setObjectName("tableFilterBar");
    bar->setParent(tabPage);
    static_cast<QVBoxLayout *>(tabPage->layout())->insertWidget(0, bar);
}
