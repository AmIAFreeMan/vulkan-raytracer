#include "scene/SceneManager.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <cmath>
#include <algorithm>

void SceneManager::loadDefaultScene() {
    objects.clear();
    objectNames.clear();
    objectMeshIndex.clear();
    loadedMeshes.clear();
    allTriangles.clear();

    SceneObject plane{};
    plane.type = static_cast<int>(ObjectType::PLANE);
    plane.position = { 0.0f, 0.0f, 0.0f };
    plane.color = { 0.55f, 0.55f, 0.58f };
    plane.scale = 1.0f;
    plane.materialType = 0;
    plane.roughness = 0.8f;
    addObject(plane, "Floor Plane", -1);

    SceneObject sphere{};
    sphere.type = static_cast<int>(ObjectType::SPHERE);
    sphere.position = { 0.0f, 1.0f, 5.0f };
    sphere.color = { 0.95f, 0.35f, 0.35f };
    sphere.scale = 1.0f;
    sphere.materialType = 1;
    sphere.roughness = 0.05f;
    addObject(sphere, "Chrome Sphere", -1);

    SceneObject cone{};
    cone.type = static_cast<int>(ObjectType::CONE);
    cone.position = { -2.2f, 0.0f, 4.5f };
    cone.color = { 0.25f, 0.55f, 1.0f };
    cone.scale = 1.6f;
    cone.materialType = 0;
    cone.roughness = 0.6f;
    addObject(cone, "Blue Cone", -1);

    SceneObject cube{};
    cube.type = static_cast<int>(ObjectType::SQUARE);
    cube.position = { 2.2f, 1.0f, 5.5f };
    cube.color = { 0.30f, 0.90f, 0.45f };
    cube.scale = 1.0f;
    cube.materialType = 0;
    cube.roughness = 0.5f;
    addObject(cube, "Green Cube", -1);

    rebuildTriangleBuffer();
    std::cout << "[Scene] Default scene loaded." << std::endl;
}

void SceneManager::addObject(const SceneObject& obj, const std::string& name, int meshIdx) {
    objects.push_back(obj);
    objectNames.push_back(name);
    objectMeshIndex.push_back(meshIdx);
}

void SceneManager::removeObject(int index) {
    if (index < 0 || index >= static_cast<int>(objects.size())) return;
    objects.erase(objects.begin() + index);
    objectNames.erase(objectNames.begin() + index);
    objectMeshIndex.erase(objectMeshIndex.begin() + index);
    rebuildTriangleBuffer();
}

bool SceneManager::loadBlenderObj(const std::string& filepath, Vector3 spawnPos, float scale) {
    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "[MeshLoader] Failed to open file: " << filepath << std::endl;
        return false;
    }

    std::vector<Vector3> verts;
    LoadedMesh mesh;
    mesh.sourcePath = filepath;

    size_t slashPos = filepath.find_last_of("/\\");
    mesh.name = (slashPos == std::string::npos) ? filepath : filepath.substr(slashPos + 1);

    std::string line;
    while (std::getline(file, line)) {
        if (line.size() < 2) continue;
        std::istringstream iss(line);
        std::string prefix;
        iss >> prefix;

        if (prefix == "v") {
            Vector3 v{};
            if (iss >> v.x >> v.y >> v.z) {
                verts.push_back(v);
            }
        } else if (prefix == "f") {
            std::vector<int> faceIndices;
            std::string token;
            while (iss >> token) {
                size_t slash = token.find('/');
                std::string idxStr = (slash == std::string::npos) ? token : token.substr(0, slash);
                if (idxStr.empty()) continue;
                int idx = std::stoi(idxStr);
                if (idx < 0) idx = static_cast<int>(verts.size()) + idx;
                else idx = idx - 1;
                if (idx >= 0 && idx < static_cast<int>(verts.size())) {
                    faceIndices.push_back(idx);
                }
            }

            for (size_t i = 1; i + 1 < faceIndices.size(); ++i) {
                Vector3 a = verts[faceIndices[0]];
                Vector3 b = verts[faceIndices[i]];
                Vector3 c = verts[faceIndices[i + 1]];

                Vector3 ux{b.x - a.x, b.y - a.y, b.z - a.z};
                Vector3 vx{c.x - a.x, c.y - a.y, c.z - a.z};
                Vector3 n{
                    ux.y * vx.z - ux.z * vx.y,
                    ux.z * vx.x - ux.x * vx.z,
                    ux.x * vx.y - ux.y * vx.x
                };
                float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                if (len > 1e-6f) {
                    n.x /= len; n.y /= len; n.z /= len;
                } else {
                    n = {0.0f, 1.0f, 0.0f};
                }

                GPUTriangle tri{};
                tri.v0[0] = a.x; tri.v0[1] = a.y; tri.v0[2] = a.z; tri.v0[3] = 1.0f;
                tri.v1[0] = b.x; tri.v1[1] = b.y; tri.v1[2] = b.z; tri.v1[3] = 0.0f;
                tri.v2[0] = c.x; tri.v2[1] = c.y; tri.v2[2] = c.z; tri.v2[3] = 0.0f;
                tri.n0[0] = n.x; tri.n0[1] = n.y; tri.n0[2] = n.z; tri.n0[3] = 0.0f;
                mesh.baseTriangles.push_back(tri);
            }
        }
    }

    if (mesh.baseTriangles.empty()) {
        std::cerr << "[MeshLoader] No faces found in OBJ: " << filepath << std::endl;
        return false;
    }

    int meshIdx = static_cast<int>(loadedMeshes.size());
    loadedMeshes.push_back(std::move(mesh));

    SceneObject obj{};
    obj.type = static_cast<int>(ObjectType::CUSTOM_MESH);
    obj.position = spawnPos;
    obj.color = { 0.95f, 0.72f, 0.25f };
    obj.scale = scale;
    obj.materialType = 0;
    obj.roughness = 0.35f;

    addObject(obj, loadedMeshes[meshIdx].name, meshIdx);
    rebuildTriangleBuffer();
    std::cout << "[MeshLoader] Loaded " << filepath << " (" << loadedMeshes[meshIdx].baseTriangles.size() << " tris)" << std::endl;
    return true;
}

void SceneManager::rebuildTriangleBuffer() {
    allTriangles.clear();
    for (size_t i = 0; i < objects.size(); ++i) {
        objects[i].triOffset = 0;
        if (objects[i].type == static_cast<int>(ObjectType::CUSTOM_MESH) &&
            i < objectMeshIndex.size() && objectMeshIndex[i] >= 0 &&
            objectMeshIndex[i] < static_cast<int>(loadedMeshes.size())) {
            const auto& mesh = loadedMeshes[objectMeshIndex[i]];
            int startIdx = static_cast<int>(allTriangles.size());
            int count = static_cast<int>(mesh.baseTriangles.size());
            objects[i].triOffset = startIdx;

            for (int t = 0; t < count; ++t) {
                const auto& bt = mesh.baseTriangles[t];
                GPUTriangle wt = bt;
                for (int k = 0; k < 3; ++k) {
                    float offset = (k == 0) ? objects[i].position.x : ((k == 1) ? objects[i].position.y : objects[i].position.z);
                    wt.v0[k] = bt.v0[k] * objects[i].scale + offset;
                    wt.v1[k] = bt.v1[k] * objects[i].scale + offset;
                    wt.v2[k] = bt.v2[k] * objects[i].scale + offset;
                }
                wt.v0[3] = static_cast<float>(count);
                allTriangles.push_back(wt);
            }
        }
    }
}