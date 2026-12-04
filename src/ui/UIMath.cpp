#include "ui/UIMath.h"
#include <cmath>
#include <algorithm>

namespace {

Vector3 rotatePointCamera(Vector3 p, Vector3 camPos, float yaw, float pitch) {
    float dx = p.x - camPos.x;
    float dy = p.y - camPos.y;
    float dz = p.z - camPos.z;

    float cy = std::cos(-yaw);
    float sy = std::sin(-yaw);
    float x1 = dx * cy + dz * sy;
    float z1 = -dx * sy + dz * cy;

    float cp = std::cos(-pitch);
    float sp = std::sin(-pitch);
    float y2 = dy * cp - z1 * sp;
    float z2 = dy * sp + z1 * cp;

    return {x1, y2, z2};
}

float distToSegment2D(float px, float py, float ax, float ay, float bx, float by) {
    float vx = bx - ax;
    float vy = by - ay;
    float wx = px - ax;
    float wy = py - ay;
    float lenSq = vx * vx + vy * vy;
    float t = (lenSq > 1e-6f) ? std::clamp((wx * vx + wy * vy) / lenSq, 0.0f, 1.0f) : 0.0f;
    float cx = ax + t * vx;
    float cy = ay + t * vy;
    return std::hypot(px - cx, py - cy);
}

} // namespace

UIMath::UIMath(int viewWidth, int viewHeight) : width(viewWidth), height(viewHeight) {}

void UIMath::setViewportSize(int viewWidth, int viewHeight) {
    if (viewWidth > 0 && viewHeight > 0) {
        width = viewWidth;
        height = viewHeight;
    }
}

bool UIMath::projectToScreen(Vector3 worldPos, Vector3 camPos, float camYaw, float camPitch,
                             float& outX, float& outY) const {
    Vector3 c = rotatePointCamera(worldPos, camPos, camYaw, camPitch);
    if (c.z <= 0.05f) return false;

    float aspect = static_cast<float>(width) / static_cast<float>(height);
    float ndcX = (c.x / c.z) / aspect;
    float ndcY = (c.y / c.z);

    outX = (ndcX * 0.5f + 0.5f) * static_cast<float>(width);
    outY = (-ndcY * 0.5f + 0.5f) * static_cast<float>(height);
    return true;
}

void UIMath::screenToRay(float sx, float sy, Vector3 camPos, float camYaw, float camPitch,
                         Vector3& outOrigin, Vector3& outDir) const {
    float aspect = static_cast<float>(width) / static_cast<float>(height);
    float u = ((sx / static_cast<float>(width)) * 2.0f - 1.0f) * aspect;
    float v = -((sy / static_cast<float>(height)) * 2.0f - 1.0f);

    float cy = std::cos(camYaw);
    float syaw = std::sin(camYaw);
    float x1 = u * cy + 1.0f * syaw;
    float z1 = -u * syaw + 1.0f * cy;

    float cp = std::cos(camPitch);
    float sp = std::sin(camPitch);
    float y2 = v * cp - z1 * sp;
    float z2 = v * sp + z1 * cp;

    float len = std::sqrt(x1 * x1 + y2 * y2 + z2 * z2);
    outOrigin = camPos;
    outDir = {x1 / len, y2 / len, z2 / len};
}

