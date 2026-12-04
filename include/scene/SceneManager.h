#pragma once

#include <vector>
#include <string>

struct Vector3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

enum class ObjectType {
    PLANE = 0,
    SPHERE = 1,
    CONE = 2,
    SQUARE = 3,
    CUSTOM_MESH = 4
};

// Strict 64-byte layout matching the std140 SceneBuffer in raytrace.comp
struct SceneObject {
    int type = 0;               // offset 0
    float _pad0[3]{0, 0, 0};    // offset 4..15

    Vector3 position{0, 0, 0};  // offset 16..27
    float _pad1 = 0.0f;         // offset 28..31

    Vector3 color{1, 1, 1};     // offset 32..43
    float _pad2 = 0.0f;         // offset 44..47

    float scale = 1.0f;         // offset 48..51
    int materialType = 0;       // offset 52..55 (0 = Matte, 1 = Metal)
    float roughness = 0.2f;     // offset 56..59
    int triOffset = 0;          // offset 60..63
};

struct GPUTriangle {
    float v0[4]; // xyz = vertex 0, w = triangle count for this mesh instance
    float v1[4]; // xyz = vertex 1
    float v2[4]; // xyz = vertex 2
    float n0[4]; // xyz = face normal
};

struct LoadedMesh {
    std::string sourcePath;
    std::string name;
    std::vector<GPUTriangle> baseTriangles;
};

class SceneManager {
public:
    std::vector<SceneObject> objects;
    std::vector<std::string> objectNames;
    std::vector<LoadedMesh> loadedMeshes;
    std::vector<int> objectMeshIndex;
    std::vector<GPUTriangle> allTriangles;

    void loadDefaultScene();
    void addObject(const SceneObject& obj, const std::string& name, int meshIdx = -1);
    void removeObject(int index);
    bool loadBlenderObj(const std::string& filepath, Vector3 spawnPos = {0.0f, 1.0f, 4.0f}, float scale = 1.0f);
    void rebuildTriangleBuffer();
};