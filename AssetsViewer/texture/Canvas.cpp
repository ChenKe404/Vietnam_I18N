#include "Canvas.h"

#include <QContextMenuEvent>
#include <QGraphicsPathItem>
#include <QGraphicsPixmapItem>
#include <QCursor>
#include <QKeyEvent>
#include <QMenu>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSimpleTextItem>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QScrollBar>
#include <QStyleOptionGraphicsItem>
#include <algorithm>
#include <cmath>
#include <QResizeEvent>
#include <QWheelEvent>
#include "util.hpp"

namespace {
const QColor kFrame(255, 236, 150);
const QColor kEditFrame(255, 64, 64);
const QColor kFocusFrame(80, 180, 255);
const QColor kLabel(255, 248, 210);
const qreal kHandleScene = 7.0;

enum HandleEdge {
    EdgeNone = 0,
    EdgeLeft = 1,
    EdgeRight = 2,
    EdgeTop = 4,
    EdgeBottom = 8,
};

Qt::CursorShape cursorForEdge(int edge)
{
    switch (edge) {
    case EdgeLeft:
    case EdgeRight:
        return Qt::SizeHorCursor;
    case EdgeTop:
    case EdgeBottom:
        return Qt::SizeVerCursor;
    case EdgeLeft | EdgeTop:
    case EdgeRight | EdgeBottom:
        return Qt::SizeFDiagCursor;
    case EdgeRight | EdgeTop:
    case EdgeLeft | EdgeBottom:
        return Qt::SizeBDiagCursor;
    default:
        return Qt::ArrowCursor;
    }
}
}

class SpriteHandle : public QGraphicsRectItem
{
public:
    SpriteHandle(int edge, Canvas *canvas)
        : m_edge(edge)
        , m_canvas(canvas)
    {
        setAcceptHoverEvents(true);
        setAcceptedMouseButtons(Qt::LeftButton);
        setZValue(5);
        setPen(Qt::NoPen);
        setBrush(Qt::white);
        setCursor(cursorForEdge(edge));
    }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override
    {
        setCursor(cursorForEdge(m_edge));
        QGraphicsRectItem::hoverEnterEvent(event);
    }

    void mousePressEvent(QGraphicsSceneMouseEvent *event) override
    {
        if (event->button() != Qt::LeftButton) {
            QGraphicsRectItem::mousePressEvent(event);
            return;
        }
        m_canvas->beginHandleResize(m_edge, event->scenePos());
        event->accept();
    }

    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override
    {
        m_canvas->moveHandleResize(event->scenePos());
        event->accept();
    }

    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override
    {
        m_canvas->endHandleResize();
        event->accept();
    }

private:
    int m_edge = EdgeNone;
    Canvas *m_canvas = nullptr;
};

class SpriteBox : public QGraphicsRectItem
{
public:
    SpriteBox(int index, Canvas *canvas)
        : m_index(index)
        , m_canvas(canvas)
    {
        setAcceptHoverEvents(true);
    }

    static QRectF frameRect(const QRectF &sprite)
    {
        // drawRect strokes inside the given rect. Expand by one texture pixel
        // so the 1px frame sits just outside the sprite texels.
        return sprite;//.adjusted(-1, -1, 1, 1);
    }

    QRectF boundingRect() const override
    {
        return frameRect(rect());//.adjusted(-1, -1, 1, 1);
    }

    QPainterPath shape() const override
    {
        QPainterPath path;
        path.addRect(frameRect(rect()));
        return path;
    }

