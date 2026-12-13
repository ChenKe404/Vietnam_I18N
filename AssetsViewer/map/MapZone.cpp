#include "MapZone.h"
#include "ui_MapZone.h"

#include "evo.h"
#include "image.h"

#include <QApplication>
#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QProgressDialog>
#include <QStandardItemModel>

#include <cctype>
#include <memory>
#include <unordered_map>
#include <unordered_set>

#include "util.hpp"

namespace {
fs::path modelDirectory(const fs::path &envPath)
{
    const fs::path textDir = envPath.parent_path();
    if (textDir.filename() == "text")
        return textDir.parent_path() / "model";
    return textDir / "model";
}

fs::path textureDirectory(const fs::path &modelDir)
{
    return modelDir.parent_path() / "texture";
}

sstr textureLeaf(const sstr &name)
{
    sstr leaf(name);
    const auto slash = leaf.find_last_of("/\\");
    if (slash != sstr::npos)
        leaf.erase(0, slash + 1);
    if (leaf.size() > 4) {
        const sstr ext = leaf.substr(leaf.size() - 4);
        if (ext == ".dds" || ext == ".DDS" || ext == ".bmp" || ext == ".BMP")
            leaf.resize(leaf.size() - 4);
    }
    return leaf;
}

bool hashFileName(const fs::path &path, sstr *hex)
{
    const sstr stem = path.stem().u8string();
    if (stem.size() != 8)
        return false;
    for (unsigned char ch : stem) {
        if (!std::isxdigit(ch))
            return false;
    }
    *hex = stem;
    for (char &ch : *hex)
        ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    return true;
}

fs::path findNamedTexture(const fs::path &directory, const sstr &leaf)
{
    static const char *extensions[] = {".dds", ".bmp", ".png", ".tga", ".jpg"};
    for (const char *ext : extensions) {
        const fs::path path = directory / fs::u8path(leaf + ext);
        if (fs::exists(path))
            return path;
    }
    return {};
}

fs::path claimHashedTexture(const fs::path &directory, const sstr &leaf, std::unordered_map<sstr, fs::path> *hashed, int *renamed)
{
    const sstr key = env::hashStem(leaf + ".dds");
    const auto known = hashed->find(key);
    if (known == hashed->end())
        return {};
    const fs::path source = known->second;
    hashed->erase(known);
    const sstr ext = source.extension().u8string();
    const fs::path target = directory / fs::u8path(leaf + (ext.empty() ? ".dds" : ext));
    std::error_code error;
    fs::rename(source, target, error);
    if (error) {
        hashed->emplace(key, source);
        return {};
    }
    if (renamed)
        ++*renamed;
    return target;
}

fs::path findTexture(const fs::path &directory, const sstr &name, std::unordered_map<sstr, fs::path> *hashed, int *renamed)
{
    const sstr leaf = textureLeaf(name);
    if (leaf.empty() || directory.empty())
        return {};
    const fs::path named = findNamedTexture(directory, leaf);
    if (!named.empty())
        return named;
    if (!hashed)
        return {};
    return claimHashedTexture(directory, leaf, hashed, renamed);
}

std::shared_ptr<MapTexture> loadTextureImage(const fs::path &path)
{
    ck::image image;
    if (!image.load(path.u8string()) || !image.valid() || image.width() == 0 || image.height() == 0)
        return {};
    auto page = std::make_shared<MapTexture>();
    page->width = static_cast<int>(image.width());
    page->height = static_cast<int>(image.height());
    page->rgba.resize(static_cast<usz>(page->width) * page->height * 4);
    image.read([&](const argb &color, u16 x, u16 y) {
        const usz at = (static_cast<usz>(y) * page->width + x) * 4;
        page->rgba[at] = color.r();
        page->rgba[at + 1] = color.g();
        page->rgba[at + 2] = color.b();
        page->rgba[at + 3] = color.a();
    });
    return page;
}

fs::path findModel(const fs::path &directory, const sstr &name, const std::unordered_map<sstr, fs::path> *hashed)
{
    if (name.empty() || directory.empty())
        return {};
    const fs::path direct = directory / fs::u8path(name + ".evo");
    if (fs::exists(direct))
        return direct;
    const sstr base = env::baseModel(name);
    if (base != name) {
        const fs::path parent = directory / fs::u8path(base + ".evo");
        if (fs::exists(parent))
            return parent;
    }
    if (!hashed)
        return {};
    const auto known = hashed->find(env::hashStem(name + ".evo"));
    if (known != hashed->end())
        return known->second;
    if (base != name) {
        const auto parentHash = hashed->find(env::hashStem(base + ".evo"));
        if (parentHash != hashed->end())
            return parentHash->second;
    }
    return {};
}

QString shortModelName(const sstr &name)
{
    sstr leaf(name);
    const auto slash = leaf.find_last_of("/\\");
    if (slash != sstr::npos)
        leaf.erase(0, slash + 1);
    if (leaf.size() > 4) {
        const sstr ext = leaf.substr(leaf.size() - 4);
        if (ext == ".evo" || ext == ".EVO")
            leaf.resize(leaf.size() - 4);
    }
    return QString::fromStdString(leaf);
}
}

