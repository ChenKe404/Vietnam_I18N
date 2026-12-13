#include "ModelView.h"

#include <vector>

namespace {
const char *kVertex =
    "attribute vec3 position;\n"
    "attribute vec3 normal;\n"
    "uniform mat4 mvp;\n"
    "uniform mat3 normalMatrix;\n"
    "varying vec3 vNormal;\n"
    "void main() {\n"
    "  vNormal = normalize(normalMatrix * normal);\n"
    "  gl_Position = mvp * vec4(position, 1.0);\n"
    "}\n";

const char *kFragment =
    "varying vec3 vNormal;\n"
    "uniform vec3 color;\n"
    "void main() {\n"
    "  vec3 light = normalize(vec3(0.4, 0.8, 0.5));\n"
    "  float shade = 0.28 + 0.72 * max(dot(normalize(vNormal), light), 0.0);\n"
    "  gl_FragColor = vec4(color * shade, 1.0);\n"
    "}\n";
}

ModelView::ModelView(QWidget *parent)
    : View3D(parent)
{
    setClearColor(0.11f, 0.12f, 0.13f);
}

void ModelView::clearModel()
{
    m_model.clear();
    update();
}

void ModelView::setModel(const evo::file &model)
{
    m_model = model;
    frameModel();
    update();
}

void ModelView::frameModel()
{
    const vec3f &lo = m_model.bounds_min;
    const vec3f &hi = m_model.bounds_max;
    frameBounds(lo.x, lo.y, lo.z, hi.x, hi.y, hi.z, 35.f, 22.f, 2.6f);
}

void ModelView::paintGL()
{
    if (m_model.meshes.empty()) {
        glClearColor(0.11f, 0.12f, 0.13f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    float projection[16];
    float view[16];
    float mvp[16];
    float normalMatrix[9];
    float forward[3];
    if (!beginScene(28.f, 0.01f, 8.f, projection, view, mvp, normalMatrix, forward))
        return;

    GLuint program = glCreateProgram();
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(vs, 1, &kVertex, nullptr);
    glShaderSource(fs, 1, &kFragment, nullptr);
    glCompileShader(vs);
    glCompileShader(fs);
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glBindAttribLocation(program, 0, "position");
    glBindAttribLocation(program, 1, "normal");
    glLinkProgram(program);
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "mvp"), 1, GL_FALSE, mvp);
    glUniformMatrix3fv(glGetUniformLocation(program, "normalMatrix"), 1, GL_FALSE, normalMatrix);
    const GLint colorLoc = glGetUniformLocation(program, "color");

    const float palette[][3] = {
        {0.78f, 0.72f, 0.58f},
        {0.55f, 0.68f, 0.62f},
        {0.62f, 0.60f, 0.72f},
        {0.72f, 0.58f, 0.50f},
    };
    int meshIndex = 0;
    for (const evo::mesh &mesh : m_model.meshes) {
        if (mesh.triangles.empty()) {
            ++meshIndex;
            continue;
        }
        std::vector<float> positions;
        std::vector<float> normals;
        positions.reserve(mesh.triangles.size() * 3);
        normals.reserve(mesh.triangles.size() * 3);
        for (u32 index : mesh.triangles) {
            const evo::vertex &vertex = mesh.vertices[index];
            positions.push_back(vertex.position.x);
            positions.push_back(vertex.position.y);
            positions.push_back(vertex.position.z);
            normals.push_back(vertex.normal.x);
            normals.push_back(vertex.normal.y);
            normals.push_back(vertex.normal.z);
        }
        const float *color = palette[meshIndex % 4];
        if (!m_model.materials.empty()) {
            const evo::material &material = m_model.materials[meshIndex % m_model.materials.size()];
            if (material.color[0] > 0.01f || material.color[1] > 0.01f || material.color[2] > 0.01f)
                color = material.color;
        }
        glUniform3fv(colorLoc, 1, color);
        glEnableVertexAttribArray(0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, positions.data());
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, normals.data());
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(mesh.triangles.size()));
        ++meshIndex;
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    glDeleteProgram(program);
}
