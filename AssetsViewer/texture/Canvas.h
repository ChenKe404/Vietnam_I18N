#ifndef CANVAS_H
#define CANVAS_H

#include "imgf.h"

#include <vector>
#include <QImage>
#include <QTimer>

#include <QColor>
#include <QGraphicsView>
#include <QHash>

class QContextMenuEvent;
class QKeyEvent;
class QGraphicsPixmapItem;
class QGraphicsRectItem;
class QGraphicsPathItem;
class QGraphicsSimpleTextItem;
class QMenu;

using namespace imgf;
class Canvas : public QGraphicsView
{
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr);

    void setTexture(const QImage &image);
    void setSprites(const std::vector<imgf::sprite> &sprites);
    void refreshRects(const std::vector<imgf::sprite> &sprites);
    void selectSprite(int index);
    void setCoordsVisible(bool visible);
    void setTextureBackdrop(const QColor &color);
    QColor textureBackdrop() const;
    void setContextMenu(QMenu *menu);
    void setEditMode(bool enabled);
    bool editMode() const;
    void setEraserEnabled(bool enabled);
    void setEraserSize(int size);
    void exitSpriteEdit();
    QImage textureImage() const;
    QImage composedTexture() const;

signals:
    void spriteHovered(int index);
    void spriteActivated(int index);
    void spritePicked(int index);
    void spriteMoved(int index, int x, int y);
    void spriteResized(int index, int x, int y, int w, int h);
    void editFinished(const QImage &image);

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void scrollContentsBy(int dx, int dy) override;
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void leaveEvent(QEvent *event) override;

    friend class SpriteBox;
    friend class SpriteHandle;

private:
    struct Overlay {
        QGraphicsRectItem *box = nullptr;
        QGraphicsPixmapItem *patch = nullptr;
        QGraphicsSimpleTextItem *label = nullptr;
        QImage pixels;
        QPoint origin;
        QRect crop;
        bool moved = false;
    };

    bool clampMove(int index, QPointF *delta) const;
    void liftSprite(int index);
    void beginSpriteDrag(int index);
    void finishEdit();
    void flashStep();
    void enterSpriteEdit(int index);
    void clearSpriteEdit();
    void commitSpriteRect(int index);
    void syncSpriteHandles();
    bool clampResize(int index, const QRectF &next, QRectF *clamped) const;
    void applySpriteRect(int index, const QRectF &area);
    void beginHandleResize(int edge, const QPointF &scenePos);
    void moveHandleResize(const QPointF &scenePos);
    void endHandleResize();

    void placeLabel(const Overlay &overlay) const;
    void updateLabelVisibility();

    void syncBackdrop();
    void eraseTo(const QPointF &scenePos);
    void finishEraserStroke();
    void updateEraserPreview(const QPointF &scenePos);

    QGraphicsScene *m_scene = nullptr;
    QGraphicsRectItem *m_backdrop = nullptr;
    QGraphicsPixmapItem *m_texture = nullptr;
    QColor m_textureBackdrop = QColor(28, 30, 34);
    QHash<int, Overlay> m_overlays;
    qreal m_zoom = 1.0;
    bool m_showCoords = false;
    int m_hovered = -1;
    QMenu *m_menu = nullptr;
    bool m_editMode = false;
    bool m_eraserEnabled = false;
    bool m_erasing = false;
    int m_eraserSize = 4;
    QPoint m_eraserLast;
    QGraphicsRectItem *m_eraserPreview = nullptr;
    int m_spriteEdit = -1;
    QGraphicsPathItem *m_spriteShade = nullptr;
    QVector<QGraphicsRectItem *> m_spriteHandles;
    int m_resizeEdge = 0;
    QRectF m_resizeStart;
    QPointF m_resizeAnchor;
    int m_flashIndex = -1;
    int m_flashStep = 0;
    QTimer m_flashTimer;
    bool m_panning = false;
    QPoint m_panAnchor;
    QImage m_page;
};

#endif
