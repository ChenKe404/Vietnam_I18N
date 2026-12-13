#include "MapView.h"

#include <QOpenGLContext>
#include <QOpenGLExtraFunctions>
#include <QOpenGLFramebufferObject>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace {
const char *kVertex =
    "attribute vec3 position;\n"
    "attribute vec3 normal;\n"
    "attribute vec2 uv;\n"
    "uniform mat4 mvp;\n"
    "uniform mat3 normalMatrix;\n"
    "varying vec3 vNormal;\n"
    "varying vec2 vUv;\n"
    "void main() {\n"
    "  vNormal = normalize(normalMatrix * normal);\n"
    "  vUv = uv;\n"
    "  gl_Position = mvp * vec4(position, 1.0);\n"
    "}\n";

const char *kFragment =
    "varying vec3 vNormal;\n"
    "varying vec2 vUv;\n"
    "uniform vec3 color;\n"
    "uniform sampler2D albedo;\n"
    "uniform int useTexture;\n"
    "uniform int alphaCutout;\n"
    "void main() {\n"
    "  vec3 light = normalize(vec3(0.35, 0.85, 0.25));\n"
    "  float shade = 0.45 + 0.55 * max(dot(normalize(vNormal), light), 0.0);\n"
    "  vec4 texel = vec4(color, 1.0);\n"
    "  if (useTexture != 0)\n"
    "    texel = texture2D(albedo, vUv);\n"
    "  if (alphaCutout != 0 && texel.a < 0.5)\n"
    "    discard;\n"
    "  gl_FragColor = vec4(texel.rgb * shade, 1.0);\n"
    "}\n";

const char *kMaskVertex =
    "attribute vec3 position;\n"
    "attribute vec2 uv;\n"
    "uniform mat4 mvp;\n"
    "varying vec2 vUv;\n"
    "void main() {\n"
    "  vUv = uv;\n"
    "  gl_Position = mvp * vec4(position, 1.0);\n"
    "}\n";

const char *kMaskFragment =
    "varying vec2 vUv;\n"
    "uniform sampler2D albedo;\n"
    "uniform int useTexture;\n"
    "uniform int alphaCutout;\n"
    "void main() {\n"
    "  if (alphaCutout != 0 && useTexture != 0 && texture2D(albedo, vUv).a < 0.5)\n"
    "    discard;\n"
    "  gl_FragColor = vec4(1.0);\n"
    "}\n";

const char *kOutlineVertex =
    "attribute vec2 position;\n"
    "attribute vec2 uv;\n"
    "varying vec2 vUv;\n"
    "void main() {\n"
    "  vUv = uv;\n"
    "  gl_Position = vec4(position, 0.0, 1.0);\n"
    "}\n";

// 掩码邻域膨胀后丢掉本体，留下固定像素宽度的轮廓。
const char *kOutlineFragment =
    "uniform sampler2D mask;\n"
    "uniform vec2 texel;\n"
    "varying vec2 vUv;\n"
    "void main() {\n"
    "  if (texture2D(mask, vUv).r > 0.5)\n"
    "    discard;\n"
    "  float hit = 0.0;\n"
    "  for (int y = -2; y <= 2; ++y) {\n"
    "    for (int x = -2; x <= 2; ++x) {\n"
    "      if (x == 0 && y == 0)\n"
    "        continue;\n"
    "      vec2 offset = vec2(float(x) * texel.x, float(y) * texel.y);\n"
    "      hit = max(hit, texture2D(mask, vUv + offset).r);\n"
    "    }\n"
    "  }\n"
    "  if (hit < 0.5)\n"
    "    discard;\n"
    "  gl_FragColor = vec4(0.55, 0.84, 1.0, 1.0);\n"
    "}\n";

const float kPi = 3.1415926f;

