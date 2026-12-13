#ifndef TEXTUREZONE_H
#define TEXTUREZONE_H

#include "image.h"
#include "imgf.h"
#include "imgr.h"

#include <QMenu>
#include <QStringList>
#include <QWidget>

class QStandardItemModel;

namespace Ui {
class TextureZone;
}

class TextureZone : public QWidget
{
    Q_OBJECT

public:
    explicit TextureZone(QWidget *parent = nullptr);
    ~TextureZone();

signals:
    void message(const QString &m);
    void titleChanged(const QString &title);

private:
    void openSprites();
    void openTexture();
    void saveImgf();
    void saveImgr();
    void saveAsImgr();
    void saveTexture();
    void scaleTexture();
    void chooseTextureColor();
    void setEditMode(bool enabled);
    void loadImgf(const QString &path);
    void loadImgr(const QString &path);
    void loadTextureFile(const QString &path);
    void loadLinkedTexture(const QStringList &paths);
    void showSprites(const std::vector<imgf::sprite> &sprites, const QString &title, const QString &detail);
    void applySpriteFilter();
    void refreshDetail(const imgf::sprite *sprite);
    void onSpriteRow(const QModelIndex &index);
    void onSpriteDoubleClicked(const QModelIndex &index);
    void onSpriteHovered(int index);
    void onSpritePicked(int index);
    void onSpriteActivated(int index);
    void editImgrSprite(int index);
    void onSpriteMoved(int index, int x, int y);
    void onSpriteResized(int index, int x, int y, int w, int h);
    void onImageNameEdited();
    void syncImgrPanel();
    void onEditFinished(const QImage &image);
    void applyPage(const QImage &image);

    Ui::TextureZone *ui;
    QMenu _menu;
    QStandardItemModel *_sprites = nullptr;
    imgf::file m_imgf;
    bool m_hasImgf = false;
    imgr::file m_imgr;
    bool m_hasImgr = false;
    QString m_imgrPath;
    QImage m_pageImage;
    ck::image m_texture;
    bool m_hasTexture = false;
    QString m_texturePath;
};

#endif
