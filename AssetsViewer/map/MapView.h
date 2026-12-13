#ifndef MAPVIEW_H
#define MAPVIEW_H

#include "View3D.h"
#include "env.h"
#include "evo.h"

#include <memory>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class QOpenGLFramebufferObject;

struct MapTexture {
    int width = 0;
    int height = 0;
    std::vector<unsigned char> rgba;
};

class MapView : public View3D
{
    Q_OBJECT
public:
    explicit MapView(QWidget *parent = nullptr);
    ~MapView() override;

    void setScene(std::vector<evo::file> models, const std::vector<int> &modelOfInstance, const std::vector<env::instance> &instances, std::vector<std::unordered_map<u32, std::shared_ptr<MapTexture>>> textures);
    void clearScene();
    void setHighlight(const std::vector<int> &instanceIndices);
    void focusInstances(const std::vector<int> &instanceIndices);
    void setAlphaCutout(bool enabled);

protected:
    void paintGL() override;

private:
    struct Mesh {
        struct Part {
            std::vector<float> positions;
            std::vector<float> normals;
            std::vector<float> uvs;
            unsigned texture = 0;
        };
        std::vector<Part> parts;
        float color[3] = {0.5f, 0.5f, 0.5f};
        float localMin[3] = {};
        float localMax[3] = {};
        float localCenter[3] = {};
        float localRadius = 1.f;
        struct Item {
            float matrix[16];
            float worldCenter[3];
            float worldRadius = 1.f;
            int instance = -1;
        };
        std::vector<Item> items;
    };

    void frameScene();
    void bakeScene();
    void drawScreenOutline(const float *projection, const float *view);
    void releaseGpu();

    std::vector<evo::file> m_source;
    std::vector<int> m_modelOf;
    std::vector<env::instance> m_instances;
    std::vector<std::unordered_map<u32, std::shared_ptr<MapTexture>>> m_textures;
    std::vector<Mesh> m_meshes;
    std::unordered_set<int> m_highlight;
    std::vector<unsigned> m_gpuTextures;
    QOpenGLFramebufferObject *m_mask = nullptr;
    bool m_alphaCutout = false;
    bool m_bake = false;
};

#endif
