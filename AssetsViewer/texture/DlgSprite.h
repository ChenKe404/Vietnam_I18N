#ifndef DLGSPRITE_H
#define DLGSPRITE_H

#include "imgr.h"

#include <QDialog>
#include <QImage>

class QGraphicsRectItem;
class QGraphicsView;

class QGraphicsPixmapItem;
class QGraphicsScene;
class QPushButton;
class QSpinBox;

namespace Ui {
class DlgSprite;
}

class DlgSprite : public QDialog
{
    Q_OBJECT

public:
    explicit DlgSprite(QWidget *parent = nullptr);
    ~DlgSprite();

    void setSprite(const QImage &page, const imgr::sprite &sprite, const QColor &backdrop);
    imgr::sprite sprite() const;

private:
    void setupAspectLock(QPushButton *button, QSpinBox *width, QSpinBox *height, QSize *ratio);
    void applyPreview();
    double zoomOf(const QString &text) const;
    void placePixmap(QGraphicsView *view, QGraphicsScene *scene, QGraphicsPixmapItem *&item,
                     QGraphicsRectItem *&backdrop,
                     const QPixmap &pixmap, double zoom, Qt::TransformationMode mode);

    Ui::DlgSprite *ui;
    QImage m_page;
    QString m_name;
    QColor m_spriteBackdrop = Qt::black;
    bool m_filling = false;
    QSize m_showRatio;
    QSize m_rectRatio;
    QGraphicsScene *m_showScene = nullptr;
    QGraphicsScene *m_srcScene = nullptr;
    QGraphicsPixmapItem *m_showItem = nullptr;
    QGraphicsPixmapItem *m_srcItem = nullptr;
    QGraphicsRectItem *m_showBackdrop = nullptr;
    QGraphicsRectItem *m_srcBackdrop = nullptr;
};

#endif // DLGSPRITE_H
