#include "warehouseviewcontroller.h"

#include "uihelpers.h"

#include <QBoxLayout>
#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSqlRecord>
#include <QStyle>
#include <QTabWidget>

WarehouseViewController::WarehouseViewController(QObject *parent)
    : QObject(parent)
{
}

void WarehouseViewController::setup(QTableView *view, QWidget *page,
                                    const QString &personalNumber,
                                    const QSqlDatabase &database)
{
    clear();
    m_view = view;
    m_page = page;
    if (!m_view || !m_page)
        return;

    if (auto *innerTabs = m_page->findChild<QTabWidget *>())
        innerTabs->setTabText(0, "Artikeltabelle");

    for (QLineEdit *edit : m_page->findChildren<QLineEdit *>()) {
        if (edit->objectName() == "persnr_2" || edit->objectName() == "persnr_5"
            || edit->objectName() == "Personal_nr") {
            edit->setText(personalNumber);
        }
    }

    m_view->setAlternatingRowColors(true);
    m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_view->setSelectionMode(QAbstractItemView::SingleSelection);
    m_view->setSortingEnabled(true);
    m_view->verticalHeader()->setVisible(false);

    m_model = new QSqlRelationalTableModel(m_view, database);
    m_model->setTable("artikel");

    if (!m_page->findChild<QLineEdit *>("lagerSearchEdit")) {
        auto *topBar = new QHBoxLayout();
        auto *columnBox = new QComboBox(m_page);
        columnBox->setObjectName("lagerColBox");
        columnBox->addItem("Alle Spalten", -1);

        const QList<QPair<QString, QString>> columns = {
            {"artikel_id", "ArtikelNr (exakt)"},
            {"Bezeichnung", "Bezeichnung"},
            {"Bestand", "Bestand"},
            {"regal_nr", "RegalNr"},
            {"lieferant_id", "LieferantNr"},
            {"Kategorie", "Kategorie"}};
        for (const auto &column : columns) {
            const int columnIndex = m_model->fieldIndex(column.first);
            if (columnIndex >= 0)
                columnBox->addItem(column.second, columnIndex);
        }

        auto *searchEdit = new QLineEdit(m_page);
        searchEdit->setObjectName("lagerSearchEdit");
        searchEdit->setPlaceholderText("Suchen …  (Strg+F)");
        searchEdit->setClearButtonEnabled(true);

        auto *refreshButton = new QPushButton("Aktualisieren", m_page);
        refreshButton->setIcon(m_view->style()->standardIcon(QStyle::SP_BrowserReload));

        auto *lowOnly = new QCheckBox("Nur knapper Bestand", m_page);
        lowOnly->setObjectName("lagerLowOnly");
        lowOnly->setToolTip("Nur Artikel unter dem Mindestbestand anzeigen");

        auto *infoLabel = new QLabel(m_page);
        infoLabel->setObjectName("lagerInfoLabel");
        infoLabel->setProperty("role", "chip");

        topBar->addWidget(columnBox);
        topBar->addWidget(searchEdit, 1);
        topBar->addWidget(lowOnly);
        topBar->addWidget(infoLabel);
        topBar->addWidget(refreshButton);

        if (auto *pageLayout = qobject_cast<QBoxLayout *>(m_page->layout()))
            pageLayout->insertLayout(0, topBar);

        connect(refreshButton, &QPushButton::clicked, this, &WarehouseViewController::refresh);
    }

    m_proxy = new TableModels::SmartProxyModel(m_model);
    m_proxy->setSourceModel(m_model);
    m_proxy->setHighlightLowStock(true);

    UiHelpers::polishTable(m_view);
    m_view->setModel(m_proxy);
    refresh();
    UiHelpers::restoreHeaderState(m_view, "lager");

    if (auto *lowOnly = m_page->findChild<QCheckBox *>("lagerLowOnly")) {
        lowOnly->setChecked(false);
        disconnect(lowOnly, &QCheckBox::toggled, nullptr, nullptr);
        connect(lowOnly, &QCheckBox::toggled, m_proxy,
                [this](bool on) { m_proxy->setOnlyLowStock(on); });
    }

    const int articleIdColumn = m_model->fieldIndex("artikel_id");
    auto applyFilter = [this, articleIdColumn]() {
        auto *edit = m_page->findChild<QLineEdit *>("lagerSearchEdit");
        auto *columnBox = m_page->findChild<QComboBox *>("lagerColBox");
        if (!edit || !columnBox)
            return;

        const int column = columnBox->currentData().toInt();
        const QString text = edit->text().trimmed();
        m_proxy->setFilterKeyColumn(column);
        if (column == articleIdColumn && articleIdColumn >= 0 && !text.isEmpty())
            m_proxy->setFilterRegularExpression(
                QRegularExpression("^" + QRegularExpression::escape(text) + "$"));
        else
            m_proxy->setFilterFixedString(text);
    };

    if (auto *searchEdit = m_page->findChild<QLineEdit *>("lagerSearchEdit")) {
        disconnect(searchEdit, &QLineEdit::textChanged, nullptr, nullptr);
        connect(searchEdit, &QLineEdit::textChanged, this, applyFilter);
    }
    if (auto *columnBox = m_page->findChild<QComboBox *>("lagerColBox")) {
        disconnect(columnBox, &QComboBox::currentIndexChanged, nullptr, nullptr);
        connect(columnBox, &QComboBox::currentIndexChanged, this, applyFilter);
    }

    disconnect(m_view, &QTableView::clicked, nullptr, nullptr);
    connect(m_view, &QTableView::clicked, this, [this](const QModelIndex &proxyIndex) {
        const QModelIndex sourceIndex = m_proxy->mapToSource(proxyIndex);
        const QString articleId =
            m_model->record(sourceIndex.row()).value("artikel_id").toString();

        if (auto *partEdit = m_page->findChild<QLineEdit *>("teilnr_2"))
            partEdit->setText(articleId);
        if (auto *articleEdit = m_page->findChild<QLineEdit *>("artikel_nr"))
            articleEdit->setText(articleId);
        if (auto *quantityEdit = m_page->findChild<QLineEdit *>("anzahl_2"))
            quantityEdit->setFocus();
    });
}

