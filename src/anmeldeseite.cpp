#include "anmeldeseite.h"
#include "ui_anmeldeseite.h"

#include <QApplication>
#include <QCheckBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

Anmeldeseite::Anmeldeseite(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::Anmeldeseite)
{
    ui->setupUi(this);

    setWindowTitle("Produktionslager — Anmeldung");
    setFixedSize(460, 560);

    // Replace the designer layout by a centred login card
    if (QLayout *oldLayout = layout()) {
        QLayoutItem *item = nullptr;
        while ((item = oldLayout->takeAt(0)) != nullptr)
            delete item;
        delete oldLayout;
    }

    auto *outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(28, 28, 28, 28);
    outerLayout->setAlignment(Qt::AlignCenter);

    auto *card = new QFrame(this);
    card->setObjectName("loginCard");
    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(32, 32, 32, 28);
    cardLayout->setSpacing(8);

    auto *brandLbl = new QLabel("PRODUKTIONSLAGER", card);
    brandLbl->setObjectName("brandLbl");
    brandLbl->setAlignment(Qt::AlignCenter);
    auto *subLbl = new QLabel("Lager- und Bestandsverwaltung", card);
    subLbl->setObjectName("subLbl");
    subLbl->setAlignment(Qt::AlignCenter);
    cardLayout->addWidget(brandLbl);
    cardLayout->addWidget(subLbl);
    cardLayout->addSpacing(14);

    ui->label_4->hide();
    ui->label->hide();

    auto *pnrTitle = new QLabel("Personalnummer", card);
    pnrTitle->setProperty("role", "fieldLabel");
    ui->PersNr->setParent(card);
    ui->PersNr->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    ui->PersNr->setPlaceholderText("Personalnummer");

    auto *pwTitle = new QLabel("Passwort", card);
    pwTitle->setProperty("role", "fieldLabel");
    ui->passwort->setParent(card);
    ui->passwort->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    ui->passwort->setPlaceholderText("Passwort");
    ui->passwort->setEchoMode(QLineEdit::Password);
    ui->passwort->installEventFilter(this);

    m_capsLbl = new QLabel("Feststelltaste (Caps Lock) scheint aktiv zu sein.", card);
    m_capsLbl->setObjectName("capsLbl");
    m_capsLbl->hide();

    m_showPw = new QCheckBox("Passwort anzeigen", card);
    m_remember = new QCheckBox("Personalnummer merken", card);
    m_remember->setChecked(QSettings().value("login/remember", true).toBool());

    m_errorLbl = new QLabel(card);
    m_errorLbl->setObjectName("errorLbl");
    m_errorLbl->setWordWrap(true);
    m_errorLbl->hide();

    ui->anmelden->setParent(card);
    ui->anmelden->setText("Anmelden");
    ui->anmelden->setCursor(Qt::PointingHandCursor);
    ui->anmelden->setDefault(true);

    cardLayout->addWidget(pnrTitle);
    cardLayout->addWidget(ui->PersNr);
    cardLayout->addWidget(pwTitle);
    cardLayout->addWidget(ui->passwort);
    cardLayout->addWidget(m_capsLbl);
    cardLayout->addSpacing(4);
    cardLayout->addWidget(m_showPw);
    cardLayout->addWidget(m_remember);
    cardLayout->addSpacing(8);
    cardLayout->addWidget(m_errorLbl);
    cardLayout->addWidget(ui->anmelden);
    outerLayout->addWidget(card);

    setTabOrder(ui->PersNr, ui->passwort);
    setTabOrder(ui->passwort, m_showPw);
    setTabOrder(m_showPw, m_remember);
    setTabOrder(m_remember, ui->anmelden);

    clearInputs();

    connect(m_showPw, &QCheckBox::toggled, this, [this](bool on) {
        ui->passwort->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    connect(ui->anmelden, &QPushButton::clicked, this, &Anmeldeseite::Anmeldeseite_released);
    connect(ui->PersNr, &QLineEdit::returnPressed, this, [this]() { ui->passwort->setFocus(); });
    connect(ui->passwort, &QLineEdit::returnPressed, this, &Anmeldeseite::Anmeldeseite_released);
    connect(ui->PersNr, &QLineEdit::textChanged, this, [this]() { m_errorLbl->hide(); });
    connect(ui->passwort, &QLineEdit::textChanged, this, [this]() { m_errorLbl->hide(); });
}

void Anmeldeseite::clearInputs()
{
    ui->PersNr->clear();
    ui->passwort->clear();
    m_errorLbl->hide();
    m_capsLbl->hide();
    m_showPw->setChecked(false);

    const QString last = QSettings().value("login/lastPersonalNr").toString();
    if (m_remember->isChecked() && !last.isEmpty()) {
        ui->PersNr->setText(last);
        ui->passwort->setFocus();
    } else {
        ui->PersNr->setFocus();
    }
}

void Anmeldeseite::showError(const QString &message)
{
    m_errorLbl->setText(message);
    m_errorLbl->show();
    ui->passwort->clear();
    ui->passwort->setFocus();
}

void Anmeldeseite::rememberLogin(const QString &personalNr)
{
    QSettings s;
    s.setValue("login/remember", m_remember->isChecked());
    if (m_remember->isChecked())
        s.setValue("login/lastPersonalNr", personalNr);
    else
        s.remove("login/lastPersonalNr");
}

bool Anmeldeseite::eventFilter(QObject *obj, QEvent *event)
{
    // Caps-Lock heuristic: an upper-case letter typed without Shift (or lower-case with Shift)
    if (obj == ui->passwort && event->type() == QEvent::KeyPress) {
        auto *ke = static_cast<QKeyEvent *>(event);
        const QString t = ke->text();
        if (t.size() == 1 && t.at(0).isLetter()) {
            const bool shift = ke->modifiers().testFlag(Qt::ShiftModifier);
            const bool caps = (t.at(0).isUpper() && !shift) || (t.at(0).isLower() && shift);
            m_capsLbl->setVisible(caps);
        }
    }
    return QDialog::eventFilter(obj, event);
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
    if (result() != QDialog::Accepted)
        qApp->quit();
}

Anmeldeseite::~Anmeldeseite()
{
    delete ui;
}
