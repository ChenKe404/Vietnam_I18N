#include "DlgSprite.h"
#include "ui_DlgSprite.h"

#include <QGraphicsPixmapItem>
#include <QGraphicsRectItem>
#include <QPainter>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QPainterPath>
#include <QSignalBlocker>
#include <algorithm>
#include <cmath>
#include <numeric>
#include "util.hpp"

namespace {
QString aspectRatioText(int width, int height)
{
    const int divisor = std::gcd(width, height);
    return qLit("%1").arg(double(width) / height, 0, 'f', 1);
}

QIcon aspectLockIcon(bool locked, const QColor &color)
{
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(2, 2);
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap));
    QPainterPath shackle;
    shackle.moveTo(locked ? 4.5 : 10.5, 7);
    if (locked) {
        shackle.lineTo(4.5, 5);
        shackle.cubicTo(4.5, 0.5, 11.5, 0.5, 11.5, 5);
        shackle.lineTo(11.5, 7);
    } else {
        shackle.lineTo(10.5, 4);
        shackle.cubicTo(10.5, 0.5, 4, 0.5, 4, 4);
    }
    painter.drawPath(shackle);
    painter.setBrush(color);
    painter.drawRoundedRect(QRectF(3, 7, 10, 7), 1, 1);
    return QIcon(pixmap);
}

QImage cropPage(const QImage &page, int x, int y, int w, int h)
{
    if (page.isNull() || w < 1 || h < 1)
        return {};
    const QRect bounds = page.rect();
    const QRect asked(x, y, w, h);
    const QRect inside = asked.intersected(bounds);
    if (inside.isEmpty())
        return {};
    QImage out(w, h, QImage::Format_RGBA8888);
    out.fill(Qt::transparent);
    const int dx = inside.x() - x;
    const int dy = inside.y() - y;
    QPainter painter(&out);
    painter.drawImage(QPoint(dx, dy), page, inside);
    return out;
}
}

DlgSprite::DlgSprite(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::DlgSprite)
    , m_showScene(new QGraphicsScene(this))
    , m_srcScene(new QGraphicsScene(this))
{
    ui->setupUi(this);
    for (QSpinBox *box : {ui->spb_show_w, ui->spb_show_h, ui->spb_src_x, ui->spb_src_y, ui->spb_src_w, ui->spb_src_h})
        box->setRange(0, 65535);
    ui->spb_show_w->setMinimum(1);
    ui->spb_show_h->setMinimum(1);
    ui->spb_src_w->setMinimum(1);
    ui->spb_src_h->setMinimum(1);
    ui->cob_ratio_show->setCurrentText(qLit("1"));
    ui->cob_ratio_src->setCurrentText(qLit("1"));
    ui->gv_show->setScene(m_showScene);
    ui->gv_src->setScene(m_srcScene);
    for (QGraphicsView *view : {ui->gv_show, ui->gv_src}) {
        view->setBackgroundBrush(Qt::black);
        view->setRenderHint(QPainter::SmoothPixmapTransform, false);
        view->setTransformationAnchor(QGraphicsView::AnchorViewCenter);
        view->setDragMode(QGraphicsView::ScrollHandDrag);
    }
    ui->gv_show->setRenderHints(ui->gv_show->renderHints()
                              | QPainter::SmoothPixmapTransform | QPainter::Antialiasing);
    connect(ui->btn_ok, &QPushButton::clicked, this, &QDialog::accept);
    connect(ui->btn_cancel, &QPushButton::clicked, this, &QDialog::reject);
    const auto refresh = [this] { applyPreview(); };
    setupAspectLock(ui->btn_lck_show, ui->spb_show_w, ui->spb_show_h, &m_showRatio);
    setupAspectLock(ui->btn_lck_rect, ui->spb_src_w, ui->spb_src_h, &m_rectRatio);
    connect(ui->spb_src_x, &QSpinBox::valueChanged, this, refresh);
    connect(ui->spb_src_y, &QSpinBox::valueChanged, this, refresh);
    connect(ui->cob_ratio_show, &QComboBox::currentTextChanged, this, refresh);
    connect(ui->cob_ratio_src, &QComboBox::currentTextChanged, this, refresh);
}

void DlgSprite::setupAspectLock(QPushButton *button, QSpinBox *width, QSpinBox *height, QSize *ratio)
{
    button->setCheckable(true);
    button->setAutoDefault(false);
    button->setIconSize(QSize(16, 16));
    const auto updateLock = [button, width, height, ratio](bool locked) {
        *ratio = QSize(width->value(), height->value());
        button->setIcon(aspectLockIcon(locked, button->palette().color(QPalette::ButtonText)));
        button->setToolTip(locked ? qLit("宽高比已锁定，点击解锁") : qLit("宽高比未锁定，点击锁定"));
        button->setAccessibleName(locked ? qLit("解锁宽高比") : qLit("锁定宽高比"));
    };
    connect(button, &QPushButton::toggled, this, updateLock);
    updateLock(false);
    const auto resize = [this, button, width, height, ratio](bool widthChanged) {
        if (m_filling)
            return;
        if (button->isChecked()) {
            QSpinBox *changed = widthChanged ? width : height;
            QSpinBox *other = widthChanged ? height : width;
            const double factor = widthChanged
                ? double(ratio->height()) / ratio->width()
                : double(ratio->width()) / ratio->height();
            const long long requested = std::llround(changed->value() * factor);
            const int bounded = static_cast<int>(std::clamp(requested,
                static_cast<long long>(other->minimum()), static_cast<long long>(other->maximum())));
            const QSignalBlocker blockWidth(width);
            const QSignalBlocker blockHeight(height);
            other->setValue(bounded);
            if (bounded != requested)
                changed->setValue(static_cast<int>(std::lround(bounded / factor)));
        }
        applyPreview();
    };
    connect(width, &QSpinBox::valueChanged, this, [resize] { resize(true); });
    connect(height, &QSpinBox::valueChanged, this, [resize] { resize(false); });
}

