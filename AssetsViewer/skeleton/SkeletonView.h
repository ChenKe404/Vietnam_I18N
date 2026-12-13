#ifndef SKELETONVIEW_H
#define SKELETONVIEW_H

#include "View3D.h"
#include "skel.h"

#include <vector>

class SkeletonView : public View3D
{
    Q_OBJECT
public:
    explicit SkeletonView(QWidget *parent = nullptr);

    void setSkeleton(const skel &skeleton);
    void clearSkeleton();
    void setTime(float time);

protected:
    void initializeGL() override;
    void paintGL() override;

private:
    void frameSkeleton();
    void applyTime();

    skel m_skeleton;
    std::vector<vec3f> m_points;
    std::vector<skel::key> m_samples;
    float m_time = 0.f;
};

#endif
