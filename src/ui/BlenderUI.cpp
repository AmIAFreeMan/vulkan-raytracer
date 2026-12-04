#include "ui/BlenderUI.h"
#include "ui/BitmapFont.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>

namespace {

constexpr SDL_Color BL_BG_DARK      = { 29,  29,  29, 245};
constexpr SDL_Color BL_PANEL        = { 48,  48,  48, 240};
constexpr SDL_Color BL_HEADER       = { 40,  40,  40, 245};
constexpr SDL_Color BL_WIDGET       = { 68,  68,  68, 255};
constexpr SDL_Color BL_WIDGET_HOVER = { 84,  84,  84, 255};
constexpr SDL_Color BL_ACTIVE_BLUE  = { 71, 114, 179, 255};
constexpr SDL_Color BL_BORDER       = { 20,  20,  20, 255};
constexpr SDL_Color BL_TEXT         = {229, 229, 229, 255};
constexpr SDL_Color BL_TEXT_DIM     = {165, 165, 165, 255};
constexpr SDL_Color BL_AXIS_X       = {255,  54,  83, 255};
constexpr SDL_Color BL_AXIS_Y       = {138, 219,   0, 255};
constexpr SDL_Color BL_AXIS_Z       = { 40, 144, 255, 255};
constexpr SDL_Color BL_DANGER       = {165,  55,  55, 255};

bool inRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

} // namespace

BlenderUI::BlenderUI(int w, int h) : width(w), height(h), uiMath(w, h) {
    rebuildSurface();
}

BlenderUI::~BlenderUI() {
    if (renderer) SDL_DestroyRenderer(renderer);
    if (surface) SDL_FreeSurface(surface);
}

void BlenderUI::resize(int w, int h) {
    if (w <= 0 || h <= 0) return;
    width = w;
    height = h;
    uiMath.setViewportSize(w, h);
    rebuildSurface();
}

void BlenderUI::rebuildSurface() {
    if (renderer) {
        SDL_DestroyRenderer(renderer);
        renderer = nullptr;
    }
    if (surface) {
        SDL_FreeSurface(surface);
        surface = nullptr;
    }
    surface = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ABGR8888);
    if (surface) {
        renderer = SDL_CreateSoftwareRenderer(surface);
    }
}