DlgSprite::~DlgSprite()
{
    delete ui;
}

void DlgSprite::setSprite(const QImage &page, const imgr::sprite &sprite, const QColor &backdrop)
{
    m_page = page;
    m_spriteBackdrop = backdrop;
    m_name = QString::fromStdString(sprite.name);
    m_filling = true;
    ui->lab_name->setText(m_name);
    ui->spb_show_w->setValue(std::max<int>(1, sprite.show.w));
    ui->spb_show_h->setValue(std::max<int>(1, sprite.show.h));
    ui->spb_src_x->setValue(sprite.rc.x);
    ui->spb_src_y->setValue(sprite.rc.y);
    ui->spb_src_w->setValue(std::max<int>(1, sprite.rc.w));
    ui->spb_src_h->setValue(std::max<int>(1, sprite.rc.h));
    m_showRatio = QSize(ui->spb_show_w->value(), ui->spb_show_h->value());
    m_rectRatio = QSize(ui->spb_src_w->value(), ui->spb_src_h->value());
    m_filling = false;
    applyPreview();
}

imgr::sprite DlgSprite::sprite() const
{
    imgr::sprite item;
    item.name = m_name.toStdString();
    item.show.w = static_cast<u16>(ui->spb_show_w->value());
    item.show.h = static_cast<u16>(ui->spb_show_h->value());
    item.rc.x = static_cast<u16>(ui->spb_src_x->value());
    item.rc.y = static_cast<u16>(ui->spb_src_y->value());
    item.rc.w = static_cast<u16>(ui->spb_src_w->value());
    item.rc.h = static_cast<u16>(ui->spb_src_h->value());
    return item;
}

double DlgSprite::zoomOf(const QString &text) const
{
    bool ok = false;
    const double value = text.toDouble(&ok);
    return ok && value > 0.0 ? value : 1.0;
}

void DlgSprite::placePixmap(QGraphicsView *view, QGraphicsScene *scene, QGraphicsPixmapItem *&item,
                           QGraphicsRectItem *&backdrop, const QPixmap &pixmap, double zoom,
                           Qt::TransformationMode mode)
{
    const QColor color = m_spriteBackdrop;
    if (!backdrop) {
        backdrop = scene->addRect(pixmap.rect(), Qt::NoPen, color);
        backdrop->setZValue(0);
    } else {
        backdrop->setRect(pixmap.rect());
        backdrop->setBrush(color);
    }
    if (!item)
        item = scene->addPixmap(pixmap);
    else
        item->setPixmap(pixmap);
    item->setTransformationMode(mode);
    item->setZValue(1);
    scene->setSceneRect(pixmap.rect());
    view->resetTransform();
    view->scale(zoom, zoom);
    view->centerOn(item);
}

void DlgSprite::applyPreview()
{
    if (m_filling)
        return;
    const int x = ui->spb_src_x->value();
    const int y = ui->spb_src_y->value();
    const int w = ui->spb_src_w->value();
    const int h = ui->spb_src_h->value();
    const int showW = ui->spb_show_w->value();
    const int showH = ui->spb_show_h->value();
    ui->lab_rect->setText(qLit("%1, %2, %3, %4").arg(x).arg(y).arg(w).arg(h));
    ui->lab_size->setText(qLit("%1 x %2").arg(showW).arg(showH));
    ui->lab_ratio_show->setText(aspectRatioText(showW, showH));
    ui->lab_ratio_src->setText(aspectRatioText(w, h));

    const QImage source = cropPage(m_page, x, y, w, h);
    QPixmap srcPixmap;
    QPixmap showPixmap;
    if (!source.isNull()) {
        srcPixmap = QPixmap::fromImage(source);
        showPixmap = QPixmap::fromImage(source.scaled(showW, showH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    } else {
        QImage blank(std::max(1, w), std::max(1, h), QImage::Format_RGBA8888);
        blank.fill(QColor(80, 80, 80, 180));
        srcPixmap = QPixmap::fromImage(blank);
        showPixmap = QPixmap::fromImage(blank.scaled(showW, showH, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    }
    placePixmap(ui->gv_src, m_srcScene, m_srcItem, m_srcBackdrop, srcPixmap,
                zoomOf(ui->cob_ratio_src->currentText()), Qt::FastTransformation);
    placePixmap(ui->gv_show, m_showScene, m_showItem, m_showBackdrop, showPixmap,
                zoomOf(ui->cob_ratio_show->currentText()), Qt::SmoothTransformation);
}
