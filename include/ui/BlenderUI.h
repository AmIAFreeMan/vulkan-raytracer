#pragma once

#include <SDL2/SDL.h>
#include <string>
#include <vector>
#include <cstdint>
#include "scene/SceneManager.h"
#include "ui/UIMath.h"

enum class ToolMode {
    SELECT = 0,
    MOVE = 1
};

struct UIState {
    ToolMode toolMode = ToolMode::MOVE;
    int selectedObject = 1;
    GizmoAxis activeAxis = GizmoAxis::NONE;
    bool draggingGizmo = false;
    bool draggingObject = false;

    std::string objPathInput = "model.obj";
    bool typingPath = false;
    std::string statusMessage = "Click object to select | Drag X/Y/Z gyroscope | WASD + Arrows to move";
};

class BlenderUI {
public:
    BlenderUI(int width, int height);
    ~BlenderUI();

    void resize(int width, int height);

    bool handleEvent(const SDL_Event& event, UIState& ui, SceneManager& scene,
                     Vector3 camPos, float camYaw, float camPitch, bool& sceneDirty);

    void render(std::vector<uint8_t>& outRgba, const UIState& ui, const SceneManager& scene,
                Vector3 camPos, float camYaw, float camPitch);

private:
    int width;
    int height;
    SDL_Surface* surface = nullptr;
    SDL_Renderer* renderer = nullptr;
    UIMath uiMath;

    static constexpr int TOP_BAR_H = 30;
    static constexpr int LEFT_PANEL_W = 148;
    static constexpr int RIGHT_PANEL_W = 250;

    void rebuildSurface();
    void drawGizmo(const UIState& ui, const SceneManager& scene, Vector3 camPos, float camYaw, float camPitch);
};