bool BlenderUI::handleEvent(const SDL_Event& event, UIState& ui, SceneManager& scene,
                            Vector3 camPos, float camYaw, float camPitch, bool& sceneDirty) {
    int rightX = width - RIGHT_PANEL_W;

    if (event.type == SDL_TEXTINPUT && ui.typingPath) {
        ui.objPathInput += event.text.text;
        return true;
    }

    if (event.type == SDL_KEYDOWN && ui.typingPath) {
        if (event.key.keysym.sym == SDLK_BACKSPACE && !ui.objPathInput.empty()) {
            ui.objPathInput.pop_back();
            return true;
        }
        if (event.key.keysym.sym == SDLK_RETURN || event.key.keysym.sym == SDLK_KP_ENTER) {
            ui.typingPath = false;
            SDL_StopTextInput();
            if (scene.loadBlenderObj(ui.objPathInput, {0.0f, 1.0f, 4.0f}, 1.0f)) {
                ui.selectedObject = static_cast<int>(scene.objects.size()) - 1;
                ui.statusMessage = "Loaded Blender mesh: " + ui.objPathInput;
                sceneDirty = true;
            } else {
                ui.statusMessage = "Failed to load mesh: " + ui.objPathInput;
            }
            return true;
        }
        if (event.key.keysym.sym == SDLK_ESCAPE) {
            ui.typingPath = false;
            SDL_StopTextInput();
            return true;
        }
    }

    if (event.type == SDL_MOUSEMOTION) {
        float mx = static_cast<float>(event.motion.x);
        float my = static_cast<float>(event.motion.y);

        if (ui.draggingGizmo && ui.selectedObject >= 0 && ui.selectedObject < static_cast<int>(scene.objects.size())) {
            auto& obj = scene.objects[ui.selectedObject];
            float cx, cy;
            if (uiMath.projectToScreen(obj.position, camPos, camYaw, camPitch, cx, cy)) {
                float dx = static_cast<float>(event.motion.xrel);
                float dy = static_cast<float>(event.motion.yrel);
                float sens = 0.015f;

                if (ui.activeAxis == GizmoAxis::X) {
                    float px, py;
                    if (uiMath.projectToScreen({obj.position.x + 1.0f, obj.position.y, obj.position.z}, camPos, camYaw, camPitch, px, py)) {
                        float dirX = px - cx, dirY = py - cy;
                        float len = std::hypot(dirX, dirY);
                        if (len > 1e-4f) obj.position.x += ((dx * dirX + dy * dirY) / len) * sens;
                    }
                } else if (ui.activeAxis == GizmoAxis::Y) {
                    float px, py;
                    if (uiMath.projectToScreen({obj.position.x, obj.position.y + 1.0f, obj.position.z}, camPos, camYaw, camPitch, px, py)) {
                        float dirX = px - cx, dirY = py - cy;
                        float len = std::hypot(dirX, dirY);
                        if (len > 1e-4f) obj.position.y += ((dx * dirX + dy * dirY) / len) * sens;
                    }
                } else if (ui.activeAxis == GizmoAxis::Z) {
                    float px, py;
                    if (uiMath.projectToScreen({obj.position.x, obj.position.y, obj.position.z + 1.0f}, camPos, camYaw, camPitch, px, py)) {
                        float dirX = px - cx, dirY = py - cy;
                        float len = std::hypot(dirX, dirY);
                        if (len > 1e-4f) obj.position.z += ((dx * dirX + dy * dirY) / len) * sens;
                    }
                } else if (ui.activeAxis == GizmoAxis::CENTER) {
                    obj.position.x += dx * sens * std::cos(camYaw) - dy * sens * std::sin(camYaw) * std::sin(camPitch);
                    obj.position.y -= dy * sens * std::cos(camPitch);
                    obj.position.z -= dx * sens * std::sin(camYaw);
                }

                if (obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) {
                    scene.rebuildTriangleBuffer();
                }
                sceneDirty = true;
            }
            return true;
        }

        if (ui.draggingObject && ui.selectedObject >= 0 && ui.selectedObject < static_cast<int>(scene.objects.size())) {
            Vector3 ro, rd;
            uiMath.screenToRay(mx, my, camPos, camYaw, camPitch, ro, rd);
            if (std::abs(rd.y) > 1e-4f) {
                float targetY = (scene.objects[ui.selectedObject].type == static_cast<int>(ObjectType::SPHERE))
                                    ? scene.objects[ui.selectedObject].scale
                                    : scene.objects[ui.selectedObject].position.y;
                float t = (targetY - ro.y) / rd.y;
                if (t > 0.2f && t < 50.0f) {
                    scene.objects[ui.selectedObject].position.x = std::clamp(ro.x + rd.x * t, -15.0f, 15.0f);
                    scene.objects[ui.selectedObject].position.z = std::clamp(ro.z + rd.z * t, -15.0f, 25.0f);
                    if (scene.objects[ui.selectedObject].type == static_cast<int>(ObjectType::CUSTOM_MESH)) {
                        scene.rebuildTriangleBuffer();
                    }
                    sceneDirty = true;
                }
            }
            return true;
        }
    }

    if (event.type == SDL_MOUSEBUTTONUP && event.button.button == SDL_BUTTON_LEFT) {
        if (ui.draggingGizmo || ui.draggingObject) {
            ui.draggingGizmo = false;
            ui.draggingObject = false;
            ui.activeAxis = GizmoAxis::NONE;
            ui.statusMessage = "Object placed / dropped.";
            return true;
        }
    }

    if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        int mx = event.button.x;
        int my = event.button.y;

        if (ui.typingPath) {
            ui.typingPath = false;
            SDL_StopTextInput();
        }

        if (my < TOP_BAR_H) {
            if (inRect(mx, my, 12, 5, 86, 20)) {
                ui.toolMode = ToolMode::SELECT;
                ui.statusMessage = "Mode: Select / Pick & Drop";
            } else if (inRect(mx, my, 104, 5, 96, 20)) {
                ui.toolMode = ToolMode::MOVE;
                ui.statusMessage = "Mode: Move / CAD Gyroscope";
            } else if (inRect(mx, my, 210, 5, 110, 20)) {
                scene.loadDefaultScene();
                ui.selectedObject = 1;
                ui.statusMessage = "Reset to Default Scene";
                sceneDirty = true;
            }
            return true;
        }

        if (mx < LEFT_PANEL_W) {
            int y = TOP_BAR_H + 14;
            if (inRect(mx, my, 10, y, 128, 24)) {
                SceneObject s{};
                s.type = static_cast<int>(ObjectType::SPHERE);
                s.position = {0.0f, 1.0f, 4.0f};
                s.color = {0.9f, 0.45f, 0.2f};
                s.scale = 0.8f;
                s.materialType = 0;
                scene.addObject(s, "Sphere");
                ui.selectedObject = static_cast<int>(scene.objects.size()) - 1;
                sceneDirty = true;
            } else if (inRect(mx, my, 10, y + 30, 128, 24)) {
                SceneObject b{};
                b.type = static_cast<int>(ObjectType::SQUARE);
                b.position = {0.0f, 0.8f, 4.0f};
                b.color = {0.3f, 0.75f, 0.95f};
                b.scale = 0.8f;
                b.materialType = 0;
                scene.addObject(b, "Cube");
                ui.selectedObject = static_cast<int>(scene.objects.size()) - 1;
                sceneDirty = true;
            } else if (inRect(mx, my, 10, y + 60, 128, 24)) {
                SceneObject c{};
                c.type = static_cast<int>(ObjectType::CONE);
                c.position = {0.0f, 0.0f, 4.0f};
                c.color = {0.95f, 0.8f, 0.2f};
                c.scale = 1.4f;
                c.materialType = 0;
                scene.addObject(c, "Cone");
                ui.selectedObject = static_cast<int>(scene.objects.size()) - 1;
                sceneDirty = true;
            }
            return true;
        }

        if (mx >= rightX) {
            int px = rightX + 10;
            int py = TOP_BAR_H + 30;

            for (int i = 0; i < static_cast<int>(scene.objects.size()) && i < 6; ++i) {
                if (inRect(mx, my, px, py + i * 22, RIGHT_PANEL_W - 20, 20)) {
                    ui.selectedObject = i;
                    return true;
                }
            }

            if (ui.selectedObject >= 0 && ui.selectedObject < static_cast<int>(scene.objects.size())) {
                auto& obj = scene.objects[ui.selectedObject];
                int propY = py + 6 * 22 + 12;

                float step = 0.25f;
                auto checkAxisRow = [&](int rowIdx, float& val) {
                    int ry = propY + 18 + rowIdx * 24;
                    if (inRect(mx, my, px + 130, ry, 24, 18)) { val -= step; sceneDirty = true; return true; }
                    if (inRect(mx, my, px + 158, ry, 24, 18)) { val += step; sceneDirty = true; return true; }
                    return false;
                };
                if (checkAxisRow(0, obj.position.x) ||
                    checkAxisRow(1, obj.position.y) ||
                    checkAxisRow(2, obj.position.z)) {
                    if (obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) scene.rebuildTriangleBuffer();
                    return true;
                }

                int scaleY = propY + 18 + 3 * 24 + 4;
                if (inRect(mx, my, px + 130, scaleY, 24, 18)) {
                    obj.scale = std::max(0.1f, obj.scale - 0.15f);
                    if (obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) scene.rebuildTriangleBuffer();
                    sceneDirty = true; return true;
                }
                if (inRect(mx, my, px + 158, scaleY, 24, 18)) {
                    obj.scale = std::min(8.0f, obj.scale + 0.15f);
                    if (obj.type == static_cast<int>(ObjectType::CUSTOM_MESH)) scene.rebuildTriangleBuffer();
                    sceneDirty = true; return true;
                }

                int matY = scaleY + 26;
                if (inRect(mx, my, px, matY, 120, 20)) {
                    obj.materialType = (obj.materialType == 0) ? 1 : 0;
                    sceneDirty = true; return true;
                }

                int colY = matY + 28;
                SDL_Color swatches[4] = {
                    {235, 85, 85, 255}, {85, 225, 115, 255}, {85, 145, 255, 255}, {240, 200, 75, 255}
                };
                for (int c = 0; c < 4; ++c) {
                    if (inRect(mx, my, px + c * 32, colY, 26, 20)) {
                        obj.color = {swatches[c].r / 255.0f, swatches[c].g / 255.0f, swatches[c].b / 255.0f};
                        sceneDirty = true; return true;
                    }
                }

                int loadBoxY = colY + 34;
                if (inRect(mx, my, px, loadBoxY + 16, RIGHT_PANEL_W - 20, 20)) {
                    ui.typingPath = true;
                    SDL_StartTextInput();
                    return true;
                }
                if (inRect(mx, my, px, loadBoxY + 42, 120, 22)) {
                    if (scene.loadBlenderObj(ui.objPathInput, {0.0f, 1.0f, 4.0f}, 1.0f)) {
                        ui.selectedObject = static_cast<int>(scene.objects.size()) - 1;
                        ui.statusMessage = "Loaded Blender .OBJ: " + ui.objPathInput;
                        sceneDirty = true;
                    } else {
                        ui.statusMessage = "Could not open: " + ui.objPathInput;
                    }
                    return true;
                }

                int delY = loadBoxY + 74;
                if (inRect(mx, my, px, delY, 120, 22) && scene.objects.size() > 1) {
                    scene.removeObject(ui.selectedObject);
                    ui.selectedObject = std::min(ui.selectedObject, static_cast<int>(scene.objects.size()) - 1);
                    sceneDirty = true;
                    return true;
                }
            }
            return true;
        }

        if (ui.selectedObject >= 0 && ui.selectedObject < static_cast<int>(scene.objects.size())) {
            GizmoAxis hitAxis = uiMath.hitTestGizmo(static_cast<float>(mx), static_cast<float>(my),
                                                   scene.objects[ui.selectedObject], camPos, camYaw, camPitch);
            if (hitAxis != GizmoAxis::NONE) {
                ui.activeAxis = hitAxis;
                ui.draggingGizmo = true;
                ui.statusMessage = (hitAxis == GizmoAxis::X) ? "Dragging X Axis (Red)" :
                                   (hitAxis == GizmoAxis::Y) ? "Dragging Y Axis (Green)" :
                                   (hitAxis == GizmoAxis::Z) ? "Dragging Z Axis (Blue)" : "Dragging Free";
                return true;
            }
        }

        Vector3 ro, rd;
        uiMath.screenToRay(static_cast<float>(mx), static_cast<float>(my), camPos, camYaw, camPitch, ro, rd);
        int picked = uiMath.pickSceneObject(ro, rd, scene);
        if (picked >= 0) {
            ui.selectedObject = picked;
            if (ui.toolMode == ToolMode::SELECT) {
                ui.draggingObject = true;
            }
            ui.statusMessage = "Selected: " + scene.objectNames[picked];
            return true;
        }
    }

    return false;
}