void modelMatrix(const env::instance &item, float *out)
{
    const float rx = item.rotation.x * kPi / 180.f;
    const float ry = item.rotation.y * kPi / 180.f;
    const float rz = item.rotation.z * kPi / 180.f;
    const float cx = std::cos(rx);
    const float sx = std::sin(rx);
    const float cy = std::cos(ry);
    const float sy = std::sin(ry);
    const float cz = std::cos(rz);
    const float sz = std::sin(rz);
    // 欧拉角 ZYX，与关卡实例的 rx ry rz 顺序一致。
    const float r00 = cy * cz;
    const float r01 = sx * sy * cz - cx * sz;
    const float r02 = cx * sy * cz + sx * sz;
    const float r10 = cy * sz;
    const float r11 = sx * sy * sz + cx * cz;
    const float r12 = cx * sy * sz - sx * cz;
    const float r20 = -sy;
    const float r21 = sx * cy;
    const float r22 = cx * cy;
    const float scaleX = item.scale.x == 0.f ? 1.f : item.scale.x;
    const float scaleY = item.scale.y == 0.f ? 1.f : item.scale.y;
    const float scaleZ = item.scale.z == 0.f ? 1.f : item.scale.z;
    out[0] = r00 * scaleX;
    out[1] = r10 * scaleX;
    out[2] = r20 * scaleX;
    out[3] = 0.f;
    out[4] = r01 * scaleY;
    out[5] = r11 * scaleY;
    out[6] = r21 * scaleY;
    out[7] = 0.f;
    out[8] = r02 * scaleZ;
    out[9] = r12 * scaleZ;
    out[10] = r22 * scaleZ;
    out[11] = 0.f;
    out[12] = item.position.x;
    out[13] = item.position.y;
    out[14] = item.position.z;
    out[15] = 1.f;
}

void transformPoint(const float *matrix, float x, float y, float z, float *out)
{
    out[0] = matrix[0] * x + matrix[4] * y + matrix[8] * z + matrix[12];
    out[1] = matrix[1] * x + matrix[5] * y + matrix[9] * z + matrix[13];
    out[2] = matrix[2] * x + matrix[6] * y + matrix[10] * z + matrix[14];
}

float columnScale(const float *matrix, int column)
{
    const float x = matrix[column * 4];
    const float y = matrix[column * 4 + 1];
    const float z = matrix[column * 4 + 2];
    return std::sqrt(x * x + y * y + z * z);
}

void colorOf(const sstr &name, float *color)
{
    u32 hash = 2166136261u;
    for (unsigned char ch : name) {
        hash ^= ch;
        hash *= 16777619u;
    }
    const float palette[][3] = {
        {0.62f, 0.58f, 0.42f},
        {0.42f, 0.55f, 0.38f},
        {0.55f, 0.50f, 0.40f},
        {0.48f, 0.52f, 0.46f},
        {0.58f, 0.46f, 0.36f},
        {0.40f, 0.48f, 0.44f},
    };
    const float *picked = palette[hash % 6];
    color[0] = picked[0];
    color[1] = picked[1];
    color[2] = picked[2];
}
}

MapView::MapView(QWidget *parent)
    : View3D(parent)
{
    setClearColor(0.10f, 0.13f, 0.11f);
}

MapView::~MapView()
{
    if (!m_mask && m_gpuTextures.empty())
        return;
    makeCurrent();
    releaseGpu();
    doneCurrent();
}

void MapView::releaseGpu()
{
    if (!m_gpuTextures.empty()) {
        glDeleteTextures(static_cast<GLsizei>(m_gpuTextures.size()), m_gpuTextures.data());
        m_gpuTextures.clear();
    }
    delete m_mask;
    m_mask = nullptr;
}

void MapView::clearScene()
{
    m_source.clear();
    m_modelOf.clear();
    m_instances.clear();
    m_textures.clear();
    m_meshes.clear();
    m_highlight.clear();
    m_bake = false;
    update();
}

void MapView::setAlphaCutout(bool enabled)
{
    if (m_alphaCutout == enabled)
        return;
    m_alphaCutout = enabled;
    update();
}

void MapView::setHighlight(const std::vector<int> &instanceIndices)
{
    m_highlight.clear();
    m_highlight.insert(instanceIndices.begin(), instanceIndices.end());
    update();
}

