#include "mainwindow.h"
#include "./ui_mainwindow.h"

#include "TextureZone.h"
#include "ModelZone.h"
#include "SkeletonZone.h"
#include "MapZone.h"

#include <QStatusBar>
#include <QTabWidget>
#include "util.hpp"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    addZone();
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::addZone()
{
    auto *zone = new TextureZone(ui->pages);
    const int index = ui->pages->addTab(zone, qLit("纹理"));
    connect(zone, &TextureZone::message, this, [this](const QString &text) {
        statusBar()->showMessage(text);
    });
    connect(zone, &TextureZone::titleChanged, this, [this, zone](const QString &title) {
        const int tab = ui->pages->indexOf(zone);
        if (tab >= 0)
            ui->pages->setTabText(tab, title);
    });
    ui->pages->setCurrentIndex(index);

    auto *models = new ModelZone(ui->pages);
    ui->pages->addTab(models, qLit("模型"));
    connect(models, &ModelZone::message, this, [this](const QString &text) {
        statusBar()->showMessage(text);
    });
    connect(models, &ModelZone::titleChanged, this, [this, models](const QString &title) {
        const int tab = ui->pages->indexOf(models);
        if (tab >= 0)
            ui->pages->setTabText(tab, title);
    });

    auto *skeletons = new SkeletonZone(ui->pages);
    ui->pages->addTab(skeletons, qLit("骨骼"));
    connect(skeletons, &SkeletonZone::message, this, [this](const QString &text) {
        statusBar()->showMessage(text);
    });
    connect(skeletons, &SkeletonZone::titleChanged, this, [this, skeletons](const QString &title) {
        const int tab = ui->pages->indexOf(skeletons);
        if (tab >= 0)
            ui->pages->setTabText(tab, title);
    });

    auto *maps = new MapZone(ui->pages);
    ui->pages->addTab(maps, qLit("地图"));
    connect(maps, &MapZone::message, this, [this](const QString &text) {
        statusBar()->showMessage(text);
    });
    connect(maps, &MapZone::titleChanged, this, [this, maps](const QString &title) {
        const int tab = ui->pages->indexOf(maps);
        if (tab >= 0)
            ui->pages->setTabText(tab, title);
    });
}
