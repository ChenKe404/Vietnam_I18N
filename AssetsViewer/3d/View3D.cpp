#include "View3D.h"

#include <QContextMenuEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {
const float kPi = 3.1415926f;
}

View3D::View3D(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setFocusPolicy(Qt::StrongFocus);
}

void View3D::setContextMenu(QMenu *menu)
{
    m_menu = menu;
}

void View3D::setClearColor(float red, float green, float blue)
{
    m_clear[0] = red;
    m_clear[1] = green;
    m_clear[2] = blue;
}

void View3D::frameBounds(float minX, float minY, float minZ, float maxX, float maxY, float maxZ, float yaw, float pitch, float distanceScale)
{
    m_center[0] = (minX + maxX) * 0.5f;
    m_center[1] = (minY + maxY) * 0.5f;
    m_center[2] = (minZ + maxZ) * 0.5f;
    const float dx = maxX - minX;
    const float dy = maxY - minY;
    const float dz = maxZ - minZ;
    m_radius = std::sqrt(dx * dx + dy * dy + dz * dz) * 0.5f;
    if (m_radius < 0.25f)
        m_radius = 0.25f;
    m_distance = m_radius * distanceScale;
    m_yaw = yaw;
    m_pitch = pitch;
}

void View3D::focusBounds(float minX, float minY, float minZ, float maxX, float maxY, float maxZ, float margin)
{
    m_center[0] = (minX + maxX) * 0.5f;
    m_center[1] = (minY + maxY) * 0.5f;
    m_center[2] = (minZ + maxZ) * 0.5f;
    const float dx = maxX - minX;
    const float dy = maxY - minY;
    const float dz = maxZ - minZ;
    m_radius = std::sqrt(dx * dx + dy * dy + dz * dz) * 0.5f;
    if (m_radius < 0.25f)
        m_radius = 0.25f;

    const float yaw = m_yaw * kPi / 180.f;
    const float pitch = m_pitch * kPi / 180.f;
    const float forward[3] = {
        -std::cos(pitch) * std::sin(yaw),
        -std::sin(pitch),
        -std::cos(pitch) * std::cos(yaw),
    };
    const float upRef[3] = {0.f, 1.f, 0.f};
    float side[3] = {
        forward[1] * upRef[2] - forward[2] * upRef[1],
        forward[2] * upRef[0] - forward[0] * upRef[2],
        forward[0] * upRef[1] - forward[1] * upRef[0],
    };
    const float sideLength = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
    if (sideLength < 1.0e-6f) {
        m_distance = m_radius * 2.4f;
        return;
    }
    side[0] /= sideLength;
    side[1] /= sideLength;
    side[2] /= sideLength;
    const float up[3] = {
        side[1] * forward[2] - side[2] * forward[1],
        side[2] * forward[0] - side[0] * forward[2],
        side[0] * forward[1] - side[1] * forward[0],
    };

    const float aspect = height() > 0 ? float(width()) / float(height()) : 1.f;
    const float verticalHalf = std::tan(30.f * kPi / 180.f);
    const float horizontalHalf = verticalHalf * std::max(aspect, 0.01f);
    const float pad = std::max(1.f, margin);
    const float corners[8][3] = {
        {minX, minY, minZ}, {maxX, minY, minZ}, {minX, maxY, minZ}, {maxX, maxY, minZ},
        {minX, minY, maxZ}, {maxX, minY, maxZ}, {minX, maxY, maxZ}, {maxX, maxY, maxZ},
    };
    float distance = m_radius;
    for (const float *corner : corners) {
        const float offset[3] = {corner[0] - m_center[0], corner[1] - m_center[1], corner[2] - m_center[2]};
        const float depth = offset[0] * forward[0] + offset[1] * forward[1] + offset[2] * forward[2];
        const float screenX = offset[0] * side[0] + offset[1] * side[1] + offset[2] * side[2];
        const float screenY = offset[0] * up[0] + offset[1] * up[1] + offset[2] * up[2];
        const float fitX = std::fabs(screenX) / horizontalHalf - depth;
        const float fitY = std::fabs(screenY) / verticalHalf - depth;
        distance = std::max(distance, std::max(fitX, fitY));
    }
    m_distance = std::max(0.5f, distance * pad);
}

void View3D::initializeGL()
{
    initializeOpenGLFunctions();
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
}

void View3D::resizeGL(int width, int height)
{
    glViewport(0, 0, width, std::max(1, height));
}

void View3D::multiply(const float *a, const float *b, float *out) const
{
    for (int col = 0; col < 4; ++col) {
        for (int row = 0; row < 4; ++row) {
            out[col * 4 + row] =
                a[row] * b[col * 4] +
                a[4 + row] * b[col * 4 + 1] +
                a[8 + row] * b[col * 4 + 2] +
                a[12 + row] * b[col * 4 + 3];
        }
    }
}