void WarehouseViewController::refresh()
{
    if (!m_model)
        return;

    m_model->select();
    while (m_model->canFetchMore())
        m_model->fetchMore();

    if (m_view && !m_view->property("layoutRestored").toBool())
        m_view->resizeColumnsToContents();

    const int total = m_model->rowCount();
    const int lowStock = m_proxy ? m_proxy->lowStockCount() : 0;
    if (auto *label = m_page->findChild<QLabel *>("lagerInfoLabel")) {
        label->setText(QString("%1 Artikel  ·  %2 unter Mindestbestand").arg(total).arg(lowStock));
        UiHelpers::setStyleProp(label, "state", lowStock > 0 ? "warn" : "ok");
    }
}

void WarehouseViewController::selectArticle(const QString &articleId)
{
    if (!m_proxy || !m_model || !m_view || articleId.isEmpty())
        return;

    const int column = m_model->fieldIndex("artikel_id");
    if (column < 0)
        return;

    for (int row = 0; row < m_proxy->rowCount(); ++row) {
        const QModelIndex index = m_proxy->index(row, column);
        if (index.data().toString() == articleId) {
            m_view->selectRow(row);
            m_view->scrollTo(index, QAbstractItemView::PositionAtCenter);
            return;
        }
    }
}

void WarehouseViewController::clear()
{
    if (m_view)
        m_view->setModel(nullptr);
    delete m_model;
    m_model = nullptr;
    m_proxy = nullptr;
    m_view = nullptr;
    m_page = nullptr;
}
