#pragma once

#include <cstdint>
#include "vendor/imgui/imgui.h"

class Label;

namespace GloryHudLayout {
    // Chat layout for Glory HUD #2 (top-left)
    constexpr float CHAT_POS_X = 0.015f;
    constexpr float CHAT_POS_Y = 0.025f;
    constexpr float CHAT_WIDTH = 0.450f;
    constexpr float CHAT_FONT = 20.0f;

    // Radar layout for Glory HUD #2 (top-right)
    constexpr float RADAR_OFFSET_RIGHT = 85.0f;
    constexpr float RADAR_Y = 75.0f;
    constexpr float RADAR_RADIUS = 40.0f;
}

class GloryHud {
public:
    static void RenderButtons();
    static void RenderFps(Label* label);
    static void UpdateRadarWidget();
    static bool IsRadarTouch(float posX, float posY);

    static bool m_bKeysStatus;
    static ImVec4 m_keysWindowRect;
};
