#include "TextureZone.h"
#include "ui_TextureZone.h"
#include "DlgSprite.h"
#include "imgr.h"
#include "util.hpp"

#include <algorithm>

#include <QApplication>
#include <QColorDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
#include <QStandardItemModel>

namespace {
QImage toQImage(const ck::image &image)
{
    QImage view(static_cast<int>(image.width()), static_cast<int>(image.height()), QImage::Format_RGBA8888);
    image.read([&view](const argb &color, u16 x, u16 y) {
        view.setPixel(x, y, qRgba(color.r(), color.g(), color.b(), color.a()));
    });
    return view;
}

ck::image::props propsForPath(const QString &path, const ck::image &image)
{
    ck::image::props props = image.get_props();
    const QString ext = QFileInfo(path).suffix().toLower();
    if (ext == qLat("png"))
        props.format = ck::image::PNG;
    else if (ext == qLat("bmp"))
        props.format = ck::image::BMP;
    else if (ext == qLat("tga"))
        props.format = ck::image::TGA;
    else if (ext == qLat("jpg") || ext == qLat("jpeg"))
        props.format = ck::image::JPEG;
    return props;
}
}

TextureZone::TextureZone(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::TextureZone)
    , _sprites(new QStandardItemModel(this))
{
    ui->setupUi(this);
    ui->listView->setModel(_sprites);
    ui->canvas->setContextMenu(&_menu);
    connect(_menu.addAction(qLit("打开精灵图")), &QAction::triggered, this, &TextureZone::openSprites);
    connect(_menu.addAction(qLit("打开纹理")), &QAction::triggered, this, &TextureZone::openTexture);
    _menu.addSeparator();
    connect(_menu.addAction(qLit("另存为imgf")), &QAction::triggered, this, &TextureZone::saveImgf);
    connect(_menu.addAction(qLit("另存为imgr")), &QAction::triggered, this, &TextureZone::saveImgr);
    connect(_menu.addAction(qLit("保存纹理")), &QAction::triggered, this, &TextureZone::saveTexture);
    _menu.addSeparator();
    connect(_menu.addAction(qLit("全局缩放")), &QAction::triggered, this, &TextureZone::scaleTexture);

    connect(ui->btn_background, &QPushButton::clicked, this, &TextureZone::chooseTextureColor);
    connect(ui->chb_showrect, &QCheckBox::toggled, ui->canvas, &Canvas::setCoordsVisible);
    connect(ui->chb_edit_mode, &QCheckBox::toggled, this, &TextureZone::setEditMode);
    connect(ui->chb_eraser, &QCheckBox::toggled, ui->canvas, &Canvas::setEraserEnabled);
    connect(ui->cob_eraser_size, &QComboBox::currentIndexChanged, this, [this](int index) {
        ui->canvas->setEraserSize(4 << index);
    });
    connect(ui->canvas, &Canvas::spriteMoved, this, &TextureZone::onSpriteMoved);
    connect(ui->canvas, &Canvas::spriteResized, this, &TextureZone::onSpriteResized);
    connect(ui->canvas, &Canvas::editFinished, this, &TextureZone::onEditFinished);
    connect(ui->listView, &QListView::clicked, this, &TextureZone::onSpriteRow);
    connect(ui->listView, &QListView::doubleClicked, this, &TextureZone::onSpriteDoubleClicked);
    connect(ui->canvas, &Canvas::spriteHovered, this, &TextureZone::onSpriteHovered);
    connect(ui->canvas, &Canvas::spritePicked, this, &TextureZone::onSpritePicked);
    connect(ui->canvas, &Canvas::spriteActivated, this, &TextureZone::onSpriteActivated);
    connect(ui->edt_filter, &QLineEdit::textChanged, this, &TextureZone::applySpriteFilter);
    connect(ui->edt_image, &QLineEdit::editingFinished, this, &TextureZone::onImageNameEdited);
    ui->canvas->setCoordsVisible(ui->chb_showrect->isChecked());
    syncImgrPanel();
}

TextureZone::~TextureZone()
{
    delete ui;
}

