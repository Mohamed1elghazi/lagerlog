#pragma once

#include <QBoxLayout>
#include <QCompleter>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QStringListModel>
#include <QStyle>
#include <QTableView>
#include <QVBoxLayout>
#include <QWidget>

namespace UiHelpers {

// Set a dynamic property and re-evaluate the stylesheet for that widget.
inline void setStyleProp(QWidget *w, const char *name, const QVariant &value)
{
    if (!w)
        return;
    w->setProperty(name, value);
    w->style()->unpolish(w);
    w->style()->polish(w);
    w->update();
}

inline void markInvalid(QLineEdit *e, bool invalid)
{
    if (e && e->property("invalid").toBool() != invalid)
        setStyleProp(e, "invalid", invalid);
}

// "123 – Name" (picked from the completer) or "123" -> "123"; anything else is returned unchanged.
inline QString idFromInput(const QString &text)
{
    static const QRegularExpression re(QStringLiteral("^\\s*(\\d+)\\s*(?:[\\x{2013}\\x{2014}-].*)?$"));
    const QRegularExpressionMatch m = re.match(text);
    return m.hasMatch() ? m.captured(1) : text.trimmed();
}

inline bool isInteger(const QString &s)
{
    static const QRegularExpression re(QStringLiteral("^\\d{1,9}$"));
    return re.match(s).hasMatch();
}

// Field kinds: "id" (number, optionally picked from a list), "int", "decimal", "text".
inline void setFieldType(QLineEdit *e, const QString &type, int minValue = 0)
{
    if (!e)
        return;
    e->setProperty("fieldType", type);
    e->setProperty("minValue", minValue);
    if (type == "int") {
        e->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d{0,9}$"), e));
        e->setPlaceholderText("Ganze Zahl");
    } else if (type == "decimal") {
        e->setValidator(new QRegularExpressionValidator(QRegularExpression("^\\d{0,8}([.,]\\d{0,3})?$"), e));
        e->setPlaceholderText("z. B. 19,90");
    } else if (type == "id") {
        e->setPlaceholderText("Nummer oder Name eingeben …");
    }
    QObject::connect(e, &QLineEdit::textChanged, e, [e]() { markInvalid(e, false); });
}

// Translate technical database errors into short German sentences.
inline QString friendlyDbError(const QString &raw)
{
    const QString r = raw.toLower();
    auto has = [&](const char *s) { return r.contains(QString::fromUtf8(s)); };

    if (has("rohstoffbestand nicht ausreichend")) return "Vom Rohstoff ist nicht genug auf Lager.";
    if (has("baugruppenbestand nicht ausreichend")) return "Von dieser Baugruppe ist nicht genug auf Lager.";
    if (has("bestand nicht ausreichend")) return "Der Lagerbestand reicht für diese Menge nicht aus (oder die Artikelnummer existiert nicht).";
    if (has("artikel unbekannt")) return "Diese Artikelnummer existiert nicht.";
    if (has("baugruppe unbekannt")) return "Diese Baugruppennummer existiert nicht.";
    if (has("anzahl muss")) return "Die Anzahl muss größer als 0 sein.";
    if (has("duplicate entry") || has("1062")) return "Diese Nummer ist bereits vergeben.";
    if (has("foreign key") || has("1452")) return "Eine der angegebenen Nummern (z. B. Lieferant) existiert nicht.";
    if (has("incorrect") || has("data truncated") || has("out of range") || has("data too long"))
        return "Ein Wert hat ein ungültiges Format oder ist zu groß.";
    if (has("procedure") && (has("does not exist") || has("1305")))
        return "Eine benötigte Datenbank-Prozedur fehlt. Bitte prüfen lassen, ob das Datenbank-Setup vollständig auf dieser Datenbank eingerichtet wurde.";
    if (has("table") && (has("doesn't exist") || has("does not exist") || has("1146")))
        return "Eine benötigte Datenbanktabelle fehlt. Bitte Datenbank und Schema-Version prüfen lassen.";
    if (has("unknown column") || has("1054"))
        return "Die Datenbank hat eine andere Spaltenstruktur als die Anwendung erwartet. Bitte das Schema prüfen lassen.";
    if (has("no database selected"))
        return "Es ist keine Datenbank ausgewählt. Bitte den Datenbanknamen in config.ini prüfen lassen.";
    if (has("lost connection") || has("gone away") || has("can't connect"))
        return "Die Verbindung zur Datenbank wurde unterbrochen. Bitte erneut versuchen oder neu anmelden.";
    if (has("access denied") || has("command denied"))
        return "Dafür fehlt die Berechtigung.";

    QString message = "Die Buchung konnte nicht ausgeführt werden.";
    const QString detail = raw.simplified();
    if (!detail.isEmpty()) {
        message += "\nDatenbankmeldung: " + detail.left(240);
        if (detail.size() > 240)
            message += "...";
    }
    message += "\nBitte diese Meldung dem Administrator zeigen.";
    return message;
}

// Rows of "id – name" for completers.
inline QStringList loadIdLabels(const QSqlDatabase &db, const QString &sql)
{
    QStringList out;
    QSqlQuery q(db);
    if (q.exec(sql)) {
        while (q.next())
            out << QString("%1 %2 %3").arg(q.value(0).toString(), QString(QChar(0x2013)), q.value(1).toString());
    }
    return out;
}

inline void attachCompleter(QLineEdit *e, const QStringList &items)
{
    if (!e)
        return;
    QCompleter *c = e->completer();
    if (!c) {
        c = new QCompleter(e);
        c->setCaseSensitivity(Qt::CaseInsensitive);
        c->setFilterMode(Qt::MatchContains);
        c->setCompletionMode(QCompleter::PopupCompletion);
        c->setMaxVisibleItems(10);
        e->setCompleter(c);
    }
    QAbstractItemModel *old = c->model();
    c->setModel(new QStringListModel(items, c));
    if (old)
        old->deleteLater();
}

// Enter moves to the next editable field; Enter in the last field triggers the button.
inline void wireEnterKey(const QList<QLineEdit *> &edits, QPushButton *button)
{
    for (int i = 0; i < edits.size(); ++i) {
        QLineEdit *e = edits.at(i);
        if (!e)
            continue;
        QObject::connect(e, &QLineEdit::returnPressed, e, [edits, i, button]() {
            for (int j = i + 1; j < edits.size(); ++j) {
                if (edits.at(j) && !edits.at(j)->isReadOnly()) {
                    edits.at(j)->setFocus();
                    return;
                }
            }
            if (button)
                button->click();
        });
    }
}

inline void polishTable(QTableView *view)
{
    if (!view)
        return;
    view->setShowGrid(false);
    view->setAlternatingRowColors(true);
    view->verticalHeader()->setDefaultSectionSize(34);
    view->verticalHeader()->setVisible(false);
    view->horizontalHeader()->setHighlightSections(false);
    view->setFrameShape(QFrame::NoFrame);
}

// Remember column widths / sort order per table.
inline void saveHeaderState(QTableView *view, const QString &key)
{
    if (view && view->model())
        QSettings().setValue("tables/" + key, view->horizontalHeader()->saveState());
}

inline bool restoreHeaderState(QTableView *view, const QString &key)
{
    if (!view || !view->model())
        return false;
    const QByteArray state = QSettings().value("tables/" + key).toByteArray();
    const bool ok = !state.isEmpty() && view->horizontalHeader()->restoreState(state);
    view->setProperty("layoutRestored", ok);
    return ok;
}

// Turns a legacy form page (QHBoxLayout: [input group box | status group box]) into a
// clean vertical layout: fields on top, a compact status banner below.
inline void restructureFormPage(QWidget *page)
{
    if (!page || page->property("formRestructured").toBool())
        return;

    const QList<QGroupBox *> groups = page->findChildren<QGroupBox *>(QString(), Qt::FindDirectChildrenOnly);
    if (groups.size() != 2)
        return;
    page->setProperty("formRestructured", true);

    QGroupBox *form = groups.at(0);
    QGroupBox *status = groups.at(1);

    QLabel *result = nullptr;
    QLabel *icon = nullptr;
    for (QLabel *l : status->findChildren<QLabel *>()) {
        if (l->objectName().startsWith("icon_label"))
            icon = l;
        else if (l->objectName().startsWith("result_label"))
            result = l;
    }

    auto dropLayout = [](QWidget *w) {
        if (QLayout *old = w->layout()) {
            while (QLayoutItem *item = old->takeAt(0))
                delete item;
            delete old;
        }
    };

    // --- fields -------------------------------------------------------------------
    form->setTitle(QString());
    form->setFlat(true);
    if (form->layout()) {
        form->layout()->setContentsMargins(0, 0, 0, 0);
        form->layout()->setSpacing(4);
    }
    for (QGroupBox *box : form->findChildren<QGroupBox *>()) {
        if (!box->findChildren<QLineEdit *>(QString(), Qt::FindDirectChildrenOnly).isEmpty()) {
            box->setProperty("role", "field");
            if (box->layout())
                box->layout()->setContentsMargins(0, 0, 0, 0);
        }
    }
    for (QLabel *l : form->findChildren<QLabel *>(QString(), Qt::FindDirectChildrenOnly))
        l->setProperty("role", "fieldLabel");
    for (QPushButton *b : form->findChildren<QPushButton *>())
        b->setMinimumHeight(40);

    // --- status banner ---------------------------------------------------------------
    status->setTitle(QString());
    status->setFlat(true);
    if (result) {
        dropLayout(status);
        auto *h = new QHBoxLayout(status);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(10);
        if (icon) {
            icon->setFixedSize(22, 22);
            icon->setScaledContents(true);
            h->addWidget(icon);
        }
        result->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        result->setWordWrap(true);
        result->setMinimumHeight(40);
        result->setProperty("role", "status");
        h->addWidget(result, 1);
    }

    dropLayout(page);
    auto *v = new QVBoxLayout(page);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(14);
    v->addWidget(form);
    v->addWidget(status);
    v->addStretch();
}

} // namespace UiHelpers