void MapView::focusInstances(const std::vector<int> &instanceIndices)
{
    if (m_bake) {
        makeCurrent();
        releaseGpu();
        bakeScene();
    }
    std::unordered_set<int> wanted(instanceIndices.begin(), instanceIndices.end());
    bool any = false;
    float lo[3] = {};
    float hi[3] = {};
    const float corners[8][3] = {
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1},
    };
    for (const Mesh &mesh : m_meshes) {
        const float span[3] = {
            mesh.localMax[0] - mesh.localMin[0],
            mesh.localMax[1] - mesh.localMin[1],
            mesh.localMax[2] - mesh.localMin[2],
        };
        for (const Mesh::Item &item : mesh.items) {
            if (wanted.count(item.instance) == 0)
                continue;
            for (const float *corner : corners) {
                float point[3];
                transformPoint(
                    item.matrix,
                    mesh.localMin[0] + span[0] * corner[0],
                    mesh.localMin[1] + span[1] * corner[1],
                    mesh.localMin[2] + span[2] * corner[2],
                    point);
                if (!any) {
                    lo[0] = hi[0] = point[0];
                    lo[1] = hi[1] = point[1];
                    lo[2] = hi[2] = point[2];
                    any = true;
                } else {
                    for (int axis = 0; axis < 3; ++axis) {
                        lo[axis] = std::min(lo[axis], point[axis]);
                        hi[axis] = std::max(hi[axis], point[axis]);
                    }
                }
            }
        }
    }
    if (!any)
        return;
    focusBounds(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], 1.15f);
    update();
}

void MapView::setScene(std::vector<evo::file> models, const std::vector<int> &modelOfInstance, const std::vector<env::instance> &instances, std::vector<std::unordered_map<u32, std::shared_ptr<MapTexture>>> textures)
{
    m_source = std::move(models);
    m_modelOf = modelOfInstance;
    m_instances = instances;
    m_textures = std::move(textures);
    m_highlight.clear();
    m_meshes.clear();
    frameScene();
    m_bake = true;
    update();
}

void MapView::frameScene()
{
    bool any = false;
    float lo[3] = {};
    float hi[3] = {};
    const float corners[8][3] = {
        {0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {1, 1, 0},
        {0, 0, 1}, {1, 0, 1}, {0, 1, 1}, {1, 1, 1},
    };
    const usz count = std::min(m_modelOf.size(), m_instances.size());
    for (usz i = 0; i < count; ++i) {
        const int index = m_modelOf[i];
        if (index < 0 || index >= static_cast<int>(m_source.size()))
            continue;
        float matrix[16];
        modelMatrix(m_instances[i], matrix);
        const evo::file &model = m_source[static_cast<usz>(index)];
        const float span[3] = {
            model.bounds_max.x - model.bounds_min.x,
            model.bounds_max.y - model.bounds_min.y,
            model.bounds_max.z - model.bounds_min.z,
        };
        for (const float *corner : corners) {
            float point[3];
            transformPoint(
                matrix,
                model.bounds_min.x + span[0] * corner[0],
                model.bounds_min.y + span[1] * corner[1],
                model.bounds_min.z + span[2] * corner[2],
                point);
            if (!any) {
                lo[0] = hi[0] = point[0];
                lo[1] = hi[1] = point[1];
                lo[2] = hi[2] = point[2];
                any = true;
            } else {
                for (int axis = 0; axis < 3; ++axis) {
                    lo[axis] = std::min(lo[axis], point[axis]);
                    hi[axis] = std::max(hi[axis], point[axis]);
                }
            }
        }
    }
    if (!any) {
        frameBounds(-1.f, -1.f, -1.f, 1.f, 1.f, 1.f, 40.f, 32.f, 1.8f);
        return;
    }
    frameBounds(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2], 40.f, 32.f, 1.8f);
}

