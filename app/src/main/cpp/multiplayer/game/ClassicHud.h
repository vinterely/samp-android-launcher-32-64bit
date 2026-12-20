#pragma once

#include <cstdint>
#include <string>
#include "vendor/imgui/imgui.h"

namespace ClassicHudLayout {
    // Reference resolution for scaling (matching 32-bit launcher MULT_X/MULT_Y in gui.cpp)
    constexpr float BASE_WIDTH = 1920.0f;
    constexpr float BASE_HEIGHT = 1080.0f;
    constexpr float BASE_448P_HEIGHT = 448.0f;

    // 1. Radar coordinates (Base 448p coordinate system, matching 32-bit dev7_copy hooks.cpp:2508-2525)
    constexpr float RADAR_CENTER_X_448P = 50.0f;
    constexpr float RADAR_CENTER_Y_448P = 70.0f;
    constexpr float RADAR_RADIUS_X_448P = 45.0f;
    constexpr float RADAR_RADIUS_Y_448P = 45.0f;

    // 2. Single small FPS counter (Matching 32-bit dev7_copy CDebugInfo.cpp:41-45)
    constexpr float FPS_POS_X = 10.0f;
    constexpr float FPS_POS_Y = 10.0f;
    constexpr float FPS_FONT_SIZE = 20.0f;

    // 3. Chat configuration (Matching 32-bit dev7_copy CSettings.cpp:248-253)
    constexpr float CHAT_POS_X = 325.0f;       // 325.0f / 1920.0f = 0.16927f
    constexpr float CHAT_POS_Y = 25.0f;        // 25.0f / 1080.0f = 0.02315f
    constexpr float CHAT_SIZE_X = 1150.0f;     // 1150.0f / 1920.0f = 0.59895f
    constexpr float CHAT_SIZE_Y = 220.0f;      // 220.0f / 1080.0f = 0.20370f
    constexpr int   CHAT_MAX_MESSAGES = 8;
    constexpr int   CHAT_FONT_OUTLINE = 2;

    // 4. Side toolbar buttons (Matching 32-bit launcher gui.cpp:210-211 and Image A)
    constexpr float BTN_HEIGHT = 38.0f;           // Base 1080p button height (~38px)
    constexpr float BTN_WIDTH_STD = 56.0f;        // Base 1080p standard button width (>>, Alt, TAB)
    constexpr float BTN_WIDTH_CTRL = 80.0f;       // Base 1080p wide button width (L. Ctrl)
    constexpr float BTN_WIDTH_SINGLE = 42.0f;     // Base 1080p single-letter button width (Y, N, H, G)
    constexpr float BTN_FONT_SIZE = 18.0f;        // Base 1080p button font size (~18px)
    constexpr float BTN_POS_X = 2.0f;             // Left edge X position (matching 32-bit dev7_copy gui.cpp:211)
    constexpr float BTN_ROUNDING = 4.0f;
    constexpr float BTN_SPACING_X = 6.0f;
    constexpr float BTN_PADDING_X = 6.0f;
    constexpr float BTN_PADDING_Y = 4.0f;

    // 5. Clock suppression patch: NOP CFont::PrintString call for clock in CWidgetPlayerInfo::Draw
    // (Prevents clock from drawing while allowing fist, health bar, and money to render normally!)
    constexpr uintptr_t CLOCK_PRINT_ADDR_X32 = 0x2BD1FC; // blx 0x199ec0 (4 bytes: NOP x2)
    constexpr uintptr_t CLOCK_PRINT_ADDR_X64 = 0x37D3C0; // bl 0x229bc0 (4 bytes: NOP x1)

    // 6. Radar interior bypass patch addresses (skip currArea != 0 check in CRadar::DrawMap)
    constexpr uintptr_t RADAR_INTERIOR_X32 = 0x43E2D4; // b 0x43e2f2 (\x0D\xE0)
    constexpr uintptr_t RADAR_INTERIOR_X64 = 0x5237C0; // b 0x5237e0 (\x08\x00\x00\x14)

    // 7. EntryExit manager state reset
    constexpr uintptr_t ENTRY_EXIT_STATE_X32 = 0x7A1EAC;
    constexpr uintptr_t ENTRY_EXIT_STATE_X64 = 0x982090;

    // Scaling helpers
    inline float ScaleX(float x, float displayWidth) {
        return x * (displayWidth / BASE_WIDTH);
    }
    inline float ScaleY(float y, float displayHeight) {
        return y * (displayHeight / BASE_HEIGHT);
    }
}

class ClassicHud {
public:
    static void ApplyPatches();
    static void RenderFps();
    static void RenderButtons();
    static bool IsRadarTouch(float posX, float posY);
    static void UpdateRadarWidget();

    static bool m_bKeysExpanded;
    static ImVec4 m_keysWindowRect;
};
