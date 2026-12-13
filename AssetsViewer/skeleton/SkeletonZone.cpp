#include "SkeletonZone.h"
#include "ui_SkeletonZone.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QPushButton>
#include <QSlider>
#include <algorithm>
#include "util.hpp"

SkeletonZone::SkeletonZone(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::SkeletonZone)
{
    ui->setupUi(this);
    ui->view->setContextMenu(&_menu);
    connect(_menu.addAction(qLit("打开骨骼")), &QAction::triggered, this, &SkeletonZone::openSkeleton);
    connect(ui->frameSlider, &QSlider::valueChanged, this, &SkeletonZone::setFrame);
    connect(ui->playButton, &QPushButton::clicked, this, &SkeletonZone::togglePlay);
    connect(&m_timer, &QTimer::timeout, this, &SkeletonZone::stepPlayback);
    ui->frameSlider->setEnabled(false);
    ui->playButton->setEnabled(false);
}

SkeletonZone::~SkeletonZone()
{
    delete ui;
}

void SkeletonZone::openSkeleton()
{
    const QString path = QFileDialog::getOpenFileName(
        this, qLit("打开 skel 骨骼"), QString(),
        qLit("skel (*.skel);;所有文件 (*.*)"));
    if (!path.isEmpty())
        loadSkeleton(path);
}

void SkeletonZone::loadSkeleton(const QString &path)
{
    skel skeleton;
    std::string error;
    if (!skeleton.load(path.toStdString(), &error)) {
        QMessageBox::warning(this, qLit("无法打开骨骼"), QString::fromStdString(error));
        return;
    }
    if (m_playing)
        togglePlay();
    m_skeleton = skeleton;
    m_frame = 0;
    const int last = std::max(0, frameCount() - 1);
    ui->frameSlider->setEnabled(last > 0);
    ui->playButton->setEnabled(last > 0);
    ui->frameSlider->setMaximum(last);
    ui->frameSlider->setValue(0);
    setFrame(0);
    ui->view->setSkeleton(m_skeleton);
    emit titleChanged(qLit("骨骼 - %1").arg(QFileInfo(path).fileName()));

    QString names;
    u32 keys = 0;
    for (const skel::bone &bone : m_skeleton.bones) {
        keys += static_cast<u32>(bone.keys.size());
        if (!names.isEmpty())
            names += qLit(", ");
        names += QString::fromStdString(bone.name);
        if (!bone.alias.empty())
            names += qLit("/%1").arg(QString::fromStdString(bone.alias));
    }
    const QString kind = m_skeleton.file_kind == skel::bind
                             ? qLit("绑定")
                             : qLit("曲线");
    emit message(qLit("%1  %2  %3 根骨骼  %4 个关键帧  %5")
                     .arg(QFileInfo(path).fileName(), kind)
                     .arg(m_skeleton.bones.size())
                     .arg(keys)
                     .arg(names));
}

int SkeletonZone::frameCount() const
{
    int count = 1;
    for (const skel::bone &bone : m_skeleton.bones)
        count = std::max(count, static_cast<int>(bone.keys.size()));
    return count;
}

void SkeletonZone::setFrame(int frame)
{
    const int last = std::max(0, frameCount() - 1);
    m_frame = std::clamp(frame, 0, last);
    const float duration = m_skeleton.duration();
    const float time = last > 0 ? duration * static_cast<float>(m_frame) / static_cast<float>(last) : 0.f;
    ui->view->setTime(time);
    ui->frameLabel->setText(qLit("%1 / %2").arg(m_frame).arg(last));
}

void SkeletonZone::togglePlay()
{
    if (frameCount() <= 1)
        return;
    m_playing = !m_playing;
    ui->playButton->setText(m_playing ? qLit("停止") : qLit("播放"));
    if (m_playing)
        m_timer.start(ui->intervalBox->value());
    else
        m_timer.stop();
}

void SkeletonZone::stepPlayback()
{
    const int last = std::max(0, frameCount() - 1);
    if (last <= 0) {
        if (m_playing)
            togglePlay();
        return;
    }
    const int next = m_frame >= last ? 0 : m_frame + 1;
    ui->frameSlider->setValue(next);
    m_timer.start(ui->intervalBox->value());
}