    void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        const QRectF frame = frameRect(rect());
        QPen outline = pen();
        outline.setCosmetic(true);
        outline.setWidth(1);
        outline.setJoinStyle(Qt::MiterJoin);
        painter->setPen(outline);
        painter->setBrush(brush());
        painter->drawRect(frame);
    }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent *event) override
    {
        if (m_canvas->m_spriteEdit != m_index)
            setBrush(QColor(255, 255, 255, 77));
        setCursor(m_canvas->m_spriteEdit == m_index
                      ? Qt::SizeAllCursor
                      : (m_canvas->m_editMode && m_canvas->m_spriteEdit < 0
                             ? Qt::DragMoveCursor
                             : Qt::PointingHandCursor));
        m_canvas->m_hovered = m_index;
        m_canvas->updateLabelVisibility();
        emit m_canvas->spriteHovered(m_index);
        QGraphicsRectItem::hoverEnterEvent(event);
    }

    void hoverLeaveEvent(QGraphicsSceneHoverEvent *event) override
    {
        if (m_canvas->m_spriteEdit != m_index)
            setBrush(Qt::NoBrush);
        unsetCursor();
        if (m_canvas->m_hovered == m_index)
            m_canvas->m_hovered = -1;
        m_canvas->updateLabelVisibility();
        emit m_canvas->spriteHovered(-1);
        QGraphicsRectItem::hoverLeaveEvent(event);
    }

    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event) override
    {
        if (m_canvas->m_editMode) {
            m_canvas->enterSpriteEdit(m_index);
            event->accept();
            return;
        }
        emit m_canvas->spriteActivated(m_index);
        event->accept();
    }

    void mousePressEvent(QGraphicsSceneMouseEvent *event) override
    {
        if (m_canvas->m_editMode && event->button() == Qt::LeftButton
            && m_canvas->m_spriteEdit < 0
            && (event->modifiers() & Qt::ControlModifier)) {
            m_canvas->beginSpriteDrag(m_index);
            m_press = rect().topLeft();
            m_dragging = true;
            setCursor(Qt::DragMoveCursor);
            event->accept();
            return;
        }
        if (!m_canvas->m_editMode && event->button() == Qt::LeftButton)
            emit m_canvas->spritePicked(m_index);
        if (m_canvas->m_spriteEdit == m_index && event->button() == Qt::LeftButton) {
            m_press = rect().topLeft();
            m_dragging = true;
            setCursor(Qt::SizeAllCursor);
            event->accept();
            return;
        }
        QGraphicsRectItem::mousePressEvent(event);
    }

    void mouseMoveEvent(QGraphicsSceneMouseEvent *event) override
    {
        if (m_dragging) {
            QPointF delta = event->scenePos() - event->buttonDownScenePos(Qt::LeftButton);
            delta.setX(std::lround(delta.x()));
            delta.setY(std::lround(delta.y()));
            if (m_canvas->m_spriteEdit == m_index) {
                const int pageW = m_canvas->m_page.isNull() ? 65535 : m_canvas->m_page.width();
                const int pageH = m_canvas->m_page.isNull() ? 65535 : m_canvas->m_page.height();
                const int w = std::max(1, static_cast<int>(rect().width()));
                const int h = std::max(1, static_cast<int>(rect().height()));
                const int x = std::clamp(static_cast<int>(std::lround(m_press.x() + delta.x())), 0, std::max(0, pageW - w));
                const int y = std::clamp(static_cast<int>(std::lround(m_press.y() + delta.y())), 0, std::max(0, pageH - h));
                m_canvas->applySpriteRect(m_index, QRectF(x, y, w, h));
            } else {
                m_canvas->clampMove(m_index, &delta);
                m_canvas->applySpriteRect(m_index, QRectF(m_press + delta, rect().size()));
            }
            event->accept();
            return;
        }
        QGraphicsRectItem::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override
    {
        if (m_dragging) {
            m_dragging = false;
            setCursor(Qt::DragMoveCursor);
            const QRectF area = rect();
            emit m_canvas->spriteResized(m_index,
                                         static_cast<int>(area.x()), static_cast<int>(area.y()),
                                         std::max(1, static_cast<int>(area.width())),
                                         std::max(1, static_cast<int>(area.height())));
            event->accept();
            return;
        }
        QGraphicsRectItem::mouseReleaseEvent(event);
    }

private:
    int m_index = -1;
    Canvas *m_canvas = nullptr;
    bool m_dragging = false;
    QPointF m_press;
};

Canvas::Canvas(QWidget *parent)
    : QGraphicsView(parent)
    , m_scene(new QGraphicsScene(this))
{
    setScene(m_scene);
    setBackgroundBrush(QColor(28, 30, 34));
    setDragMode(QGraphicsView::NoDrag);
    setTransformationAnchor(QGraphicsView::NoAnchor);
    setResizeAnchor(QGraphicsView::NoAnchor);
    setRenderHint(QPainter::Antialiasing, false);
    setRenderHint(QPainter::SmoothPixmapTransform, false);
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    m_flashTimer.setInterval(50);
    connect(&m_flashTimer, &QTimer::timeout, this, &Canvas::flashStep);
}

