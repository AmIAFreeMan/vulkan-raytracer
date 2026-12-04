#pragma once

#include "scene/SceneManager.h"

enum class GizmoAxis {
    NONE = 0,
    X = 1,
    Y = 2,
    Z = 3,
    CENTER = 4
};

class UIMath {
public:
    UIMath(int viewWidth, int viewHeight);

    void setViewportSize(int viewWidth, int viewHeight);

    bool projectToScreen(Vector3 worldPos, Vector3 camPos, float camYaw, float camPitch,
                         float& outX, float& outY) const;

    void screenToRay(float sx, float sy, Vector3 camPos, float camYaw, float camPitch,
                     Vector3& outOrigin, Vector3& outDir) const;

    int pickSceneObject(Vector3 rayOrigin, Vector3 rayDir, const SceneManager& scene) const;

    GizmoAxis hitTestGizmo(float mx, float my, const SceneObject& obj,
                           Vector3 camPos, float camYaw, float camPitch) const;

private:
    int width;
    int height;
};