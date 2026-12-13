#ifndef MODELZONE_H
#define MODELZONE_H

#include "evo.h"

#include <QMenu>
#include <QWidget>

namespace Ui {
class ModelZone;
}

class ModelZone : public QWidget
{
    Q_OBJECT
public:
    explicit ModelZone(QWidget *parent = nullptr);
    ~ModelZone();

signals:
    void message(const QString &text);
    void titleChanged(const QString &title);

private:
    void openModel();
    void saveModel();
    void loadModel(const QString &path);

    Ui::ModelZone *ui;
    QMenu _menu;
    evo::file m_model;
};

#endif
