#include "ModelZone.h"
#include "ui_ModelZone.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include "util.hpp"

ModelZone::ModelZone(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::ModelZone)
{
    ui->setupUi(this);
    ui->view->setContextMenu(&_menu);
    connect(_menu.addAction(qLit("打开模型")), &QAction::triggered, this, &ModelZone::openModel);
    connect(_menu.addAction(qLit("保存模型")), &QAction::triggered, this, &ModelZone::saveModel);
}

ModelZone::~ModelZone()
{
    delete ui;
}

void ModelZone::openModel()
{
    const QString path = QFileDialog::getOpenFileName(
        this, qLit("打开 evo 模型"), QString(),
        qLit("evo (*.evo *.eobj *.obj);;所有文件 (*.*)"));
    if (!path.isEmpty())
        loadModel(path);
}

void ModelZone::saveModel()
{
    if (m_model.meshes.empty()) {
        emit message(qLit("没有可保存的模型"));
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, qLit("保存 evo 模型"), QString(),
        qLit("evo (*.evo)"));
    if (path.isEmpty())
        return;
    std::string error;
    if (!m_model.save(path.toStdString(), &error)) {
        QMessageBox::warning(this, qLit("无法保存模型"), QString::fromStdString(error));
        return;
    }
    emit message(qLit("已保存 %1").arg(QFileInfo(path).fileName()));
}

void ModelZone::loadModel(const QString &path)
{
    evo::file model;
    std::string error;
    if (!model.load(path.toStdString(), &error)) {
        QMessageBox::warning(this, qLit("无法打开模型"), QString::fromStdString(error));
        return;
    }
    m_model = model;
    ui->view->setModel(m_model);
    emit titleChanged(qLit("模型 - %1").arg(QFileInfo(path).fileName()));
    u32 triangles = 0;
    u32 vertices = 0;
    for (const evo::mesh &mesh : m_model.meshes) {
        vertices += static_cast<u32>(mesh.vertices.size());
        triangles += static_cast<u32>(mesh.triangles.size() / 3);
    }
    QString textures;
    for (const evo::texture &texture : m_model.textures) {
        if (!textures.isEmpty())
            textures += qLit(", ");
        textures += QString::fromStdString(texture.name);
    }
    emit message(qLit("%1  %2 个网格  %3 顶点  %4 三角面  贴图 %5")
                     .arg(QFileInfo(path).fileName())
                     .arg(m_model.meshes.size())
                     .arg(vertices)
                     .arg(triangles)
                     .arg(textures.isEmpty() ? qLit("无") : textures));
}