MapZone::MapZone(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MapZone)
{
    ui->setupUi(this);
    m_objects = new QStandardItemModel(this);
    ui->tree_object->setModel(m_objects);
    ui->tree_object->setHeaderHidden(true);
    ui->tree_object->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(ui->tree_object, &QTreeView::clicked, this, &MapZone::onObjectClicked);
    connect(ui->tree_object, &QTreeView::doubleClicked, this, &MapZone::onObjectDoubleClicked);
    ui->splitter_3->setStretchFactor(0, 1);
    ui->splitter_3->setStretchFactor(1, 0);
    connect(ui->chb_alpha, &QCheckBox::toggled, ui->view, &MapView::setAlphaCutout);
    ui->view->setContextMenu(&_menu);
    connect(_menu.addAction(qLit("打开地图")), &QAction::triggered, this, &MapZone::openMap);
}

MapZone::~MapZone()
{
    delete ui;
}

void MapZone::openMap()
{
    const QString path = QFileDialog::getOpenFileName(
        this, qLit("打开地图"), QString(),
        qLit("环境 (*.env *.txt);;所有文件 (*.*)"));
    if (!path.isEmpty())
        loadMap(path);
}

void MapZone::loadMap(const QString &path)
{
    QProgressDialog progress(qLit("正在读取环境文件"), qLit("取消"), 0, 0, this);
    progress.setWindowTitle(qLit("加载地图"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.setAutoReset(false);
    progress.setValue(0);
    progress.show();
    QApplication::processEvents();
    if (progress.wasCanceled())
        return;

    env::file scene;
    std::string error;
    if (!scene.load(path.toStdString(), &error)) {
        QMessageBox::warning(this, qLit("无法打开地图"), QString::fromStdString(error));
        return;
    }
    if (progress.wasCanceled())
        return;

    const fs::path directory = modelDirectory(fs::u8path(path.toStdString()));
    std::unordered_map<sstr, fs::path> hashedModels;
    std::error_code modelScanError;
    if (fs::is_directory(directory, modelScanError)) {
        for (const fs::directory_entry &entry : fs::directory_iterator(directory, modelScanError)) {
            if (modelScanError || !entry.is_regular_file())
                continue;
            sstr hex;
            if (hashFileName(entry.path(), &hex))
                hashedModels.emplace(std::move(hex), entry.path());
        }
    }
    std::vector<int> keep(scene.instances.size(), 0);
    std::unordered_set<sstr> wanted;
    int placed = 0;
    for (usz i = 0; i < scene.instances.size(); ++i) {
        const env::instance &item = scene.instances[i];
        // 细节层 11 里，带数字后缀且没有独立文件的条目是父模型的重复层。
        // 扇区地面本身也标成 11，但模型文件存在，必须摆放。
        if (item.lod == 11 && findModel(directory, item.model, &hashedModels).empty())
            continue;
        keep[i] = 1;
        ++placed;
        wanted.insert(item.model);
    }

    progress.setLabelText(qLit("正在加载模型"));
    progress.setMaximum(std::max(1, static_cast<int>(wanted.size())));
    progress.setValue(0);

    std::vector<evo::file> models;
    std::unordered_map<sstr, int> loaded;
    std::unordered_map<sstr, QString> modelTips;
    int missing = 0;
    int step = 0;
    std::vector<int> modelOfInstance(scene.instances.size(), -1);
    for (usz i = 0; i < scene.instances.size(); ++i) {
        if (progress.wasCanceled())
            return;
        if (!keep[i])
            continue;
        const sstr &name = scene.instances[i].model;
        const auto known = loaded.find(name);
        if (known != loaded.end()) {
            modelOfInstance[i] = known->second;
            continue;
        }
        const fs::path modelPath = findModel(directory, name, &hashedModels);
        ++step;
        progress.setValue(step);
        progress.setLabelText(qLit("正在加载 %1").arg(QString::fromStdString(name)));
        QApplication::processEvents();
        if (progress.wasCanceled())
            return;
        if (modelPath.empty()) {
            ++missing;
            loaded.emplace(name, -1);
            modelTips.emplace(name, shortModelName(name));
            continue;
        }
        evo::file model;
        std::string modelError;
        const bool loadedModel = name == modelPath.stem().u8string()
            ? model.load(modelPath.u8string(), &modelError)
            : model.load(modelPath.u8string(), name, &modelError);
        if (!loadedModel || model.meshes.empty()) {
            ++missing;
            loaded.emplace(name, -1);
            modelTips.emplace(name, shortModelName(name));
            continue;
        }
        const int index = static_cast<int>(models.size());
        loaded.emplace(name, index);
        modelTips.emplace(name, shortModelName(model.name.empty() ? modelPath.stem().u8string() : model.name));
        modelOfInstance[i] = index;
        models.push_back(std::move(model));
    }
    if (progress.wasCanceled())
        return;

    int drawn = 0;
    for (int index : modelOfInstance) {
        if (index >= 0)
            ++drawn;
    }
    const int modelCount = static_cast<int>(models.size());
    const fs::path textures = textureDirectory(directory);
    std::unordered_map<sstr, fs::path> hashedTextures;
    std::error_code scanError;
    if (fs::is_directory(textures, scanError)) {
        for (const fs::directory_entry &entry : fs::directory_iterator(textures, scanError)) {
            if (scanError || !entry.is_regular_file())
                continue;
            sstr hex;
            if (hashFileName(entry.path(), &hex))
                hashedTextures.emplace(std::move(hex), entry.path());
        }
    }
    std::unordered_map<sstr, std::shared_ptr<MapTexture>> pages;
    std::vector<std::unordered_map<u32, std::shared_ptr<MapTexture>>> modelTextures(models.size());
    int textureCount = 0;
    int textureMissing = 0;
    int textureRenamed = 0;
    for (usz modelIndex = 0; modelIndex < models.size(); ++modelIndex) {
        if (progress.wasCanceled())
            return;
        for (const evo::texture &slot : models[modelIndex].textures) {
            if (slot.name.empty())
                continue;
            const sstr key = textureLeaf(slot.name);
            if (key.empty() || key == "Default" || key == "default")
                continue;
            auto known = pages.find(key);
            if (known == pages.end()) {
                const fs::path imagePath = findTexture(textures, key, &hashedTextures, &textureRenamed);
                std::shared_ptr<MapTexture> page;
                if (!imagePath.empty())
                    page = loadTextureImage(imagePath);
                if (page)
                    ++textureCount;
                else
                    ++textureMissing;
                known = pages.emplace(key, std::move(page)).first;
            }
            if (known->second)
                modelTextures[modelIndex].emplace(slot.hash, known->second);
        }
    }
    m_scene = std::move(scene);
    fillObjectTree(modelTips);
    ui->view->setScene(std::move(models), modelOfInstance, m_scene.instances, std::move(modelTextures));
    progress.close();

    emit titleChanged(qLit("地图 - %1").arg(QFileInfo(path).fileName()));
    emit message(qLit("%1  绘制 %2 / %3 个实例  模型 %4  未找到 %5  贴图 %6  未找到 %7  按哈希改名 %8")
                     .arg(QFileInfo(path).fileName())
                     .arg(drawn)
                     .arg(placed)
                     .arg(modelCount)
                     .arg(missing)
                     .arg(textureCount)
                     .arg(textureMissing)
                     .arg(textureRenamed));
}

void MapZone::fillObjectTree(const std::unordered_map<sstr, QString> &modelTips)
{
    m_objects->clear();
    std::unordered_map<sstr, QStandardItem *> roots;
    for (usz i = 0; i < m_scene.instances.size(); ++i) {
        const env::instance &item = m_scene.instances[i];
        const auto tip = modelTips.find(item.model);
        const QString modelName = tip == modelTips.end() ? shortModelName(item.model) : tip->second;
        QStandardItem *root = nullptr;
        const auto known = roots.find(item.model);
        if (known == roots.end()) {
            root = new QStandardItem(QString::fromStdString(item.model));
            root->setToolTip(modelName);
            root->setEditable(false);
            m_objects->appendRow(root);
            roots.emplace(item.model, root);
        } else {
            root = known->second;
        }
        auto *ref = new QStandardItem(qLit("引用#%1").arg(root->rowCount() + 1));
        ref->setData(static_cast<int>(i), Qt::UserRole);
        ref->setToolTip(modelName);
        ref->setEditable(false);
        root->appendRow(ref);
    }
    for (const auto &entry : roots)
        entry.second->setText(entry.second->text() + qLit("(%1)").arg(entry.second->rowCount()));
}

std::vector<int> MapZone::instancesOf(const QModelIndex &index) const
{
    std::vector<int> instances;
    if (!index.isValid())
        return instances;
    if (index.parent().isValid()) {
        instances.push_back(index.data(Qt::UserRole).toInt());
        return instances;
    }
    const int rows = m_objects->rowCount(index);
    instances.reserve(static_cast<usz>(rows));
    for (int row = 0; row < rows; ++row)
        instances.push_back(m_objects->index(row, 0, index).data(Qt::UserRole).toInt());
    return instances;
}

void MapZone::onObjectClicked(const QModelIndex &index)
{
    ui->view->setHighlight(instancesOf(index));
}

void MapZone::onObjectDoubleClicked(const QModelIndex &index)
{
    const std::vector<int> instances = instancesOf(index);
    ui->view->setHighlight(instances);
    ui->view->focusInstances(instances);
}
