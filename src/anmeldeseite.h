#ifndef ANMELDESEITE_H
#define ANMELDESEITE_H

#include <QCloseEvent>
#include <QDialog>
#include <QString>

class QCheckBox;
class QLabel;

namespace Ui {
class Anmeldeseite;
}

class Anmeldeseite : public QDialog
{
    Q_OBJECT

public:
    explicit Anmeldeseite(QWidget *parent = nullptr);
    ~Anmeldeseite() override;

    void clearInputs();
    void showError(const QString &message);
    // Stores the personnel number for the next start (only if "merken" is checked).
    void rememberLogin(const QString &personalNr);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

signals:
    void sende_anmelde_daten(const QString &kennnummer, const QString &pasw_hashed);

private slots:
    void Anmeldeseite_released();

private:
    Ui::Anmeldeseite *ui;
    QLabel *m_errorLbl = nullptr;
    QLabel *m_capsLbl = nullptr;
    QCheckBox *m_showPw = nullptr;
    QCheckBox *m_remember = nullptr;
};

#endif // ANMELDESEITE_H