void MapView::bakeScene()
{
    m_meshes.clear();
    m_meshes.reserve(m_source.size());
    struct Placed {
        env::instance item;
        int instance = -1;
    };
    std::vector<std::vector<Placed>> byModel(m_source.size());
    const usz count = std::min(m_modelOf.size(), m_instances.size());
    for (usz i = 0; i < count; ++i) {
        const int index = m_modelOf[i];
        if (index >= 0 && index < static_cast<int>(m_source.size()))
            byModel[static_cast<usz>(index)].push_back({m_instances[i], static_cast<int>(i)});
    }
    for (usz modelIndex = 0; modelIndex < m_source.size(); ++modelIndex) {
        if (byModel[modelIndex].empty())
            continue;
        const evo::file &model = m_source[modelIndex];
        Mesh mesh;
        colorOf(model.name, mesh.color);
        float lo[3] = {};
        float hi[3] = {};
        bool any = false;
        std::unordered_map<u32, std::shared_ptr<MapTexture>> *page = nullptr;
        if (modelIndex < m_textures.size())
            page = &m_textures[modelIndex];
        std::unordered_map<u32, unsigned> gpuOfHash;
        for (const evo::mesh &part : model.meshes) {
            Mesh::Part baked;
            const auto gpu = page ? gpuOfHash.find(part.texture_hash) : gpuOfHash.end();
            if (page && gpu != gpuOfHash.end())
                baked.texture = gpu->second;
            else if (page) {
                const auto image = page->find(part.texture_hash);
                if (image != page->end() && image->second && !image->second->rgba.empty()) {
                    GLuint handle = 0;
                    glGenTextures(1, &handle);
                    glBindTexture(GL_TEXTURE_2D, handle);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
                    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image->second->width, image->second->height, 0, GL_RGBA, GL_UNSIGNED_BYTE, image->second->rgba.data());
                    glBindTexture(GL_TEXTURE_2D, 0);
                    m_gpuTextures.push_back(handle);
                    gpuOfHash.emplace(part.texture_hash, handle);
                    baked.texture = handle;
                } else {
                    gpuOfHash.emplace(part.texture_hash, 0);
                }
            }
            for (u32 index : part.triangles) {
                if (index >= part.vertices.size())
                    continue;
                const evo::vertex &vertex = part.vertices[index];
                baked.positions.push_back(vertex.position.x);
                baked.positions.push_back(vertex.position.y);
                baked.positions.push_back(vertex.position.z);
                baked.normals.push_back(vertex.normal.x);
                baked.normals.push_back(vertex.normal.y);
                baked.normals.push_back(vertex.normal.z);
                baked.uvs.push_back(vertex.uv.x);
                baked.uvs.push_back(1.f - vertex.uv.y);
                if (!any) {
                    lo[0] = hi[0] = vertex.position.x;
                    lo[1] = hi[1] = vertex.position.y;
                    lo[2] = hi[2] = vertex.position.z;
                    any = true;
                } else {
                    lo[0] = std::min(lo[0], vertex.position.x);
                    lo[1] = std::min(lo[1], vertex.position.y);
                    lo[2] = std::min(lo[2], vertex.position.z);
                    hi[0] = std::max(hi[0], vertex.position.x);
                    hi[1] = std::max(hi[1], vertex.position.y);
                    hi[2] = std::max(hi[2], vertex.position.z);
                }
            }
            if (!baked.positions.empty())
                mesh.parts.push_back(std::move(baked));
        }
        if (!any)
            continue;
        mesh.localMin[0] = lo[0];
        mesh.localMin[1] = lo[1];
        mesh.localMin[2] = lo[2];
        mesh.localMax[0] = hi[0];
        mesh.localMax[1] = hi[1];
        mesh.localMax[2] = hi[2];
        mesh.localCenter[0] = (lo[0] + hi[0]) * 0.5f;
        mesh.localCenter[1] = (lo[1] + hi[1]) * 0.5f;
        mesh.localCenter[2] = (lo[2] + hi[2]) * 0.5f;
        const float dx = hi[0] - lo[0];
        const float dy = hi[1] - lo[1];
        const float dz = hi[2] - lo[2];
        mesh.localRadius = std::max(0.5f, std::sqrt(dx * dx + dy * dy + dz * dz) * 0.5f);
        mesh.items.reserve(byModel[modelIndex].size());
        for (const Placed &item : byModel[modelIndex]) {
            Mesh::Item placed;
            modelMatrix(item.item, placed.matrix);
            transformPoint(placed.matrix, mesh.localCenter[0], mesh.localCenter[1], mesh.localCenter[2], placed.worldCenter);
            const float scale = std::max(columnScale(placed.matrix, 0), std::max(columnScale(placed.matrix, 1), columnScale(placed.matrix, 2)));
            placed.worldRadius = mesh.localRadius * std::max(scale, 0.001f);
            placed.instance = item.instance;
            mesh.items.push_back(placed);
        }
        m_meshes.push_back(std::move(mesh));
    }
    m_source.clear();
    m_source.shrink_to_fit();
    m_modelOf.clear();
    m_instances.clear();
    m_textures.clear();
    m_bake = false;
}