void TextureZone::openSprites()
{
    const QString path = QFileDialog::getOpenFileName(
        this, qLit("打开精灵图"), QString(),
        qLit("精灵图 (*.imgf *.img *.imgr);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    if (QFileInfo(path).suffix().compare(qLat("imgr"), Qt::CaseInsensitive) == 0)
        loadImgr(path);
    else
        loadImgf(path);
}

void TextureZone::openTexture()
{
    const QString path = QFileDialog::getOpenFileName(
        this, qLit("打开纹理"), QString(),
        qLit("纹理 (*.dds *.png *.bmp *.tga *.jpg *.jpeg);;所有文件 (*.*)"));
    if (!path.isEmpty())
        loadTextureFile(path);
}

void TextureZone::loadImgf(const QString &path)
{
    std::string error;
    imgf::file page;
    if (!page.load(path.toStdString(), &error)) {
        warning(this, qLit("无法打开 imgf"), to_qstr(error));
        return;
    }
    m_imgf = page;
    m_hasImgf = true;
    m_hasImgr = false;
    m_imgr.clear();
    m_imgrPath.clear();
    syncImgrPanel();
    showSprites(m_imgf.sprites, qLit("纹理 - %1").arg(QFileInfo(path).fileName()),
                qLit("%1  %2  %3 个精灵")
                    .arg(QFileInfo(path).fileName(), to_qstr(m_imgf.page_name))
                    .arg(m_imgf.sprites.size()));
    const QFileInfo info(path);
    QStringList siblings;
    if (!m_imgf.page_name.empty())
        siblings.append(info.dir().absoluteFilePath(to_qstr(m_imgf.page_name)));
    siblings.append({
        info.absolutePath() + qLat('/') + info.completeBaseName() + qLit(".dds"),
        info.absolutePath() + qLat('/') + info.completeBaseName() + qLit(".png"),
        info.absolutePath() + qLat('/') + info.completeBaseName() + qLit(".bmp"),
        info.absolutePath() + qLat('/') + info.completeBaseName() + qLit(".tga"),
    });
    loadLinkedTexture(siblings);
}

void TextureZone::loadImgr(const QString &path)
{
    imgr::file page;
    if (!page.load(to_sstr(path))) {
        warning(this, qLit("无法打开 imgr"), path);
        return;
    }
    m_imgr = std::move(page);
    m_hasImgr = true;
    m_hasImgf = false;
    m_imgf = {};
    m_imgrPath = path;
    syncImgrPanel();

    std::vector<imgf::sprite> view;
    view.reserve(m_imgr.size());
    for (int index = 0; index < static_cast<int>(m_imgr.size()); ++index) {
        const imgr::sprite &sprite = m_imgr[index];
        imgf::sprite item;
        item.index = index;
        item.name = sprite.name;
        item.x = sprite.rc.x;
        item.y = sprite.rc.y;
        item.w = sprite.rc.w;
        item.h = sprite.rc.h;
        view.push_back(std::move(item));
    }
    showSprites(view, qLit("纹理 - %1").arg(QFileInfo(path).fileName()),
                qLit("%1  %2  %3 个精灵")
                    .arg(QFileInfo(path).fileName(), to_qstr(m_imgr.hdr().image))
                    .arg(m_imgr.size()));

    const QFileInfo info(path);
    if (!m_imgr.hdr().image.empty())
        loadLinkedTexture({info.dir().absoluteFilePath(to_qstr(m_imgr.hdr().image))});
}

void TextureZone::loadLinkedTexture(const QStringList &paths)
{
    for (const QString &path : paths) {
        if (!QFileInfo(path).isFile())
            continue;
        if (m_hasTexture && QMessageBox::question(
                this, qLit("加载关联纹理"),
                qLit("当前已加载纹理，是否加载精灵图关联的纹理？\n%1").arg(path),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
            return;
        loadTextureFile(path);
        return;
    }
}

void TextureZone::showSprites(const std::vector<imgf::sprite> &sprites, const QString &title, const QString &detail)
{
    ui->canvas->setSprites(sprites);
    applySpriteFilter();
    emit titleChanged(title);
    emit message(detail);
    refreshDetail(nullptr);
}

void TextureZone::applySpriteFilter()
{
    const QString filter = ui->edt_filter->text();
    _sprites->clear();
    const auto add = [&](int index, const sstr &name) {
        const QString label = to_qstr(name);
        if (!filter.isEmpty() && !label.contains(filter, Qt::CaseInsensitive))
            return;
        auto *item = new QStandardItem(qLit("%1  %2").arg(index, 3, 10, QChar('0')).arg(label));
        item->setEditable(false);
        item->setData(index, Qt::UserRole);
        _sprites->appendRow(item);
    };
    if (m_hasImgr) {
        for (int index = 0; index < static_cast<int>(m_imgr.size()); ++index)
            add(index, m_imgr[index].name);
        return;
    }
    if (!m_hasImgf)
        return;
    for (const imgf::sprite &sprite : m_imgf.sprites)
        add(sprite.index, sprite.name);
}

void TextureZone::loadTextureFile(const QString &path)
{
    ck::image texture;
    if (!texture.load(path.toStdString())) {
        warning(this, qLit("无法打开纹理"), to_qstr(texture.error()));
        return;
    }
    m_texture = std::move(texture);
    m_texturePath = path;
    m_hasTexture = true;
    m_pageImage = toQImage(m_texture);
    ui->canvas->setTexture(m_pageImage);
    emit message(qLit("%1  %2x%3")
                     .arg(QFileInfo(path).fileName())
                     .arg(m_texture.width())
                     .arg(m_texture.height()));
    refreshDetail(nullptr);
}

void TextureZone::saveImgf()
{
    if (!m_hasImgf && !m_hasImgr)
        return;
    if (m_hasImgr && QMessageBox::question(
            this, qLit("另存为imgf"),
            qLit("imgr另存为imgf时会丢失imgr的独有数据, 是否继续?"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;
    const QFileInfo source(m_hasImgf ? to_qstr(m_imgf.path) : m_imgrPath);
    const QString path = QFileDialog::getSaveFileName(
        this, qLit("另存为imgf"), source.dir().filePath(source.completeBaseName() + qLit(".imgf")),
        qLit("imgf (*.imgf *.img)"));
    if (path.isEmpty())
        return;
    imgf::file converted;
    if (m_hasImgr) {
        converted.version = 2;
        converted.color_bits = 32;
        converted.flags = 1;
        converted.page_name = m_imgr.hdr().image;
        converted.sprites.reserve(m_imgr.size());
        for (const auto &sprite : m_imgr) {
            imgf::sprite item;
            item.index = static_cast<int>(converted.sprites.size());
            item.name = sprite.name;
            item.x = sprite.rc.x;
            item.y = sprite.rc.y;
            item.w = sprite.rc.w;
            item.h = sprite.rc.h;
            converted.sprites.push_back(std::move(item));
        }
    }
    std::string error;
    if (!(m_hasImgf ? m_imgf : converted).save(path.toStdString(), &error)) {
        warning(this, qLit("无法保存 imgf"), to_qstr(error));
        return;
    }
    if (m_hasImgf)
        m_imgf.path = path.toStdString();
    emit message(qLit("已保存 %1").arg(path));
}

void TextureZone::saveImgr()
{
    if (m_hasImgf) {
        saveAsImgr();
        return;
    }
    if (!m_hasImgr)
        return;
    const QString path = QFileDialog::getSaveFileName(
        this, qLit("另存为imgr"), m_imgrPath,
        qLit("imgr (*.imgr)"));
    if (path.isEmpty())
        return;
    if (!m_imgr.save(path.toStdString())) {
        warning(this, qLit("无法保存 imgr"), path);
        return;
    }
    m_imgrPath = path;
    emit message(qLit("已保存 %1").arg(path));
}

void TextureZone::saveAsImgr()
{
    if (!m_hasImgf)
        return;
    QString suggested = to_qstr(m_imgf.path);
    if (!suggested.isEmpty())
        suggested = QFileInfo(suggested).dir().filePath(QFileInfo(suggested).completeBaseName() + qLit(".imgr"));
    const QString path = QFileDialog::getSaveFileName(
        this, qLit("另存为imgr"), suggested,
        qLit("imgr (*.imgr)"));
    if (path.isEmpty())
        return;

    std::vector<imgf::sprite> ordered = m_imgf.sprites;
    std::sort(ordered.begin(), ordered.end(), [](const imgf::sprite &a, const imgf::sprite &b) {
        return a.index < b.index;
    });

    imgr::file out;
    out.hdr().version = 0;
    out.hdr().flags = 0;
    QString image = m_texturePath;
    if (image.isEmpty())
        image = QFileInfo(to_qstr(m_imgf.path)).completeBaseName() + qLit(".dds");
    out.hdr().image = QFileInfo(image).fileName().toStdString();
    out.reserve(ordered.size());
    for (const imgf::sprite &sprite : ordered) {
        imgr::sprite item;
        item.name = sprite.name;
        item.show.w = sprite.w;
        item.show.h = sprite.h;
        item.rc.x = sprite.x;
        item.rc.y = sprite.y;
        item.rc.w = sprite.w;
        item.rc.h = sprite.h;
        out.push_back(std::move(item));
    }
    if (!out.save(path.toStdString())) {
        warning(this, qLit("无法保存 imgr"), path);
        return;
    }
    emit message(qLit("已另存 %1  %2 个精灵").arg(path).arg(out.size()));
}

void TextureZone::saveTexture()
{
    if (!m_hasTexture)
        return;
    const QString path = QFileDialog::getSaveFileName(
        this, qLit("保存纹理"), m_texturePath,
        qLit("DDS (*.dds);;PNG (*.png);;BMP (*.bmp);;TGA (*.tga);;JPEG (*.jpg *.jpeg)"));
    if (path.isEmpty())
        return;
    if (ui->canvas->editMode()) {
        ui->canvas->exitSpriteEdit();
        applyPage(ui->canvas->composedTexture());
    }
    if (!m_texture.save(path.toStdString(), propsForPath(path, m_texture))) {
        warning(this, qLit("无法保存纹理"), to_qstr(m_texture.error()));
        return;
    }
    m_texturePath = path;
    emit message(qLit("已保存 %1").arg(path));
}

void TextureZone::setEditMode(bool enabled)
{
    if (enabled && (!m_hasTexture || (!m_hasImgf && !m_hasImgr))) {
        ui->chb_edit_mode->setChecked(false);
        QMessageBox::information(this, qLit("无法编辑"),
                                 qLit("先打开纹理和 imgf 或 imgr"));
        return;
    }
    if (!enabled)
        ui->canvas->exitSpriteEdit();
    ui->canvas->setEditMode(enabled);
    ui->chb_eraser->setEnabled(enabled);
    ui->cob_eraser_size->setEnabled(enabled);
    if (!enabled)
        ui->chb_eraser->setChecked(false);
    emit message(enabled ? qLit("已进入编辑模式，双击精灵框可单独调整") : qLit("已退出编辑模式"));
}

void TextureZone::onSpriteMoved(int index, int x, int y)
{
    if (m_hasImgr) {
        if (index < 0 || index >= static_cast<int>(m_imgr.size()))
            return;
        m_imgr[index].rc.x = static_cast<u16>(std::clamp(x, 0, 65535));
        m_imgr[index].rc.y = static_cast<u16>(std::clamp(y, 0, 65535));
        return;
    }
    if (!m_hasImgf || index < 0 || index >= static_cast<int>(m_imgf.sprites.size()))
        return;
    imgf::sprite &sprite = m_imgf.sprites[index];
    sprite.x = static_cast<u16>(std::clamp(x, 0, 65535));
    sprite.y = static_cast<u16>(std::clamp(y, 0, 65535));
    sprite.writeRect();
}

void TextureZone::onSpriteResized(int index, int x, int y, int w, int h)
{
    x = std::clamp(x, 0, 65535);
    y = std::clamp(y, 0, 65535);
    w = std::clamp(w, 1, 65535);
    h = std::clamp(h, 1, 65535);
    if (m_hasImgr) {
        if (index < 0 || index >= static_cast<int>(m_imgr.size()))
            return;
        imgr::sprite &sprite = m_imgr[index];
        sprite.rc.x = static_cast<u16>(x);
        sprite.rc.y = static_cast<u16>(y);
        sprite.rc.w = static_cast<u16>(w);
        sprite.rc.h = static_cast<u16>(h);
        emit message(qLit("[%1,%2,%3,%4] %5")
                         .arg(sprite.rc.x).arg(sprite.rc.y).arg(sprite.rc.w).arg(sprite.rc.h)
                         .arg(to_qstr(sprite.name)));
        return;
    }
    if (!m_hasImgf || index < 0 || index >= static_cast<int>(m_imgf.sprites.size()))
        return;
    imgf::sprite &sprite = m_imgf.sprites[index];
    sprite.x = static_cast<u16>(x);
    sprite.y = static_cast<u16>(y);
    sprite.w = static_cast<u16>(w);
    sprite.h = static_cast<u16>(h);
    sprite.writeRect();
    emit message(qLit("[%1,%2,%3,%4] %5")
                     .arg(sprite.x).arg(sprite.y).arg(sprite.w).arg(sprite.h)
                     .arg(to_qstr(sprite.name)));
}

void TextureZone::onEditFinished(const QImage &image)
{
    applyPage(image);
    emit message(qLit("已更新纹理图像"));
}

void TextureZone::applyPage(const QImage &image)
{
    if (!m_hasTexture || image.isNull())
        return;
    m_pageImage = image.convertToFormat(QImage::Format_RGBA8888);
    const int width = std::min(m_pageImage.width(), static_cast<int>(m_texture.width()));
    const int height = std::min(m_pageImage.height(), static_cast<int>(m_texture.height()));
    m_texture.write([&](argb &pixel, u16 x, u16 y) {
        if (x >= width || y >= height)
            return false;
        const uchar *sample = m_pageImage.constScanLine(y) + x * 4;
        pixel = argb(sample[0], sample[1], sample[2], sample[3]);
        return true;
    });
}

void TextureZone::chooseTextureColor()
{
    const QColor color = QColorDialog::getColor(
        ui->canvas->textureBackdrop(), this, qLit("纹理背景色"));
    if (!color.isValid())
        return;
    ui->canvas->setTextureBackdrop(color);
}

void TextureZone::scaleTexture()
{
    if ((!m_hasImgf && !m_hasImgr) || !m_hasTexture) {
        QMessageBox::information(this, qLit("缺少文件"),
                                 qLit("先打开精灵图和配套纹理。"));
        return;
    }
    bool accepted = false;
    const double factor = QInputDialog::getDouble(
        this, qLit("全局缩放"), qLit("缩放倍数"), 2.0, 0.25, 8.0, 2,
        &accepted, Qt::WindowFlags(), 0.25);
    if (!accepted || factor == 1.0)
        return;
    const bool editing = ui->canvas->editMode();
    ui->canvas->setEditMode(false);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    m_texture.scale(static_cast<float>(factor));
    QApplication::restoreOverrideCursor();
    std::vector<imgf::sprite> rects;
    if (m_hasImgr) {
        m_imgr.scaleRects(factor);
        rects.reserve(m_imgr.size());
        for (const auto &sprite : m_imgr) {
            imgf::sprite item;
            item.index = static_cast<int>(rects.size());
            item.x = sprite.rc.x;
            item.y = sprite.rc.y;
            item.w = sprite.rc.w;
            item.h = sprite.rc.h;
            rects.push_back(std::move(item));
        }
    } else {
        m_imgf.scaleRects(factor);
    }
    m_pageImage = toQImage(m_texture);
    ui->canvas->setTexture(m_pageImage);
    ui->canvas->refreshRects(m_hasImgr ? rects : m_imgf.sprites);
    ui->canvas->setEditMode(editing);
    ui->canvas->setEraserEnabled(editing && ui->chb_eraser->isChecked());
    refreshDetail(nullptr);
    emit message(qLit("已按 %1 倍缩放，纹理 %2x%3，全部 %4 个 Rect 已同步")
                     .arg(factor, 0, 'f', 2)
                     .arg(m_texture.width())
                     .arg(m_texture.height())
                     .arg(m_hasImgr ? m_imgr.size() : m_imgf.sprites.size()));
}

void TextureZone::onSpriteRow(const QModelIndex &index)
{
    const int row = index.data(Qt::UserRole).toInt();
    if (m_hasImgr) {
        if (row < 0 || row >= static_cast<int>(m_imgr.size()))
            return;
        ui->canvas->selectSprite(row);
        const imgr::sprite &sprite = m_imgr[row];
        emit message(qLit("%1  show %2x%3  Rect %4,%5,%6,%7")
                         .arg(to_qstr(sprite.name))
                         .arg(sprite.show.w).arg(sprite.show.h)
                         .arg(sprite.rc.x).arg(sprite.rc.y).arg(sprite.rc.w).arg(sprite.rc.h));
        return;
    }
    if (!m_hasImgf || row < 0 || row >= static_cast<int>(m_imgf.sprites.size()))
        return;
    const imgf::sprite &sprite = m_imgf.sprites.at(row);
    ui->canvas->selectSprite(sprite.index);
    refreshDetail(&sprite);
}

void TextureZone::onSpriteDoubleClicked(const QModelIndex &index)
{
    if (m_hasImgr && !ui->canvas->editMode())
        editImgrSprite(index.data(Qt::UserRole).toInt());
}

void TextureZone::onSpritePicked(int index)
{
    if (ui->canvas->editMode())
        return;
    for (int row = 0; row < _sprites->rowCount(); ++row) {
        QStandardItem *item = _sprites->item(row);
        if (!item || item->data(Qt::UserRole).toInt() != index)
            continue;
        const QModelIndex modelIndex = _sprites->index(row, 0);
        ui->listView->setCurrentIndex(modelIndex);
        ui->listView->scrollTo(modelIndex);
        return;
    }
}

void TextureZone::onSpriteActivated(int index)
{
    if (m_hasImgr && !ui->canvas->editMode())
        editImgrSprite(index);
}

void TextureZone::editImgrSprite(int index)
{
    if (!m_hasImgr || index < 0 || index >= static_cast<int>(m_imgr.size()))
        return;
    DlgSprite dialog(this);
    dialog.setSprite(m_pageImage, m_imgr[index], ui->canvas->textureBackdrop());
    if (dialog.exec() != QDialog::Accepted)
        return;
    m_imgr[index] = dialog.sprite();
    const imgr::sprite &sprite = m_imgr[index];
    std::vector<imgf::sprite> view;
    view.reserve(m_imgr.size());
    for (int row = 0; row < static_cast<int>(m_imgr.size()); ++row) {
        const imgr::sprite &item = m_imgr[row];
        view.push_back({row, item.name, item.rc.x, item.rc.y, item.rc.w, item.rc.h, {}});
    }
    ui->canvas->refreshRects(view);
    for (int row = 0; row < _sprites->rowCount(); ++row) {
        QStandardItem *item = _sprites->item(row);
        if (!item || item->data(Qt::UserRole).toInt() != index)
            continue;
        item->setText(qLit("%1  %2").arg(index, 3, 10, QChar('0')).arg(to_qstr(sprite.name)));
        break;
    }
    emit message(qLit("[%4,%5,%6,%7] (%2,%3) %1")
                     .arg(to_qstr(sprite.name))
                     .arg(sprite.show.w).arg(sprite.show.h)
                     .arg(sprite.rc.x).arg(sprite.rc.y).arg(sprite.rc.w).arg(sprite.rc.h));
}

void TextureZone::onImageNameEdited()
{
    if (!m_hasImgr)
        return;
    const QString name = QFileInfo(ui->edt_image->text().trimmed()).fileName();
    if (ui->edt_image->text() != name)
        ui->edt_image->setText(name);
    m_imgr.hdr().image = name.toStdString();
}

void TextureZone::syncImgrPanel()
{
    ui->edt_image->setEnabled(m_hasImgr);
    if (!m_hasImgr)
        return;
    const QString name = to_qstr(m_imgr.hdr().image);
    if (ui->edt_image->text() == name)
        return;
    ui->edt_image->blockSignals(true);
    ui->edt_image->setText(name);
    ui->edt_image->blockSignals(false);
}

void TextureZone::onSpriteHovered(int index)
{
    if(!m_hasImgr && !m_hasImgf)
        return;
    sstr name;
    box<u16> rc;
    if (m_hasImgr) {
        if (index < 0 || index >= i32(m_imgr.size()))
            return;
        name = m_imgr[index].name;
        rc = m_imgr[index].rc;
    } else if(m_hasImgf) {
        if (index < 0 || index >= i32(m_imgf.sprites.size()))
            return;
        const auto &spr = m_imgf.sprites[index];
        name = spr.name;
        rc = { spr.x, spr.y, spr.w, spr.h };
    }
    emit message(qLit("[%2,%3,%4,%5] %1 ")
                     .arg(to_qstr(name))
                     .arg(rc.x).arg(rc.y).arg(rc.w).arg(rc.h));
}

void TextureZone::refreshDetail(const imgf::sprite *sprite)
{
    ui->edt_image->setEnabled(m_hasImgr);
    if (m_hasImgr) {
        ui->lab_count->setText(QString::number(m_imgr.size()));
        const auto& hdr = m_imgr.hdr();
        ui->lab_image0->setText(qLit("图像"));
        ui->lab_image_size0->setText(qLit("图像尺寸"));
        ui->edt_image->setText(to_qstr(hdr.image));
    }
    if (m_hasImgf) {
        ui->lab_count->setText(QString::number(m_imgf.sprites.size()));
        ui->lab_image0->setText(qLit("页面"));
        ui->lab_image_size0->setText(qLit("页面尺寸"));
        ui->edt_image->setText(to_qstr(m_imgf.page_name));
    }

    if(m_hasTexture)
        ui->lab_image_size->setText(qLit("%1 x %2").arg(m_texture.width()).arg(m_texture.height()));
    else
        ui->lab_image_size->setText(qLit("未加载纹理"));
    Q_UNUSED(sprite);
}
