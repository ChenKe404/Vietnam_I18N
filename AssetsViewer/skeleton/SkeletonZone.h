#ifndef SKELETONZONE_H
#define SKELETONZONE_H

#include "skel.h"

#include <QMenu>
#include <QTimer>
#include <QWidget>

namespace Ui {
class SkeletonZone;
}

class SkeletonZone : public QWidget
{
    Q_OBJECT
public:
    explicit SkeletonZone(QWidget *parent = nullptr);
    ~SkeletonZone();

signals:
    void message(const QString &text);
    void titleChanged(const QString &title);

private:
    void openSkeleton();
    void loadSkeleton(const QString &path);
    void setFrame(int frame);
    void togglePlay();
    void stepPlayback();
    int frameCount() const;

    Ui::SkeletonZone *ui;
    QMenu _menu;
    QTimer m_timer;
    skel m_skeleton;
    int m_frame = 0;
    bool m_playing = false;
};

#endif