void MapView::paintGL()
{
    if (m_bake) {
        releaseGpu();
        bakeScene();
    }
    if (m_meshes.empty()) {
        glClearColor(0.10f, 0.13f, 0.11f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    float projection[16];
    float view[16];
    float viewProj[16];
    float normalMatrix[9];
    float forward[3];
    // 地面扇区的包围球半径接近整张地图。按球心做近远剔除会把仍在画面里的整片地形切掉，裁剪交给投影矩阵。
    if (!beginScene(30.f, 0.002f, 12.f, projection, view, viewProj, normalMatrix, forward))
        return;

    GLuint program = glCreateProgram();
    GLuint vertexShader = glCreateShader(GL_VERTEX_SHADER);
    GLuint fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(vertexShader, 1, &kVertex, nullptr);
    glShaderSource(fragmentShader, 1, &kFragment, nullptr);
    glCompileShader(vertexShader);
    glCompileShader(fragmentShader);
    glAttachShader(program, vertexShader);
    glAttachShader(program, fragmentShader);
    glBindAttribLocation(program, 0, "position");
    glBindAttribLocation(program, 1, "normal");
    glBindAttribLocation(program, 2, "uv");
    glLinkProgram(program);
    glUseProgram(program);
    const GLint mvpLoc = glGetUniformLocation(program, "mvp");
    const GLint colorLoc = glGetUniformLocation(program, "color");
    const GLint albedoLoc = glGetUniformLocation(program, "albedo");
    const GLint useTextureLoc = glGetUniformLocation(program, "useTexture");
    glUniform1i(albedoLoc, 0);
    glUniform1i(glGetUniformLocation(program, "alphaCutout"), m_alphaCutout ? 1 : 0);
    glUniformMatrix3fv(glGetUniformLocation(program, "normalMatrix"), 1, GL_FALSE, normalMatrix);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glEnableVertexAttribArray(2);
    glActiveTexture(GL_TEXTURE0);

    for (const Mesh &mesh : m_meshes) {
        if (mesh.parts.empty())
            continue;
        glUniform3fv(colorLoc, 1, mesh.color);
        for (const Mesh::Item &item : mesh.items) {
            float modelView[16];
            multiply(view, item.matrix, modelView);
            float clip[16];
            multiply(projection, modelView, clip);
            glUniformMatrix4fv(mvpLoc, 1, GL_FALSE, clip);
            for (const Mesh::Part &part : mesh.parts) {
                glUniform1i(useTextureLoc, part.texture != 0 ? 1 : 0);
                if (part.texture != 0)
                    glBindTexture(GL_TEXTURE_2D, part.texture);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, part.positions.data());
                glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, part.normals.data());
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, part.uvs.data());
                glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(part.positions.size() / 3));
            }
        }
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisableVertexAttribArray(2);
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    glDeleteProgram(program);

    if (!m_highlight.empty())
        drawScreenOutline(projection, view);
}

