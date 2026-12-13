#include "SkeletonView.h"

#include <algorithm>
#include <vector>

namespace {
const char *kVertex =
    "attribute vec3 position;\n"
    "uniform mat4 mvp;\n"
    "void main() {\n"
    "  gl_Position = mvp * vec4(position, 1.0);\n"
    "  gl_PointSize = 7.0;\n"
    "}\n";

const char *kFragment =
    "uniform vec3 color;\n"
    "void main() {\n"
    "  gl_FragColor = vec4(color, 1.0);\n"
    "}\n";
}

SkeletonView::SkeletonView(QWidget *parent)
    : View3D(parent)
{
    setClearColor(0.10f, 0.11f, 0.12f);
}

void SkeletonView::clearSkeleton()
{
    m_skeleton.clear();
    m_points.clear();
    m_samples.clear();
    m_time = 0.f;
    update();
}

void SkeletonView::setSkeleton(const skel &skeleton)
{
    m_skeleton = skeleton;
    m_time = 0.f;
    applyTime();
    frameSkeleton();
    update();
}

void SkeletonView::setTime(float time)
{
    m_time = time;
    applyTime();
    update();
}

void SkeletonView::applyTime()
{
    m_skeleton.pose(m_time, &m_points, &m_samples);
}

void SkeletonView::frameSkeleton()
{
    if (m_points.empty()) {
        frameBounds(-1.f, -1.f, -1.f, 1.f, 1.f, 1.f, 35.f, 18.f, 3.2f);
        return;
    }
    vec3f lo = m_points.front();
    vec3f hi = m_points.front();
    for (const vec3f &point : m_points) {
        lo.x = std::min(lo.x, point.x);
        lo.y = std::min(lo.y, point.y);
        lo.z = std::min(lo.z, point.z);
        hi.x = std::max(hi.x, point.x);
        hi.y = std::max(hi.y, point.y);
        hi.z = std::max(hi.z, point.z);
    }
    frameBounds(lo.x, lo.y, lo.z, hi.x, hi.y, hi.z, 35.f, 18.f, 3.2f);
}

void SkeletonView::initializeGL()
{
    View3D::initializeGL();
    glEnable(GL_PROGRAM_POINT_SIZE);
}

void SkeletonView::paintGL()
{
    if (m_points.empty()) {
        glClearColor(0.10f, 0.11f, 0.12f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        return;
    }
    float projection[16];
    float view[16];
    float mvp[16];
    float forward[3];
    if (!beginScene(28.f, 0.01f, 8.f, projection, view, mvp, nullptr, forward))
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
    glLinkProgram(program);
    glUseProgram(program);
    glUniformMatrix4fv(glGetUniformLocation(program, "mvp"), 1, GL_FALSE, mvp);
    const GLint colorLoc = glGetUniformLocation(program, "color");

    std::vector<float> joints;
    std::vector<float> links;
    std::vector<float> axes[3];
    joints.reserve(m_points.size() * 3);
    const float axisLength = std::max(0.8f, radius() * 0.35f);
    for (usz index = 0; index < m_points.size(); ++index) {
        const vec3f &point = m_points[index];
        joints.push_back(point.x);
        joints.push_back(point.y);
        joints.push_back(point.z);
        if (index > 0) {
            const vec3f &previous = m_points[index - 1];
            links.push_back(previous.x); links.push_back(previous.y); links.push_back(previous.z);
            links.push_back(point.x); links.push_back(point.y); links.push_back(point.z);
        }
        const float *rotation = index < m_samples.size() ? m_samples[index].rotation : nullptr;
        const float q[4] = {
            rotation ? rotation[0] : 0.f,
            rotation ? rotation[1] : 0.f,
            rotation ? rotation[2] : 0.f,
            rotation ? rotation[3] : 1.f,
        };
        const float basis[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
        for (int axis = 0; axis < 3; ++axis) {
            const float x = basis[axis][0];
            const float y = basis[axis][1];
            const float z = basis[axis][2];
            const float ix = q[3] * x + q[1] * z - q[2] * y;
            const float iy = q[3] * y + q[2] * x - q[0] * z;
            const float iz = q[3] * z + q[0] * y - q[1] * x;
            const float iw = -q[0] * x - q[1] * y - q[2] * z;
            const float rx = ix * q[3] + iw * -q[0] + iy * -q[2] - iz * -q[1];
            const float ry = iy * q[3] + iw * -q[1] + iz * -q[0] - ix * -q[2];
            const float rz = iz * q[3] + iw * -q[2] + ix * -q[1] - iy * -q[0];
            axes[axis].push_back(point.x);
            axes[axis].push_back(point.y);
            axes[axis].push_back(point.z);
            axes[axis].push_back(point.x + rx * axisLength);
            axes[axis].push_back(point.y + ry * axisLength);
            axes[axis].push_back(point.z + rz * axisLength);
        }
    }

    glEnableVertexAttribArray(0);
    glLineWidth(2.f);
    const float linkColor[3] = {0.93f, 0.78f, 0.42f};
    glUniform3fv(colorLoc, 1, linkColor);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, links.data());
    if (!links.empty())
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(links.size() / 3));

    const float jointColor[3] = {0.95f, 0.95f, 0.92f};
    glUniform3fv(colorLoc, 1, jointColor);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, joints.data());
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(m_points.size()));

    const float axisColor[3][3] = {{0.85f, 0.32f, 0.28f}, {0.35f, 0.75f, 0.38f}, {0.32f, 0.52f, 0.88f}};
    for (int axis = 0; axis < 3; ++axis) {
        glUniform3fv(colorLoc, 1, axisColor[axis]);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, axes[axis].data());
        glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(axes[axis].size() / 3));
    }

    glDeleteShader(vs);
    glDeleteShader(fs);
    glDeleteProgram(program);
}