int UIMath::pickSceneObject(Vector3 ro, Vector3 rd, const SceneManager& scene) const {
    float closestT = 1e9f;
    int bestIdx = -1;

    for (size_t i = 0; i < scene.objects.size(); ++i) {
        const auto& obj = scene.objects[i];
        float t = -1.0f;

        if (obj.type == static_cast<int>(ObjectType::SPHERE)) {
            float ocx = ro.x - obj.position.x;
            float ocy = ro.y - obj.position.y;
            float ocz = ro.z - obj.position.z;
            float b = 2.0f * (ocx * rd.x + ocy * rd.y + ocz * rd.z);
            float c = (ocx * ocx + ocy * ocy + ocz * ocz) - obj.scale * obj.scale;
            float disc = b * b - 4.0f * c;
            if (disc >= 0.0f) {
                float hitT = (-b - std::sqrt(disc)) * 0.5f;
                if (hitT > 0.01f) t = hitT;
            }
        } else if (obj.type == static_cast<int>(ObjectType::SQUARE) ||
                   obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) {
            float half = (obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) ? obj.scale * 1.2f : obj.scale;
            float tmin = -1e9f, tmax = 1e9f;
            float mins[3] = {obj.position.x - half, obj.position.y - half, obj.position.z - half};
            float maxs[3] = {obj.position.x + half, obj.position.y + half, obj.position.z + half};
            float orig[3] = {ro.x, ro.y, ro.z};
            float dir[3]  = {rd.x, rd.y, rd.z};
            bool ok = true;
            for (int a = 0; a < 3; ++a) {
                if (std::abs(dir[a]) < 1e-6f) {
                    if (orig[a] < mins[a] || orig[a] > maxs[a]) { ok = false; break; }
                } else {
                    float t1 = (mins[a] - orig[a]) / dir[a];
                    float t2 = (maxs[a] - orig[a]) / dir[a];
                    if (t1 > t2) std::swap(t1, t2);
                    tmin = std::max(tmin, t1);
                    tmax = std::min(tmax, t2);
                    if (tmin > tmax) { ok = false; break; }
                }
            }
            if (ok && tmax > 0.01f) t = (tmin > 0.01f) ? tmin : tmax;
        } else if (obj.type == static_cast<int>(ObjectType::CONE)) {
            float r = obj.scale * 0.75f;
            Vector3 cPos{obj.position.x, obj.position.y + obj.scale * 0.5f, obj.position.z};
            float ocx = ro.x - cPos.x, ocy = ro.y - cPos.y, ocz = ro.z - cPos.z;
            float b = 2.0f * (ocx * rd.x + ocy * rd.y + ocz * rd.z);
            float c = (ocx * ocx + ocy * ocy + ocz * ocz) - r * r;
            float disc = b * b - 4.0f * c;
            if (disc >= 0.0f) {
                float hitT = (-b - std::sqrt(disc)) * 0.5f;
                if (hitT > 0.01f) t = hitT;
            }
        }

        if (t > 0.01f && t < closestT) {
            closestT = t;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

GizmoAxis UIMath::hitTestGizmo(float mx, float my, const SceneObject& obj,
                               Vector3 camPos, float camYaw, float camPitch) const {
    float cx, cy;
    if (!projectToScreen(obj.position, camPos, camYaw, camPitch, cx, cy)) return GizmoAxis::NONE;

    float axLen = 1.15f;
    float xx, xy, yx, yy, zx, zy;
    bool hasX = projectToScreen({obj.position.x + axLen, obj.position.y, obj.position.z}, camPos, camYaw, camPitch, xx, xy);
    bool hasY = projectToScreen({obj.position.x, obj.position.y + axLen, obj.position.z}, camPos, camYaw, camPitch, yx, yy);
    bool hasZ = projectToScreen({obj.position.x, obj.position.y, obj.position.z + axLen}, camPos, camYaw, camPitch, zx, zy);

    const float hitRadius = 11.0f;
    if (hasX && distToSegment2D(mx, my, cx, cy, xx, xy) < hitRadius) return GizmoAxis::X;
    if (hasY && distToSegment2D(mx, my, cx, cy, yx, yy) < hitRadius) return GizmoAxis::Y;
    if (hasZ && distToSegment2D(mx, my, cx, cy, zx, zy) < hitRadius) return GizmoAxis::Z;
    if (std::hypot(mx - cx, my - cy) < hitRadius) return GizmoAxis::CENTER;

    return GizmoAxis::NONE;
}