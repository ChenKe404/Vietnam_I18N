#ifndef MAPZONE_H
#define MAPZONE_H

#include "env.h"

#include <QMenu>
#include <QModelIndex>
#include <QWidget>

#include <unordered_map>

class QStandardItemModel;

namespace Ui {
class MapZone;
}

class MapZone : public QWidget
{
    Q_OBJECT
public:
    explicit MapZone(QWidget *parent = nullptr);
    ~MapZone();

signals:
    void message(const QString &text);
    void titleChanged(const QString &title);

private:
    void openMap();
    void loadMap(const QString &path);
    void fillObjectTree(const std::unordered_map<sstr, QString> &modelTips);
    void onObjectClicked(const QModelIndex &index);
    void onObjectDoubleClicked(const QModelIndex &index);
    std::vector<int> instancesOf(const QModelIndex &index) const;

    Ui::MapZone *ui;
    QMenu _menu;
    QStandardItemModel *m_objects = nullptr;
    env::file m_scene;
};

#endif
