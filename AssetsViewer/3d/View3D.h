#ifndef VIEW3D_H
#define VIEW3D_H

#include <QOpenGLFunctions>
#include <QOpenGLWidget>
#include <QPoint>

class QMenu;
class QMouseEvent;
class QWheelEvent;
class QContextMenuEvent;

// 轨道相机。左键旋转，中键沿屏幕平移，滚轮缩放。
class View3D : public QOpenGLWidget, protected QOpenGLFunctions
{
    Q_OBJECT
public:
    explicit View3D(QWidget *parent = nullptr);

    void setContextMenu(QMenu *menu);
    void frameBounds(float minX, float minY, float minZ, float maxX, float maxY, float maxZ, float yaw, float pitch, float distanceScale);
    void focusBounds(float minX, float minY, float minZ, float maxX, float maxY, float maxZ, float margin);
    void setClearColor(float red, float green, float blue);

    float yaw() const { return m_yaw; }
    float pitch() const { return m_pitch; }
    float distance() const { return m_distance; }
    const float *center() const { return m_center; }
    float radius() const { return m_radius; }

protected:
    void initializeGL() override;
    void resizeGL(int width, int height) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void wheelEvent(QWheelEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;

    // 写入投影、视图、二者乘积和视图的 3x3 法线矩阵。返回相机前向。
    bool beginScene(float fovDegrees, float nearFactor, float farFactor, float projection[16], float view[16], float viewProj[16], float normal[9], float forward[3]);
    void multiply(const float *a, const float *b, float *out) const;

private:
    void pan(const QPoint &delta);

    QMenu *m_menu = nullptr;
    float m_clear[3] = {0.11f, 0.12f, 0.13f};
    float m_yaw = 30.f;
    float m_pitch = 20.f;
    float m_distance = 4.f;
    float m_center[3] = {};
    float m_radius = 1.f;
    QPoint m_last;
};

#endif
