#ifndef ANMELDESEITE_H
#define ANMELDESEITE_H

#include <QCloseEvent>
#include <QDialog>
#include <QString>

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

protected:
    void closeEvent(QCloseEvent *event) override;

signals:
    void sende_anmelde_daten(const QString &kennnummer, const QString &pasw_hashed);

private slots:
    void Anmeldeseite_released();

private:
    Ui::Anmeldeseite *ui;
};

#endif // ANMELDESEITE_H