void Canvas::setTexture(const QImage &image)
{
    finishEraserStroke();
    if (m_spriteEdit >= 0)
        clearSpriteEdit();
    if (m_editMode)
        finishEdit();
    m_page = image.convertToFormat(QImage::Format_RGBA8888);
    const QPixmap pixmap = QPixmap::fromImage(m_page);
    if (!m_texture)
        m_texture = m_scene->addPixmap(pixmap);
    else
        m_texture->setPixmap(pixmap);
    m_texture->setPos(0, 0);
    m_texture->setOffset(0, 0);
    m_texture->setTransformationMode(Qt::FastTransformation);
    m_texture->setZValue(1);
    syncBackdrop();
    m_scene->setSceneRect(pixmap.rect().adjusted(-40, -40, 80, 40));
    setSceneRect(m_scene->sceneRect());
}

void Canvas::setTextureBackdrop(const QColor &color)
{
    m_textureBackdrop = color;
    syncBackdrop();
}

QColor Canvas::textureBackdrop() const
{
    return m_textureBackdrop;
}

void Canvas::syncBackdrop()
{
    if (!m_texture)
        return;
    const QRectF area = m_texture->boundingRect();
    if (!m_backdrop) {
        m_backdrop = m_scene->addRect(area, Qt::NoPen, m_textureBackdrop);
        m_backdrop->setZValue(0);
        m_backdrop->setAcceptedMouseButtons(Qt::NoButton);
        return;
    }
    m_backdrop->setRect(area);
    m_backdrop->setBrush(m_textureBackdrop);
}

void Canvas::setSprites(const std::vector<imgf::sprite> &sprites)
{
    if (m_spriteEdit >= 0)
        clearSpriteEdit();
    if (m_editMode)
        finishEdit();
    for (const Overlay &overlay : std::as_const(m_overlays)) {
        delete overlay.patch;
        delete overlay.box;
        delete overlay.label;
    }
    m_overlays.clear();
    for (const imgf::sprite &sprite : sprites) {
        auto *box = new SpriteBox(sprite.index, this);
        box->setRect(QRectF(sprite.x, sprite.y, std::max<int>(1, sprite.w), std::max<int>(1, sprite.h)));
        m_scene->addItem(box);
        QPen pen(m_editMode ? kEditFrame : kFrame, 1);
        pen.setCosmetic(true);
        box->setPen(pen);
        box->setBrush(Qt::NoBrush);
        box->setZValue(2);

        auto *label = m_scene->addSimpleText(qLit("%1,%2,%3,%4")
                                                  .arg(sprite.x).arg(sprite.y).arg(sprite.w).arg(sprite.h));
        label->setBrush(kLabel);
        label->setFont(QFont(qLit("Consolas"), 9));
        label->setFlag(QGraphicsItem::ItemIgnoresTransformations, true);
        label->setZValue(3);
        label->setVisible(false);
        const QRect crop(sprite.x, sprite.y, std::max<int>(1, sprite.w), std::max<int>(1, sprite.h));
        m_overlays.insert(sprite.index, {box, nullptr, label, {}, crop.topLeft(), crop, false});
        placeLabel(m_overlays.value(sprite.index));
    }
    updateLabelVisibility();
}

void Canvas::refreshRects(const std::vector<imgf::sprite> &sprites)
{
    for (const imgf::sprite &sprite : sprites) {
        auto it = m_overlays.find(sprite.index);
        if (it == m_overlays.end())
            continue;
        const QRect crop(sprite.x, sprite.y, std::max<int>(1, sprite.w), std::max<int>(1, sprite.h));
        it->box->setRect(QRectF(crop));
        it->origin = crop.topLeft();
        it->crop = crop;
        it->label->setText(qLit("%1,%2,%3,%4").arg(sprite.x).arg(sprite.y).arg(sprite.w).arg(sprite.h));
        placeLabel(*it);
    }
}

void Canvas::setCoordsVisible(bool visible)
{
    m_showCoords = visible;
    updateLabelVisibility();
}

void Canvas::placeLabel(const Overlay &overlay) const
{
    if (!overlay.box || !overlay.label)
        return;
    const QRectF frame = overlay.box->rect().adjusted(-1, -1, 1, 1);
    const int gap = static_cast<int>(overlay.label->boundingRect().height()) + 2;
    const QPointF origin = mapToScene(QPoint(0, 0));
    const QPointF shifted = mapToScene(QPoint(0, -gap));
    overlay.label->setPos(frame.topLeft() + (shifted - origin));
}

void Canvas::updateLabelVisibility()
{
    for (auto it = m_overlays.cbegin(); it != m_overlays.cend(); ++it) {
        const bool show = m_showCoords || it.key() == m_hovered;
        it->label->setVisible(show);
        if (show)
            placeLabel(*it);
    }
}