void BlenderUI::drawGizmo(const UIState& ui, const SceneManager& scene,
                           Vector3 camPos, float camYaw, float camPitch) {
    if (!renderer || ui.selectedObject < 0 || ui.selectedObject >= static_cast<int>(scene.objects.size())) return;
    const auto& obj = scene.objects[ui.selectedObject];
    if (obj.type == static_cast<int>(ObjectType::PLANE)) return;

    float cx, cy;
    if (!uiMath.projectToScreen(obj.position, camPos, camYaw, camPitch, cx, cy)) return;

    float axLen = 1.15f;
    float xx, xy, yx, yy, zx, zy;
    bool hasX = uiMath.projectToScreen({obj.position.x + axLen, obj.position.y, obj.position.z}, camPos, camYaw, camPitch, xx, xy);
    bool hasY = uiMath.projectToScreen({obj.position.x, obj.position.y + axLen, obj.position.z}, camPos, camYaw, camPitch, yx, yy);
    bool hasZ = uiMath.projectToScreen({obj.position.x, obj.position.y, obj.position.z + axLen}, camPos, camYaw, camPitch, zx, zy);

    auto drawAxisLine = [&](bool ok, float ex, float ey, SDL_Color col, const char* label) {
        if (!ok) return;
        SDL_SetRenderDrawColor(renderer, col.r, col.g, col.b, 255);
        for (int o = -1; o <= 1; ++o) {
            SDL_RenderDrawLine(renderer, static_cast<int>(cx) + o, static_cast<int>(cy),
                               static_cast<int>(ex) + o, static_cast<int>(ey));
            SDL_RenderDrawLine(renderer, static_cast<int>(cx), static_cast<int>(cy) + o,
                               static_cast<int>(ex), static_cast<int>(ey) + o);
        }
        ui_draw::drawRect(renderer, static_cast<int>(ex) - 5, static_cast<int>(ey) - 5, 10, 10, col, BL_BORDER);
        ui_draw::drawText(renderer, static_cast<int>(ex) + 7, static_cast<int>(ey) - 4, label, col, 1);
    };

    drawAxisLine(hasX, xx, xy, BL_AXIS_X, "X");
    drawAxisLine(hasY, yx, yy, BL_AXIS_Y, "Y");
    drawAxisLine(hasZ, zx, zy, BL_AXIS_Z, "Z");

    ui_draw::drawRect(renderer, static_cast<int>(cx) - 5, static_cast<int>(cy) - 5, 10, 10,
                      (ui.activeAxis == GizmoAxis::CENTER) ? BL_ACTIVE_BLUE : BL_TEXT, BL_BORDER);
}

