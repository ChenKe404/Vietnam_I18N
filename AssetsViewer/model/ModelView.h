#ifndef MODELVIEW_H
#define MODELVIEW_H

#include "View3D.h"
#include "evo.h"

class ModelView : public View3D
{
    Q_OBJECT
public:
    explicit ModelView(QWidget *parent = nullptr);

    void setModel(const evo::file &model);
    void clearModel();

protected:
    void paintGL() override;

private:
    void frameModel();

    evo::file m_model;
};

#endif