void Canvas::selectSprite(int index)
{
    const auto it = m_overlays.constFind(index);
    if (it == m_overlays.constEnd())
        return;
    centerOn(it->box);
    m_flashIndex = index;
    m_flashStep = 0;
    it->box->setBrush(QColor(255, 255, 255, 77));
    m_flashTimer.start();
}

void Canvas::flashStep()
{
    const auto it = m_overlays.find(m_flashIndex);
    if (it == m_overlays.end()) {
        m_flashTimer.stop();
        m_flashIndex = -1;
        return;
    }
    ++m_flashStep;
    const bool lit = (m_flashStep % 2) == 0;
    it->box->setBrush(lit ? QColor(255, 255, 255, 77) : Qt::NoBrush);
    if (m_flashStep >= 4) {
        m_flashTimer.stop();
        if (m_hovered != m_flashIndex)
            it->box->setBrush(Qt::NoBrush);
        m_flashIndex = -1;
    }
}

void Canvas::setEditMode(bool enabled)
{
    if (m_editMode == enabled)
        return;
    if (!enabled) {
        setEraserEnabled(false);
        clearSpriteEdit();
        finishEdit();
        m_editMode = false;
    } else {
        m_editMode = enabled;
    }
    setDragMode(QGraphicsView::NoDrag);
    unsetCursor();
    const QColor frame = m_editMode ? kEditFrame : kFrame;
    for (Overlay &overlay : m_overlays) {
        overlay.box->unsetCursor();
        QPen pen = overlay.box->pen();
        pen.setColor(frame);
        overlay.box->setPen(pen);
    }
}

bool Canvas::editMode() const
{
    return m_editMode;
}

void Canvas::setEraserEnabled(bool enabled)
{
    finishEraserStroke();
    m_eraserEnabled = enabled && m_editMode;
    if (m_eraserEnabled) {
        clearSpriteEdit();
        finishEdit();
        viewport()->setCursor(Qt::CrossCursor);
    } else {
        viewport()->unsetCursor();
    }
    if (m_eraserPreview)
        m_eraserPreview->setVisible(false);
}

void Canvas::setEraserSize(int size)
{
    if (size != 4 && size != 8 && size != 16 && size != 32)
        return;
    m_eraserSize = size;
    if (m_eraserEnabled)
        updateEraserPreview(mapToScene(viewport()->mapFromGlobal(QCursor::pos())));
}

void Canvas::updateEraserPreview(const QPointF &scenePos)
{
    if (!m_eraserPreview) {
        QPen pen(Qt::white, 1);
        pen.setCosmetic(true);
        m_eraserPreview = m_scene->addRect(QRectF(), pen, Qt::NoBrush);
        m_eraserPreview->setZValue(10);
        m_eraserPreview->setAcceptedMouseButtons(Qt::NoButton);
    }
    const QPoint center(static_cast<int>(std::floor(scenePos.x())),
                        static_cast<int>(std::floor(scenePos.y())));
    m_eraserPreview->setRect(QRect(center - QPoint(m_eraserSize / 2, m_eraserSize / 2),
                                  QSize(m_eraserSize, m_eraserSize)));
    m_eraserPreview->setVisible(m_eraserEnabled && m_page.rect().contains(center));
}

void Canvas::eraseTo(const QPointF &scenePos)
{
    if (!m_editMode || !m_eraserEnabled || m_page.isNull())
        return;
    const QPoint next(static_cast<int>(std::floor(scenePos.x())),
                      static_cast<int>(std::floor(scenePos.y())));
    const QPoint from = m_erasing ? m_eraserLast : next;
    const QPoint delta = next - from;
    const int steps = std::max(1, std::max(std::abs(delta.x()), std::abs(delta.y())));
    {
        QPainter painter(&m_page);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        // Stamp along the whole segment so fast drags leave no gaps.
        for (int i = 0; i <= steps; ++i) {
            const QPoint center = from + QPoint(std::lround(delta.x() * double(i) / steps),
                                                 std::lround(delta.y() * double(i) / steps));
            painter.fillRect(QRect(center - QPoint(m_eraserSize / 2, m_eraserSize / 2),
                                   QSize(m_eraserSize, m_eraserSize)), Qt::transparent);
        }
    }
    m_eraserLast = next;
    m_erasing = true;
    if (m_texture)
        m_texture->setPixmap(QPixmap::fromImage(m_page));
}

void Canvas::finishEraserStroke()
{
    if (!m_erasing)
        return;
    m_erasing = false;
    emit editFinished(m_page);
}