void BlenderUI::render(std::vector<uint8_t>& outRgba, const UIState& ui, const SceneManager& scene,
                       Vector3 camPos, float camYaw, float camPitch) {
    outRgba.assign(static_cast<size_t>(width) * height * 4, 0);
    if (!surface || !renderer) return;

    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);

    drawGizmo(ui, scene, camPos, camYaw, camPitch);

    ui_draw::drawRect(renderer, 0, 0, width, TOP_BAR_H, BL_HEADER, BL_BORDER);
    ui_draw::drawRect(renderer, 12, 5, 86, 20, ui.toolMode == ToolMode::SELECT ? BL_ACTIVE_BLUE : BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 20, 11, "Select/Drop", BL_TEXT, 1);

    ui_draw::drawRect(renderer, 104, 5, 96, 20, ui.toolMode == ToolMode::MOVE ? BL_ACTIVE_BLUE : BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 112, 11, "Gyroscope", BL_TEXT, 1);

    ui_draw::drawRect(renderer, 210, 5, 110, 20, BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 218, 11, "Reset Scene", BL_TEXT, 1);

    char camBuf[96];
    std::snprintf(camBuf, sizeof(camBuf), "Cam(%.1f, %.1f, %.1f)", camPos.x, camPos.y, camPos.z);
    ui_draw::drawText(renderer, 340, 11, camBuf, BL_TEXT_DIM, 1);

    ui_draw::drawRect(renderer, 0, TOP_BAR_H, LEFT_PANEL_W, height - TOP_BAR_H, BL_PANEL, BL_BORDER);
    ui_draw::drawText(renderer, 10, TOP_BAR_H + 2, "ADD OBJECTS", BL_TEXT_DIM, 1);

    int ly = TOP_BAR_H + 14;
    ui_draw::drawRect(renderer, 10, ly, 128, 24, BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 22, ly + 8, "+ Add Sphere", BL_TEXT, 1);

    ui_draw::drawRect(renderer, 10, ly + 30, 128, 24, BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 22, ly + 38, "+ Add Cube", BL_TEXT, 1);

    ui_draw::drawRect(renderer, 10, ly + 60, 128, 24, BL_WIDGET, BL_BORDER);
    ui_draw::drawText(renderer, 22, ly + 68, "+ Add Cone", BL_TEXT, 1);

    ui_draw::drawText(renderer, 10, ly + 100, "CONTROLS:", BL_TEXT_DIM, 1);
    ui_draw::drawText(renderer, 10, ly + 114, "WASD: Move XZ", BL_TEXT, 1);
    ui_draw::drawText(renderer, 10, ly + 126, "Up/Dn: Move Y", BL_TEXT, 1);
    ui_draw::drawText(renderer, 10, ly + 138, "Drag BG: Orbit", BL_TEXT, 1);
    ui_draw::drawText(renderer, 10, ly + 150, "Drop .OBJ: Add", BL_TEXT, 1);

    int rx = width - RIGHT_PANEL_W;
    ui_draw::drawRect(renderer, rx, TOP_BAR_H, RIGHT_PANEL_W, height - TOP_BAR_H, BL_PANEL, BL_BORDER);
    ui_draw::drawText(renderer, rx + 10, TOP_BAR_H + 8, "SCENE & PROPERTIES", BL_TEXT, 1);

    int py = TOP_BAR_H + 30;
    for (int i = 0; i < static_cast<int>(scene.objects.size()) && i < 6; ++i) {
        bool sel = (i == ui.selectedObject);
        ui_draw::drawRect(renderer, rx + 10, py + i * 22, RIGHT_PANEL_W - 20, 20,
                          sel ? BL_ACTIVE_BLUE : BL_WIDGET, BL_BORDER);
        ui_draw::drawText(renderer, rx + 16, py + i * 22 + 6, scene.objectNames[i], BL_TEXT, 1);
    }

    if (ui.selectedObject >= 0 && ui.selectedObject < static_cast<int>(scene.objects.size())) {
        const auto& obj = scene.objects[ui.selectedObject];
        int propY = py + 6 * 22 + 12;
        ui_draw::drawText(renderer, rx + 10, propY, "TRANSFORM & MATERIAL", BL_TEXT_DIM, 1);

        auto drawAxisProp = [&](int row, const char* tag, SDL_Color tagCol, float val) {
            int ry = propY + 18 + row * 24;
            ui_draw::drawRect(renderer, rx + 10, ry, 18, 18, tagCol, BL_BORDER);
            ui_draw::drawText(renderer, rx + 16, ry + 5, tag, BL_BG_DARK, 1);

            char numBuf[32];
            std::snprintf(numBuf, sizeof(numBuf), "%.2f", val);
            ui_draw::drawRect(renderer, rx + 32, ry, 92, 18, BL_BG_DARK, BL_BORDER);
            ui_draw::drawText(renderer, rx + 38, ry + 5, numBuf, BL_TEXT, 1);

            ui_draw::drawRect(renderer, rx + 130, ry, 24, 18, BL_WIDGET, BL_BORDER);
            ui_draw::drawText(renderer, rx + 139, ry + 5, "-", BL_TEXT, 1);

            ui_draw::drawRect(renderer, rx + 158, ry, 24, 18, BL_WIDGET, BL_BORDER);
            ui_draw::drawText(renderer, rx + 167, ry + 5, "+", BL_TEXT, 1);
        };

        drawAxisProp(0, "X", BL_AXIS_X, obj.position.x);
        drawAxisProp(1, "Y", BL_AXIS_Y, obj.position.y);
        drawAxisProp(2, "Z", BL_AXIS_Z, obj.position.z);

        int scaleY = propY + 18 + 3 * 24 + 4;
        char sBuf[32];
        std::snprintf(sBuf, sizeof(sBuf), "Scale: %.2f", obj.scale);
        ui_draw::drawText(renderer, rx + 10, scaleY + 5, sBuf, BL_TEXT, 1);
        ui_draw::drawRect(renderer, rx + 130, scaleY, 24, 18, BL_WIDGET, BL_BORDER);
        ui_draw::drawText(renderer, rx + 139, scaleY + 5, "-", BL_TEXT, 1);
        ui_draw::drawRect(renderer, rx + 158, scaleY, 24, 18, BL_WIDGET, BL_BORDER);
        ui_draw::drawText(renderer, rx + 167, scaleY + 5, "+", BL_TEXT, 1);

        int matY = scaleY + 26;
        ui_draw::drawRect(renderer, rx + 10, matY, 120, 20, obj.materialType == 1 ? BL_ACTIVE_BLUE : BL_WIDGET, BL_BORDER);
        ui_draw::drawText(renderer, rx + 18, matY + 6, obj.materialType == 1 ? "Mat: Metal" : "Mat: Matte", BL_TEXT, 1);

        int colY = matY + 28;
        ui_draw::drawText(renderer, rx + 10, colY - 12, "Base Color:", BL_TEXT_DIM, 1);
        SDL_Color swatches[4] = {
            {235, 85, 85, 255}, {85, 225, 115, 255}, {85, 145, 255, 255}, {240, 200, 75, 255}
        };
        for (int c = 0; c < 4; ++c) {
            ui_draw::drawRect(renderer, rx + 10 + c * 32, colY, 26, 20, swatches[c], BL_BORDER);
        }

        int loadBoxY = colY + 34;
        ui_draw::drawText(renderer, rx + 10, loadBoxY, "Blender .OBJ Path:", BL_TEXT_DIM, 1);
        ui_draw::drawRect(renderer, rx + 10, loadBoxY + 16, RIGHT_PANEL_W - 20, 20,
                          ui.typingPath ? BL_WIDGET_HOVER : BL_BG_DARK,
                          ui.typingPath ? BL_ACTIVE_BLUE : BL_BORDER);
        std::string shownPath = ui.objPathInput;
        if (shownPath.size() > 30) shownPath = "..." + shownPath.substr(shownPath.size() - 27);
        ui_draw::drawText(renderer, rx + 15, loadBoxY + 22, shownPath, BL_TEXT, 1);

        ui_draw::drawRect(renderer, rx + 10, loadBoxY + 42, 120, 22, BL_ACTIVE_BLUE, BL_BORDER);
        ui_draw::drawText(renderer, rx + 18, loadBoxY + 49, "Load Blender .OBJ", BL_TEXT, 1);

        int delY = loadBoxY + 74;
        ui_draw::drawRect(renderer, rx + 10, delY, 120, 22, BL_DANGER, BL_BORDER);
        ui_draw::drawText(renderer, rx + 22, delY + 7, "Delete Object", BL_TEXT, 1);
    }

    ui_draw::drawRect(renderer, LEFT_PANEL_W, height - 22, width - LEFT_PANEL_W - RIGHT_PANEL_W, 22, BL_BG_DARK, BL_BORDER);
    ui_draw::drawText(renderer, LEFT_PANEL_W + 10, height - 15, ui.statusMessage, BL_TEXT_DIM, 1);

    SDL_LockSurface(surface);
    const uint8_t* src = static_cast<const uint8_t*>(surface->pixels);
    for (int y = 0; y < height; ++y) {
        const uint8_t* rowSrc = src + y * surface->pitch;
        uint8_t* rowDst = outRgba.data() + static_cast<size_t>(y) * width * 4;
        std::memcpy(rowDst, rowSrc, static_cast<size_t>(width) * 4);
    }
    SDL_UnlockSurface(surface);
}