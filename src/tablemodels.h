#pragma once

#include "theme.h"

#include <QBrush>
#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QStringList>

namespace TableModels {

// Human readable column titles for the end-user views (admin editor keeps raw names).
inline QString prettyHeader(const QString &raw)
{
    static const QMap<QString, QString> names = {
        {"artikel_id", "Art.-Nr."},          {"artikelnummer", "Artikelnummer"},
        {"bezeichnung", "Bezeichnung"},      {"kategorie", "Kategorie"},
        {"bestand", "Bestand"},              {"mindestbestand", "Mindestbestand"},
        {"preis", "Preis (€)"},              {"lieferant_id", "Lieferant-Nr."},
        {"masse", "Masse"},                  {"regal_nr", "Regal"},
        {"rohstoff_id", "Rohstoff-Nr."},     {"einheit", "Einheit"},
        {"preis_pro_einheit", "Preis / Einheit (€)"},
        {"baugruppe_id", "Baugruppen-Nr."},  {"verkaufspreis", "Verkaufspreis (€)"},
        {"transaktion_id", "Nr."},           {"typ", "Typ"},
        {"personal_nr", "Personal-Nr."},     {"menge", "Menge"},
        {"betrag", "Betrag (€)"},            {"spedition_id", "Spedition-Nr."},
        {"datum", "Datum"},                  {"name", "Name"},
        {"strasse", "Straße"},               {"plz", "PLZ"},
        {"stadt", "Stadt"},                  {"telefon", "Telefon"},
        {"email", "E-Mail"},
    };
    return names.value(raw.toLower(), raw);
}

// Proxy with: readable headers, low-stock highlighting, "only low stock" filter,
// type filter and "last N days" filter (on top of the normal text filter).
class SmartProxyModel : public QSortFilterProxyModel
{
public:
    explicit SmartProxyModel(QObject *parent = nullptr) : QSortFilterProxyModel(parent)
    {
        setFilterCaseSensitivity(Qt::CaseInsensitive);
        setFilterKeyColumn(-1);
    }

    void setSourceModel(QAbstractItemModel *model) override
    {
        QSortFilterProxyModel::setSourceModel(model);
        if (model)
            connect(model, &QAbstractItemModel::modelReset, this, [this]() { rebuildColumns(); });
        rebuildColumns();
    }

    void setHighlightLowStock(bool on)
    {
        m_highlight = on;
        if (rowCount() > 0)
            emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1),
                             {Qt::BackgroundRole, Qt::ForegroundRole});
    }

    void setOnlyLowStock(bool on)
    {
        m_onlyLow = on;
        invalidate();
    }

    void setTypeColumn(const QString &name)
    {
        m_typeName = name.toLower();
        rebuildColumns();
    }

    void setDateColumn(const QString &name)
    {
        m_dateName = name.toLower();
        rebuildColumns();
    }

    void setTypeValue(const QString &value)
    {
        m_typeValue = value;
        invalidate();
    }

    void setMaxAgeDays(int days)
    {
        m_days = days;
        invalidate();
    }

    QStringList distinctTypeValues() const
    {
        QStringList out;
        auto *m = sourceModel();
        if (!m || m_type < 0)
            return out;
        QSet<QString> seen;
        for (int r = 0; r < m->rowCount(); ++r) {
            const QString v = m->index(r, m_type).data().toString();
            if (!v.isEmpty() && !seen.contains(v)) {
                seen.insert(v);
                out << v;
            }
        }
        out.sort(Qt::CaseInsensitive);
        return out;
    }

    bool isLowStockSourceRow(int srcRow) const
    {
        auto *m = sourceModel();
        if (!m || m_bestand < 0 || m_min < 0)
            return false;
        return m->index(srcRow, m_bestand).data().toInt() < m->index(srcRow, m_min).data().toInt();
    }

    int lowStockCount() const
    {
        auto *m = sourceModel();
        int n = 0;
        if (!m)
            return 0;
        for (int r = 0; r < m->rowCount(); ++r)
            if (isLowStockSourceRow(r))
                ++n;
        return n;
    }

    QVariant data(const QModelIndex &idx, int role) const override
    {
        if (m_highlight && idx.isValid()
            && (role == Qt::BackgroundRole || role == Qt::ForegroundRole)
            && isLowStockSourceRow(mapToSource(idx).row())) {
            return role == Qt::BackgroundRole ? QBrush(Theme::lowStockBackground())
                                              : QBrush(Theme::lowStockForeground());
        }
        return QSortFilterProxyModel::data(idx, role);
    }

    QVariant headerData(int section, Qt::Orientation o, int role = Qt::DisplayRole) const override
    {
        const QVariant v = QSortFilterProxyModel::headerData(section, o, role);
        if (o == Qt::Horizontal && role == Qt::DisplayRole && v.isValid())
            return prettyHeader(v.toString());
        return v;
    }