QImage Canvas::textureImage() const
{
    return m_page;
}

QImage Canvas::composedTexture() const
{
    QImage page = m_page;
    if (page.isNull())
        return page;
    QPainter painter(&page);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    for (const Overlay &overlay : m_overlays) {
        if (!overlay.patch || overlay.pixels.isNull())
            continue;
        painter.drawImage(overlay.box->rect().topLeft(), overlay.pixels);
    }
    return page;
}

bool Canvas::clampMove(int index, QPointF *delta) const
{
    const auto it = m_overlays.constFind(index);
    if (it == m_overlays.constEnd() || m_page.isNull() || !delta)
        return false;
    const QSize size = it->box->rect().size().toSize();
    const int maxX = std::max(0, m_page.width() - size.width());
    const int maxY = std::max(0, m_page.height() - size.height());
    const int x = std::clamp(static_cast<int>(std::lround(it->origin.x() + delta->x())), 0, maxX);
    const int y = std::clamp(static_cast<int>(std::lround(it->origin.y() + delta->y())), 0, maxY);
    delta->setX(x - it->origin.x());
    delta->setY(y - it->origin.y());
    const QPoint next(x, y);
    if (it->patch)
        it->patch->setPos(next);
    Overlay &overlay = const_cast<Overlay &>(*it);
    overlay.moved = next != it->origin;
    const QRect area(next, size);
    overlay.label->setText(qLit("%1,%2,%3,%4")
                               .arg(area.x()).arg(area.y()).arg(area.width()).arg(area.height()));
    return true;
}

void Canvas::liftSprite(int index)
{
    auto it = m_overlays.find(index);
    if (it == m_overlays.end() || m_page.isNull() || it->patch)
        return;
    const QRect area = it->box->rect().toRect().intersected(m_page.rect());
    if (area.isEmpty())
        return;
    it->pixels = m_page.copy(area);
    it->origin = area.topLeft();
    it->crop = area;
    QPainter painter(&m_page);
    painter.setCompositionMode(QPainter::CompositionMode_Source);
    painter.fillRect(area, Qt::transparent);
    if (m_texture)
        m_texture->setPixmap(QPixmap::fromImage(m_page));
    it->patch = m_scene->addPixmap(QPixmap::fromImage(it->pixels));
    it->patch->setPos(area.topLeft());
    it->patch->setZValue(1.5);
    it->patch->setTransformationMode(Qt::FastTransformation);
    it->patch->setAcceptedMouseButtons(Qt::NoButton);
}

void Canvas::beginSpriteDrag(int index)
{
    liftSprite(index);
    auto it = m_overlays.find(index);
    if (it == m_overlays.end())
        return;
    const QPoint pos = it->box->rect().topLeft().toPoint();
    it->origin = pos;
    if (it->patch)
        it->patch->setPos(pos);
}

void Canvas::finishEdit()
{
    if (m_page.isNull())
        return;
    bool changed = false;
    for (Overlay &overlay : m_overlays) {
        if (overlay.pixels.isNull())
            continue;
        const QRect dest = overlay.box->rect().toRect();
        QPainter painter(&m_page);
        painter.setCompositionMode(QPainter::CompositionMode_Source);
        painter.drawImage(dest.topLeft(), overlay.pixels);
        changed = true;
        overlay.origin = dest.topLeft();
        overlay.crop = dest;
        overlay.moved = false;
        if (overlay.patch) {
            delete overlay.patch;
            overlay.patch = nullptr;
        }
        overlay.pixels = {};
    }
    if (changed && m_texture)
        m_texture->setPixmap(QPixmap::fromImage(m_page));
    if (changed)
        emit editFinished(m_page);
}