void MapView::drawScreenOutline(const float *projection, const float *view)
{
    GLint viewport[4] = {};
    glGetIntegerv(GL_VIEWPORT, viewport);
    const int width = viewport[2];
    const int height = viewport[3];
    if (width <= 0 || height <= 0)
        return;

    if (!m_mask || m_mask->width() != width || m_mask->height() != height) {
        delete m_mask;
        QOpenGLFramebufferObjectFormat format;
        format.setAttachment(QOpenGLFramebufferObject::NoAttachment);
        format.setInternalTextureFormat(GL_RGBA);
        m_mask = new QOpenGLFramebufferObject(width, height, format);
        if (!m_mask->isValid()) {
            delete m_mask;
            m_mask = nullptr;
            context()->extraFunctions()->glBindFramebuffer(GL_FRAMEBUFFER, defaultFramebufferObject());
            return;
        }
    }

    const GLuint widgetFbo = defaultFramebufferObject();
    m_mask->bind();
    glViewport(0, 0, width, height);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);

    GLuint maskProgram = glCreateProgram();
    GLuint maskVertex = glCreateShader(GL_VERTEX_SHADER);
    GLuint maskFragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(maskVertex, 1, &kMaskVertex, nullptr);
    glShaderSource(maskFragment, 1, &kMaskFragment, nullptr);
    glCompileShader(maskVertex);
    glCompileShader(maskFragment);
    glAttachShader(maskProgram, maskVertex);
    glAttachShader(maskProgram, maskFragment);
    glBindAttribLocation(maskProgram, 0, "position");
    glBindAttribLocation(maskProgram, 1, "uv");
    glLinkProgram(maskProgram);
    glUseProgram(maskProgram);
    const GLint maskMvp = glGetUniformLocation(maskProgram, "mvp");
    const GLint maskUseTexture = glGetUniformLocation(maskProgram, "useTexture");
    glUniform1i(glGetUniformLocation(maskProgram, "albedo"), 0);
    glUniform1i(glGetUniformLocation(maskProgram, "alphaCutout"), m_alphaCutout ? 1 : 0);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glActiveTexture(GL_TEXTURE0);
    for (const Mesh &mesh : m_meshes) {
        if (mesh.parts.empty())
            continue;
        bool selected = false;
        for (const Mesh::Item &item : mesh.items) {
            if (m_highlight.count(item.instance) != 0) {
                selected = true;
                break;
            }
        }
        if (!selected)
            continue;
        for (const Mesh::Item &item : mesh.items) {
            if (m_highlight.count(item.instance) == 0)
                continue;
            float modelView[16];
            multiply(view, item.matrix, modelView);
            float clip[16];
            multiply(projection, modelView, clip);
            glUniformMatrix4fv(maskMvp, 1, GL_FALSE, clip);
            for (const Mesh::Part &part : mesh.parts) {
                glUniform1i(maskUseTexture, part.texture != 0 ? 1 : 0);
                if (part.texture != 0)
                    glBindTexture(GL_TEXTURE_2D, part.texture);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, part.positions.data());
                glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 0, part.uvs.data());
                glDrawArrays(GL_TRIANGLES, 0, static_cast<int>(part.positions.size() / 3));
            }
        }
    }
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDeleteShader(maskVertex);
    glDeleteShader(maskFragment);
    glDeleteProgram(maskProgram);

    context()->extraFunctions()->glBindFramebuffer(GL_FRAMEBUFFER, widgetFbo);
    glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    glBindTexture(GL_TEXTURE_2D, m_mask->texture());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    GLuint outlineProgram = glCreateProgram();
    GLuint outlineVertex = glCreateShader(GL_VERTEX_SHADER);
    GLuint outlineFragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(outlineVertex, 1, &kOutlineVertex, nullptr);
    glShaderSource(outlineFragment, 1, &kOutlineFragment, nullptr);
    glCompileShader(outlineVertex);
    glCompileShader(outlineFragment);
    glAttachShader(outlineProgram, outlineVertex);
    glAttachShader(outlineProgram, outlineFragment);
    glBindAttribLocation(outlineProgram, 0, "position");
    glBindAttribLocation(outlineProgram, 1, "uv");
    glLinkProgram(outlineProgram);
    glUseProgram(outlineProgram);
    glUniform1i(glGetUniformLocation(outlineProgram, "mask"), 0);
    glUniform2f(glGetUniformLocation(outlineProgram, "texel"), 1.f / float(width), 1.f / float(height));

    const float quad[] = {
        -1.f, -1.f, 0.f, 0.f,
        1.f, -1.f, 1.f, 0.f,
        -1.f, 1.f, 0.f, 1.f,
        1.f, 1.f, 1.f, 1.f,
    };
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, quad);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 4, quad + 2);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDeleteShader(outlineVertex);
    glDeleteShader(outlineFragment);
    glDeleteProgram(outlineProgram);
    glEnable(GL_DEPTH_TEST);
}