protected:
    bool filterAcceptsRow(int srcRow, const QModelIndex &parent) const override
    {
        if (!QSortFilterProxyModel::filterAcceptsRow(srcRow, parent))
            return false;
        auto *m = sourceModel();
        if (!m)
            return true;
        if (m_onlyLow && !isLowStockSourceRow(srcRow))
            return false;
        if (m_type >= 0 && !m_typeValue.isEmpty()
            && m->index(srcRow, m_type, parent).data().toString() != m_typeValue)
            return false;
        if (m_date >= 0 && m_days > 0) {
            const QDateTime dt = m->index(srcRow, m_date, parent).data().toDateTime();
            if (!dt.isValid() || dt < QDateTime::currentDateTime().addDays(-m_days))
                return false;
        }
        return true;
    }

private:
    void rebuildColumns()
    {
        m_bestand = m_min = m_type = m_date = -1;
        auto *m = sourceModel();
        if (!m)
            return;
        for (int c = 0; c < m->columnCount(); ++c) {
            const QString n = m->headerData(c, Qt::Horizontal).toString().toLower();
            if (n == "bestand") m_bestand = c;
            else if (n == "mindestbestand") m_min = c;
            if (!m_typeName.isEmpty() && n == m_typeName) m_type = c;
            if (!m_dateName.isEmpty() && n == m_dateName) m_date = c;
        }
    }

    bool m_highlight = false;
    bool m_onlyLow = false;
    int m_bestand = -1, m_min = -1, m_type = -1, m_date = -1;
    int m_days = 0;
    QString m_typeName, m_dateName, m_typeValue;
};

// Search / filter strip shown above a read-only table.
// withTypeAndDate adds a "type" dropdown and a time-range dropdown (transactions view).
inline QFrame *buildFilterBar(SmartProxyModel *proxy, bool withTypeAndDate)
{
    auto *bar = new QFrame();
    bar->setObjectName("kpiCard");
    auto *lay = new QHBoxLayout(bar);
    lay->setContentsMargins(14, 10, 14, 10);
    lay->setSpacing(10);

    auto *search = new QLineEdit(bar);
    search->setObjectName("filterSearchEdit");
    search->setPlaceholderText(
        withTypeAndDate
            ? "z. B. Wareneingang Normteil, Artikel-Nr. 12, Personal-Nr. 5"
            : "Suchen …  (Strg+F)");
    search->setClearButtonEnabled(true);
    lay->addWidget(search, 1);

    QComboBox *typeBox = nullptr;
    QComboBox *periodBox = nullptr;
    if (withTypeAndDate) {
        typeBox = new QComboBox(bar);
        typeBox->addItem("Alle Typen", QString());
        for (const QString &t : proxy->distinctTypeValues())
            typeBox->addItem(t, t);
        lay->addWidget(typeBox);

        periodBox = new QComboBox(bar);
        periodBox->addItem("Gesamter Zeitraum", 0);
        periodBox->addItem("Letzte 7 Tage", 7);
        periodBox->addItem("Letzte 30 Tage", 30);
        periodBox->addItem("Letzte 90 Tage", 90);
        lay->addWidget(periodBox);
    }

    auto *count = new QLabel(bar);
    count->setProperty("role", "chip");
    lay->addWidget(count);

    auto updateCount = [proxy, count]() {
        count->setText(QString("%1 Einträge").arg(proxy->rowCount()));
    };
    updateCount();
    QObject::connect(proxy, &QAbstractItemModel::rowsInserted, count, updateCount);
    QObject::connect(proxy, &QAbstractItemModel::rowsRemoved, count, updateCount);
    QObject::connect(proxy, &QAbstractItemModel::modelReset, count, updateCount);
    QObject::connect(proxy, &QAbstractItemModel::layoutChanged, count, updateCount);

    QObject::connect(search, &QLineEdit::textChanged, proxy, [proxy](const QString &text) {
        proxy->setFilterFixedString(text.trimmed());
    });
    if (typeBox) {
        QObject::connect(typeBox, &QComboBox::currentIndexChanged, proxy, [proxy, typeBox](int) {
            proxy->setTypeValue(typeBox->currentData().toString());
        });
    }
    if (periodBox) {
        QObject::connect(periodBox, &QComboBox::currentIndexChanged, proxy, [proxy, periodBox](int) {
            proxy->setMaxAgeDays(periodBox->currentData().toInt());
        });
    }
    return bar;
}

} // namespace TableModels