void Canvas::mousePressEvent(QMouseEvent *event)
{
    if (m_eraserEnabled && m_editMode && event->button() == Qt::LeftButton) {
        eraseTo(mapToScene(event->pos()));
        event->accept();
        return;
    }
    if (m_spriteEdit >= 0 && event->button() == Qt::LeftButton) {
        const QGraphicsItem *item = itemAt(event->pos());
        bool onEdit = false;
        while (item) {
            if (item == m_overlays.value(m_spriteEdit).box) {
                onEdit = true;
                break;
            }
            for (QGraphicsRectItem *handle : m_spriteHandles) {
                if (item == handle) {
                    onEdit = true;
                    break;
                }
            }
            if (onEdit)
                break;
            item = item->parentItem();
        }
        if (!onEdit) {
            clearSpriteEdit();
            event->accept();
            return;
        }
    }
    if (event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_panAnchor = event->pos();
        viewport()->setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    QGraphicsView::mousePressEvent(event);
}

void Canvas::mouseMoveEvent(QMouseEvent *event)
{
    if (m_panning) {
        const QPoint delta = event->pos() - m_panAnchor;
        m_panAnchor = event->pos();
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() - delta.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() - delta.y());
        event->accept();
        return;
    }
    if (m_eraserEnabled && m_editMode) {
        updateEraserPreview(mapToScene(event->pos()));
        if (m_erasing && (event->buttons() & Qt::LeftButton))
            eraseTo(mapToScene(event->pos()));
        event->accept();
        return;
    }
    QGraphicsView::mouseMoveEvent(event);
}

void Canvas::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_erasing && event->button() == Qt::LeftButton) {
        eraseTo(mapToScene(event->pos()));
        finishEraserStroke();
        event->accept();
        return;
    }
    if (event->button() == Qt::MiddleButton && m_panning) {
        m_panning = false;
        if (m_eraserEnabled)
            viewport()->setCursor(Qt::CrossCursor);
        else
            viewport()->unsetCursor();
        event->accept();
        return;
    }
    QGraphicsView::mouseReleaseEvent(event);
}

void Canvas::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (m_eraserEnabled && m_editMode && event->button() == Qt::LeftButton) {
        eraseTo(mapToScene(event->pos()));
        event->accept();
        return;
    }
    if (m_editMode) {
        if (event->button() == Qt::LeftButton) {
            const QGraphicsItem *item = itemAt(event->pos());
            while (item && item->type() != QGraphicsRectItem::Type)
                item = item->parentItem();
            if (item && item != m_backdrop && item != m_spriteShade) {
                for (auto it = m_overlays.cbegin(); it != m_overlays.cend(); ++it) {
                    if (it->box == item) {
                        enterSpriteEdit(it.key());
                        event->accept();
                        return;
                    }
                }
            }
        }
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) {
        const QGraphicsItem *item = itemAt(event->pos());
        while (item && item->type() != QGraphicsRectItem::Type)
            item = item->parentItem();
        if (item && item != m_backdrop) {
            for (auto it = m_overlays.cbegin(); it != m_overlays.cend(); ++it) {
                if (it->box == item) {
                    emit spriteActivated(it.key());
                    event->accept();
                    return;
                }
            }
        }
    }
    QGraphicsView::mouseDoubleClickEvent(event);
}

void Canvas::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape && m_spriteEdit >= 0) {
        clearSpriteEdit();
        event->accept();
        return;
    }
    QGraphicsView::keyPressEvent(event);
}

void Canvas::enterSpriteEdit(int index)
{
    if (!m_editMode || !m_overlays.contains(index))
        return;
    if (m_spriteEdit == index)
        return;
    clearSpriteEdit();
    // The first press of a double click may already have lifted the sprite.
    // Restore floating pixels before editing only the sprite bounds.
    finishEdit();
    m_spriteEdit = index;
    const Overlay &overlay = m_overlays.value(index);
    overlay.box->setBrush(Qt::NoBrush);
    overlay.box->setCursor(Qt::SizeAllCursor);
    QPen pen = overlay.box->pen();
    pen.setColor(kFocusFrame);
    pen.setCosmetic(true);
    pen.setWidth(2);
    overlay.box->setPen(pen);
    overlay.box->setZValue(4);

    if (!m_spriteShade) {
        m_spriteShade = m_scene->addPath(QPainterPath(), QPen(Qt::NoPen), QColor(0, 0, 0, 110));
        m_spriteShade->setZValue(3.5);
        m_spriteShade->setAcceptedMouseButtons(Qt::NoButton);
    }
    m_spriteShade->setVisible(true);

    if (m_spriteHandles.isEmpty()) {
        const int edges[] = {
            EdgeLeft | EdgeTop, EdgeRight | EdgeTop, EdgeLeft | EdgeBottom, EdgeRight | EdgeBottom,
            EdgeLeft, EdgeRight, EdgeTop, EdgeBottom,
        };
        for (int edge : edges)
            m_spriteHandles.append(new SpriteHandle(edge, this));
        for (QGraphicsRectItem *handle : m_spriteHandles)
            m_scene->addItem(handle);
    }
    for (QGraphicsRectItem *handle : m_spriteHandles)
        handle->setVisible(true);
    syncSpriteHandles();
    setFocus();
}

