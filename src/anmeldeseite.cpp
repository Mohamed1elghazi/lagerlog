#include "anmeldeseite.h"
#include "ui_anmeldeseite.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

Anmeldeseite::Anmeldeseite(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Anmeldeseite)
{
    ui->setupUi(this);

    setWindowTitle("Produktionslager — Anmeldung");
    setFixedSize(440, 420);

    // Bestehendes Layout sicher entfernen und moderne Login-Karte aufbauen
    if (QLayout *oldLayout = layout()) {
        QLayoutItem *item = nullptr;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item;
        }
        delete oldLayout;
    }

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(32, 32, 32, 32);
    outerLayout->setAlignment(Qt::AlignCenter);

    auto *card = new QFrame(this);
    card->setObjectName("loginCard");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(28, 28, 28, 28);
    cardLayout->setSpacing(14);

    auto *brandLbl = new QLabel("PRODUKTIONSLAGER", card);
    brandLbl->setObjectName("brandLbl");
    brandLbl->setAlignment(Qt::AlignCenter);

    auto *subLbl = new QLabel("Enterprise Resource & Warehouse System", card);
    subLbl->setObjectName("subLbl");
    subLbl->setAlignment(Qt::AlignCenter);

    cardLayout->addWidget(brandLbl);
    cardLayout->addWidget(subLbl);
    cardLayout->addSpacing(8);

    // Alte Designer-Labels ausblenden, die Inputs in saubere Zeilen setzen
    ui->label_4->hide();
    ui->label->hide();

    auto *pnrTitle = new QLabel("Personalnummer", card);
    pnrTitle->setObjectName("fieldLabel");
    ui->PersNr->setParent(card);
    ui->PersNr->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    ui->PersNr->setPlaceholderText("z. B. 1 (Admin), 2 (Lager), 3 (Kaufleute)");

    auto *pwTitle = new QLabel("Passwort", card);
    pwTitle->setObjectName("fieldLabel");
    ui->passwort->setParent(card);
    ui->passwort->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    ui->passwort->setPlaceholderText("Passwort eingeben");
    ui->passwort->setEchoMode(QLineEdit::Password);

    ui->anmelden->setParent(card);
    ui->anmelden->setText("Anmelden");
    ui->anmelden->setCursor(Qt::PointingHandCursor);

    cardLayout->addWidget(pnrTitle);
    cardLayout->addWidget(ui->PersNr);
    cardLayout->addWidget(pwTitle);
    cardLayout->addWidget(ui->passwort);
    cardLayout->addSpacing(6);
    cardLayout->addWidget(ui->anmelden);

    outerLayout->addWidget(card);

    clearInputs();

    connect(ui->anmelden, &QPushButton::clicked, this, &Anmeldeseite::Anmeldeseite_released);
    connect(ui->PersNr, &QLineEdit::returnPressed, this, [this]() { ui->passwort->setFocus(); });
    connect(ui->passwort, &QLineEdit::returnPressed, this, &Anmeldeseite::Anmeldeseite_released);

    setStyleSheet(R"(
        QDialog {
            background-color: #0f172a;
            font-family: "Segoe UI", Arial, sans-serif;
            border-image: none;
        }
        QFrame#loginCard {
            background-color: #1e293b;
            border: 1px solid #334155;
            border-radius: 14px;
            border-image: none;
        }
        QLabel#brandLbl {
            color: #ffffff;
            font-size: 15pt;
            font-weight: 700;
            letter-spacing: 1px;
            background: transparent;
            border-image: none;
        }
        QLabel#subLbl {
            color: #94a3b8;
            font-size: 9pt;
            background: transparent;
            border-image: none;
        }
        QLabel#fieldLabel {
            color: #cbd5e1;
            font-size: 9.5pt;
            font-weight: 600;
            background: transparent;
            border-image: none;
        }
        QLineEdit {
            background-color: #0f172a;
            color: #f8fafc;
            border: 1px solid #475569;
            border-radius: 8px;
            padding: 9px 12px;
            font-size: 10pt;
            min-height: 22px;
            border-image: none;
        }
        QLineEdit:focus {
            border: 2px solid #2563eb;
        }
        QPushButton#anmelden {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 11px 16px;
            font-size: 10.5pt;
            font-weight: 700;
            border-image: none;
        }
        QPushButton#anmelden:hover {
            background-color: #1d4ed8;
        }
        QPushButton#anmelden:pressed {
            background-color: #1e40af;
        }
    )");
}

void Anmeldeseite::clearInputs()
{
    ui->PersNr->clear();
    ui->passwort->clear();
    ui->PersNr->setFocus();
}

void Anmeldeseite::Anmeldeseite_released()
{
    const QString personalNr = ui->PersNr->text().trimmed();
    const QString plainPassword = ui->passwort->text();
    emit sende_anmelde_daten(personalNr, plainPassword);
}

void Anmeldeseite::closeEvent(QCloseEvent *event)
{
    event->accept();
    if (result() != QDialog::Accepted) {
        qApp->quit();
    }
}

Anmeldeseite::~Anmeldeseite()
{
    delete ui;
}