bool View3D::beginScene(float fovDegrees, float nearFactor, float farFactor, float projection[16], float view[16], float viewProj[16], float normal[9], float forward[3])
{
    glClearColor(m_clear[0], m_clear[1], m_clear[2], 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    const float aspect = height() > 0 ? float(width()) / float(height()) : 1.f;
    // 近平面跟随轨道距离。按场景半径固定近平面时，镜头拉近会把眼前的地面整片切掉。
    const float nearPlane = std::max(0.05f, std::min(m_distance * 0.002f, m_radius * nearFactor));
    const float farPlane = std::max(m_distance + m_radius * farFactor, nearPlane + 1.f);
    const float top = nearPlane * std::tan(fovDegrees * kPi / 180.f);
    const float right = top * aspect;
    std::fill(projection, projection + 16, 0.f);
    projection[0] = nearPlane / right;
    projection[5] = nearPlane / top;
    projection[10] = -(farPlane + nearPlane) / (farPlane - nearPlane);
    projection[11] = -1.f;
    projection[14] = -(2.f * farPlane * nearPlane) / (farPlane - nearPlane);

    const float yaw = m_yaw * kPi / 180.f;
    const float pitch = m_pitch * kPi / 180.f;
    const float eye[3] = {
        m_center[0] + m_distance * std::cos(pitch) * std::sin(yaw),
        m_center[1] + m_distance * std::sin(pitch),
        m_center[2] + m_distance * std::cos(pitch) * std::cos(yaw),
    };
    const float toward[3] = {
        m_center[0] - eye[0],
        m_center[1] - eye[1],
        m_center[2] - eye[2],
    };
    const float length = std::sqrt(toward[0] * toward[0] + toward[1] * toward[1] + toward[2] * toward[2]);
    if (length < 1.0e-6f)
        return false;
    forward[0] = toward[0] / length;
    forward[1] = toward[1] / length;
    forward[2] = toward[2] / length;
    const float upRef[3] = {0.f, 1.f, 0.f};
    float side[3] = {
        forward[1] * upRef[2] - forward[2] * upRef[1],
        forward[2] * upRef[0] - forward[0] * upRef[2],
        forward[0] * upRef[1] - forward[1] * upRef[0],
    };
    const float sideLength = std::sqrt(side[0] * side[0] + side[1] * side[1] + side[2] * side[2]);
    if (sideLength < 1.0e-6f)
        return false;
    side[0] /= sideLength;
    side[1] /= sideLength;
    side[2] /= sideLength;
    const float up[3] = {
        side[1] * forward[2] - side[2] * forward[1],
        side[2] * forward[0] - side[0] * forward[2],
        side[0] * forward[1] - side[1] * forward[0],
    };
    std::fill(view, view + 16, 0.f);
    view[0] = side[0]; view[4] = side[1]; view[8] = side[2];
    view[1] = up[0]; view[5] = up[1]; view[9] = up[2];
    view[2] = -forward[0]; view[6] = -forward[1]; view[10] = -forward[2];
    view[12] = -(side[0] * eye[0] + side[1] * eye[1] + side[2] * eye[2]);
    view[13] = -(up[0] * eye[0] + up[1] * eye[1] + up[2] * eye[2]);
    view[14] = forward[0] * eye[0] + forward[1] * eye[1] + forward[2] * eye[2];
    view[15] = 1.f;
    multiply(projection, view, viewProj);
    if (normal) {
        normal[0] = view[0]; normal[1] = view[1]; normal[2] = view[2];
        normal[3] = view[4]; normal[4] = view[5]; normal[5] = view[6];
        normal[6] = view[8]; normal[7] = view[9]; normal[8] = view[10];
    }
    return true;
}

void View3D::mousePressEvent(QMouseEvent *event)
{
    m_last = event->pos();
}

void View3D::mouseMoveEvent(QMouseEvent *event)
{
    const QPoint delta = event->pos() - m_last;
    m_last = event->pos();
    if (event->buttons() & Qt::LeftButton) {
        m_yaw -= delta.x() * 0.4f;
        m_pitch += delta.y() * 0.3f;
        if (m_pitch > 89.f)
            m_pitch = 89.f;
        if (m_pitch < -89.f)
            m_pitch = -89.f;
        update();
    } else if (event->buttons() & Qt::MiddleButton) {
        pan(delta);
        update();
    }
}

void View3D::pan(const QPoint &delta)
{
    const float scale = m_distance * 0.0022f;
    const float yaw = m_yaw * kPi / 180.f;
    const float pitch = m_pitch * kPi / 180.f;
    const float cp = std::cos(pitch);
    const float sp = std::sin(pitch);
    const float cy = std::cos(yaw);
    const float sy = std::sin(yaw);
    const float sideX = cy;
    const float sideZ = -sy;
    const float upX = -sp * sy;
    const float upY = cp;
    const float upZ = -sp * cy;
    m_center[0] += (-sideX * delta.x() + upX * delta.y()) * scale;
    m_center[1] += upY * delta.y() * scale;
    m_center[2] += (-sideZ * delta.x() + upZ * delta.y()) * scale;
}

void View3D::wheelEvent(QWheelEvent *event)
{
    const float steps = event->angleDelta().y() / 120.f;
    m_distance *= std::pow(0.9f, steps);
    if (m_distance < 0.05f)
        m_distance = 0.05f;
    if (m_distance > m_radius * 80.f)
        m_distance = m_radius * 80.f;
    update();
}

void View3D::contextMenuEvent(QContextMenuEvent *event)
{
    if (m_menu)
        m_menu->popup(event->globalPos());
}