void Canvas::clearSpriteEdit()
{
    m_resizeEdge = 0;
    const int leaving = m_spriteEdit;
    if (leaving >= 0)
        commitSpriteRect(leaving);
    if (leaving >= 0) {
        const auto it = m_overlays.find(leaving);
        if (it != m_overlays.end() && it->box) {
            it->box->setZValue(2);
            it->box->unsetCursor();
            QPen pen = it->box->pen();
            pen.setColor(m_editMode ? kEditFrame : kFrame);
            pen.setWidth(1);
            it->box->setPen(pen);
        }
    }
    m_spriteEdit = -1;
    if (m_spriteShade)
        m_spriteShade->setVisible(false);
    for (QGraphicsRectItem *handle : m_spriteHandles)
        handle->setVisible(false);
}

void Canvas::exitSpriteEdit()
{
    clearSpriteEdit();
}

void Canvas::commitSpriteRect(int index)
{
    auto it = m_overlays.find(index);
    if (it == m_overlays.end() || !it->box || m_page.isNull())
        return;
    // Single-sprite editing changes atlas bounds, not the underlying texels.
    const QRect asked = it->box->rect().toRect();
    it->crop = asked;
    it->origin = asked.topLeft();
    it->moved = false;
}

void Canvas::syncSpriteHandles()
{
    const auto it = m_overlays.constFind(m_spriteEdit);
    if (it == m_overlays.constEnd() || !it->box)
        return;
    const QRectF frame = it->box->rect();
    if (m_spriteShade && m_texture) {
        const QRectF page = m_texture->sceneBoundingRect().adjusted(-400, -400, 400, 400);
        QPainterPath shade;
        shade.addRect(page);
        shade.addRect(frame);
        m_spriteShade->setPath(shade);
    }
    const qreal scale = std::max(transform().m11(), 0.05);
    const qreal span = kHandleScene / scale;
    const QPointF spots[] = {
        frame.topLeft(), frame.topRight(), frame.bottomLeft(), frame.bottomRight(),
        QPointF(frame.left(), frame.center().y()),
        QPointF(frame.right(), frame.center().y()),
        QPointF(frame.center().x(), frame.top()),
        QPointF(frame.center().x(), frame.bottom()),
    };
    for (int i = 0; i < m_spriteHandles.size() && i < 8; ++i) {
        QGraphicsRectItem *handle = m_spriteHandles.at(i);
        handle->setPos(0, 0);
        handle->setRect(QRectF(spots[i].x() - span * 0.5, spots[i].y() - span * 0.5, span, span));
    }
}

bool Canvas::clampResize(int index, const QRectF &next, QRectF *clamped) const
{
    if (!clamped)
        return false;
    const int pageW = m_page.isNull() ? 65535 : m_page.width();
    const int pageH = m_page.isNull() ? 65535 : m_page.height();
    int x = static_cast<int>(std::lround(next.x()));
    int y = static_cast<int>(std::lround(next.y()));
    int w = std::max(1, static_cast<int>(std::lround(next.width())));
    int h = std::max(1, static_cast<int>(std::lround(next.height())));
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    w = std::max(1, std::min(w, pageW - x));
    h = std::max(1, std::min(h, pageH - y));
    Q_UNUSED(index);
    *clamped = QRectF(x, y, w, h);
    return true;
}

void Canvas::applySpriteRect(int index, const QRectF &area)
{
    auto it = m_overlays.find(index);
    if (it == m_overlays.end() || !it->box)
        return;
    QRectF clamped;
    clampResize(index, area, &clamped);
    it->box->setRect(clamped);
    it->label->setText(qLit("%1,%2,%3,%4")
                           .arg(static_cast<int>(clamped.x()))
                           .arg(static_cast<int>(clamped.y()))
                           .arg(static_cast<int>(clamped.width()))
                           .arg(static_cast<int>(clamped.height())));
    placeLabel(*it);
    if (index == m_spriteEdit)
        syncSpriteHandles();
}

void Canvas::beginHandleResize(int edge, const QPointF &scenePos)
{
    const auto it = m_overlays.constFind(m_spriteEdit);
    if (it == m_overlays.constEnd() || !it->box)
        return;
    m_resizeEdge = edge;
    m_resizeStart = it->box->rect();
    m_resizeAnchor = scenePos;
}

void Canvas::moveHandleResize(const QPointF &scenePos)
{
    if (m_resizeEdge == 0 || m_spriteEdit < 0)
        return;
    const QPointF delta(std::lround(scenePos.x() - m_resizeAnchor.x()),
                        std::lround(scenePos.y() - m_resizeAnchor.y()));
    QRectF next = m_resizeStart;
    if (m_resizeEdge & EdgeLeft) {
        const qreal right = m_resizeStart.right();
        next.setLeft(std::min(m_resizeStart.left() + delta.x(), right - 1.0));
    }
    if (m_resizeEdge & EdgeRight)
        next.setRight(std::max(m_resizeStart.right() + delta.x(), m_resizeStart.left() + 1.0));
    if (m_resizeEdge & EdgeTop) {
        const qreal bottom = m_resizeStart.bottom();
        next.setTop(std::min(m_resizeStart.top() + delta.y(), bottom - 1.0));
    }
    if (m_resizeEdge & EdgeBottom)
        next.setBottom(std::max(m_resizeStart.bottom() + delta.y(), m_resizeStart.top() + 1.0));
    applySpriteRect(m_spriteEdit, next.normalized());
}

void Canvas::endHandleResize()
{
    if (m_resizeEdge == 0 || m_spriteEdit < 0)
        return;
    m_resizeEdge = 0;
    const int index = m_spriteEdit;
    const auto it = m_overlays.constFind(index);
    if (it == m_overlays.constEnd() || !it->box)
        return;
    const QRectF area = it->box->rect();
    emit spriteResized(index,
                       static_cast<int>(area.x()), static_cast<int>(area.y()),
                       std::max(1, static_cast<int>(area.width())),
                       std::max(1, static_cast<int>(area.height())));
}

void Canvas::wheelEvent(QWheelEvent *event)
{
    if (event->angleDelta().y() == 0) {
        event->ignore();
        return;
    }
    const qreal factor = event->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
    const qreal next = m_zoom * factor;
    if (next >= 0.05 && next <= 32.0) {
        const QPoint mouse = event->position().toPoint();
        const QPointF anchor = mapToScene(mouse);
        m_zoom = next;
        scale(factor, factor);
        const QSizeF visibleSize(viewport()->width() / m_zoom, viewport()->height() / m_zoom);
        const QPointF center = anchor + QPointF(
            (viewport()->width() * 0.5 - mouse.x()) / m_zoom,
            (viewport()->height() * 0.5 - mouse.y()) / m_zoom);
        const QRectF visible(center - QPointF(visibleSize.width() * 0.5, visibleSize.height() * 0.5),
                             visibleSize);
        // Small textures must also be scrollable: automatic centering would
        // otherwise override the mouse anchor when the texture fits the view.
        setSceneRect(m_scene->sceneRect().united(visible.adjusted(
            -visibleSize.width() * 0.5, -visibleSize.height() * 0.5,
            visibleSize.width() * 0.5, visibleSize.height() * 0.5)));
        // Adding scrollbars can resize the viewport; use its final dimensions.
        centerOn(anchor + QPointF(
            (viewport()->width() * 0.5 - mouse.x()) / m_zoom,
            (viewport()->height() * 0.5 - mouse.y()) / m_zoom));
        const QPoint offset = mapFromScene(anchor) - mouse;
        horizontalScrollBar()->setValue(horizontalScrollBar()->value() + offset.x());
        verticalScrollBar()->setValue(verticalScrollBar()->value() + offset.y());
        updateLabelVisibility();
        if (m_spriteEdit >= 0)
            syncSpriteHandles();
        if (m_eraserEnabled)
            updateEraserPreview(mapToScene(mouse));
    }
    event->accept();
}

void Canvas::scrollContentsBy(int dx, int dy)
{
    QGraphicsView::scrollContentsBy(dx, dy);
    updateLabelVisibility();
    if (m_spriteEdit >= 0)
        syncSpriteHandles();
}

void Canvas::resizeEvent(QResizeEvent *event)
{
    QGraphicsView::resizeEvent(event);
    updateLabelVisibility();
    if (m_spriteEdit >= 0)
        syncSpriteHandles();
}

void Canvas::setContextMenu(QMenu *menu)
{
    m_menu = menu;
}

void Canvas::contextMenuEvent(QContextMenuEvent *event)
{
    if (!m_menu) {
        QGraphicsView::contextMenuEvent(event);
        return;
    }
    m_menu->exec(event->globalPos());
    event->accept();
}

void Canvas::leaveEvent(QEvent *event)
{
    if (m_eraserPreview)
        m_eraserPreview->hide();
    QGraphicsView::leaveEvent(event);
}
