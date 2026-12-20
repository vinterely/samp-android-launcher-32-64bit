#include "ClassicHud.h"
#include "game.h"
#include "../net/netgame.h"
#include "../gui/gui.h"
#include "pad.h"
#include "Widgets/TouchInterface.h"
#include "vendor/armhook/patch.h"
#include <cmath>
#include <algorithm>

extern uintptr_t g_libGTASA;
extern CNetGame* pNetGame;
extern CGame* pGame;
extern UI* pUI;
extern RsGlobalType* RsGlobal;
extern "C" bool IsClassicHudMode();

bool ClassicHud::m_bKeysExpanded = false;
ImVec4 ClassicHud::m_keysWindowRect = ImVec4(0, 0, 0, 0);

void ClassicHud::ApplyPatches()
{
    // 1. Clock suppression patch in CWidgetPlayerInfo::Draw
    // Instead of branching out of CWidgetPlayerInfo::Draw (which skipped drawing money, health, and fist!),
    // we NOP the CFont::PrintString call that renders the clock string to the screen.
    // 32-bit: At 0x2BD1FC, NOP the 4-byte "blx 0x199ec0" call.
    // 64-bit: At 0x37D3C0, NOP the 4-byte "bl 0x229bc0" call.
#if VER_x32
    CHook::NOP(g_libGTASA + ClassicHudLayout::CLOCK_PRINT_ADDR_X32, 2);
#else
    CHook::NOP(g_libGTASA + ClassicHudLayout::CLOCK_PRINT_ADDR_X64, 1);
#endif

    // Also zero out format string "%02d:%02d" for extra safety
    if (VER_x32) {
        uintptr_t clockFmt1 = g_libGTASA + 0x2BD618;
        CHook::UnFuck(clockFmt1, 10);
        *(char*)clockFmt1 = '\0';
        uintptr_t clockFmt2 = g_libGTASA + 0x60FC44;
        CHook::UnFuck(clockFmt2, 10);
        *(char*)clockFmt2 = '\0';
    } else {
        uintptr_t clockFmt = g_libGTASA + 0x73E1DA;
        CHook::UnFuck(clockFmt, 10);
        *(char*)clockFmt = '\0';
    }

    // 2. Interior radar bypass: prevent GTA SA from hiding radar inside interiors (currArea != 0)
    // 32-bit: At 0x43E2D4: originally "cbz r0, 0x43e2da". We write "b 0x43e2f2" (\x0D\xE0) to jump directly
    // to map rendering (add r0, sp, #0xc) and bypass both currArea check and exit pop {r7, pc}!
    // 64-bit: At 0x5237C0: originally "cbnz w8, 0x5237d4". We write "b 0x5237e0" (\x08\x00\x00\x14) to jump directly
    // to DrawRadarMap!
#if VER_x32
    CHook::WriteMemory(g_libGTASA + ClassicHudLayout::RADAR_INTERIOR_X32, (uintptr_t)"\x0D\xE0", 2);
#else
    CHook::WriteMemory(g_libGTASA + ClassicHudLayout::RADAR_INTERIOR_X64, (uintptr_t)"\x08\x00\x00\x14", 4);
#endif

    // 3. Reset CEntryExitManager::ms_exitEnterState so radar rendering is never skipped
    *(uint32_t*)(g_libGTASA + (VER_x32 ? ClassicHudLayout::ENTRY_EXIT_STATE_X32 : ClassicHudLayout::ENTRY_EXIT_STATE_X64)) = 0;
}

void ClassicHud::RenderFps()
{
    if (!IsClassicHudMode()) return;

    ImGuiIO& io = ImGui::GetIO();
    char szFps[32];
    snprintf(szFps, sizeof(szFps), "%.1f", io.Framerate);

    float posX = ClassicHudLayout::ScaleX(ClassicHudLayout::FPS_POS_X, io.DisplaySize.x);
    float posY = ClassicHudLayout::ScaleY(ClassicHudLayout::FPS_POS_Y, io.DisplaySize.y);
    float fontSize = ClassicHudLayout::ScaleY(ClassicHudLayout::FPS_FONT_SIZE, io.DisplaySize.y);
    ImVec2 fpsPos(posX, posY);

    ImDrawList* dl = ImGui::GetOverlayDrawList();
    ImFont* font = ImGui::GetFont();

    // 8-directional 1px black outline matching 32-bit RenderText
    const ImU32 colOutline = IM_COL32(0, 0, 0, 255);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x + 1.0f, fpsPos.y), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x - 1.0f, fpsPos.y), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x, fpsPos.y + 1.0f), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x, fpsPos.y - 1.0f), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x + 1.0f, fpsPos.y + 1.0f), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x - 1.0f, fpsPos.y + 1.0f), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x + 1.0f, fpsPos.y - 1.0f), colOutline, szFps);
    dl->AddText(font, fontSize, ImVec2(fpsPos.x - 1.0f, fpsPos.y - 1.0f), colOutline, szFps);

    // Main text: pure white
    dl->AddText(font, fontSize, fpsPos, IM_COL32(255, 255, 255, 255), szFps);
}

void ClassicHud::RenderButtons()
{
    if (!pNetGame) return;
    if (pUI && pUI->dialog() && pUI->dialog()->visible()) return;
    if (pGame && !pGame->IsToggledHUDElement(HUD_ELEMENT_BUTTONS)) return;

    ImGuiIO& io = ImGui::GetIO();

    // Check player state
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    CLocalPlayer* pLocalPlayer = pPlayerPool ? pPlayerPool->GetLocalPlayer() : nullptr;
    CPlayerPed* pPlayerPed = pLocalPlayer ? pLocalPlayer->GetPlayerPed() : nullptr;

    bool bInVehicle = pPlayerPed ? pPlayerPed->IsInVehicle() : false;
    bool bIsPassenger = pPlayerPed ? pPlayerPed->IsAPassenger() : false;
    bool bIsDriver = bInVehicle && !bIsPassenger;

    // Passenger entry condition: on foot, nearest vehicle within 5.0m
    bool bCanPassenger = false;
    VEHICLEID sNearestVehID = 0xFFFF;
    CVehicle* pTargetVehicle = nullptr;
    if (!bInVehicle && !bIsPassenger && pNetGame->GetVehiclePool()) {
        CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
        sNearestVehID = pVehiclePool->FindNearestToLocalPlayerPed();
        if (sNearestVehID < MAX_VEHICLES && pVehiclePool->GetSlotState(sNearestVehID)) {
            pTargetVehicle = pVehiclePool->GetAt(sNearestVehID);
            if (pTargetVehicle && pTargetVehicle->m_pVehicle &&
                pTargetVehicle->m_pVehicle->GetDistanceFromLocalPlayerPed() < 5.0f) {
                bCanPassenger = true;
            }
        }
    }

    float btnH = ClassicHudLayout::ScaleY(ClassicHudLayout::BTN_HEIGHT, io.DisplaySize.y);
    float btnW = ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_WIDTH_STD, io.DisplaySize.x);
    float btnWCtrl = ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_WIDTH_CTRL, io.DisplaySize.x);
    float btnWSingle = ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_WIDTH_SINGLE, io.DisplaySize.x);

    ImVec2 vecBtnStd(btnW, btnH);
    ImVec2 vecBtnCtrl(btnWCtrl, btnH);
    ImVec2 vecBtnSingle(btnWSingle, btnH);

    float fontScale = (ClassicHudLayout::ScaleY(ClassicHudLayout::BTN_FONT_SIZE, io.DisplaySize.y)) / ImGui::GetFontSize();

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_SPACING_X, io.DisplaySize.x), 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, ClassicHudLayout::BTN_ROUNDING);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_PADDING_X, io.DisplaySize.x), ClassicHudLayout::ScaleY(ClassicHudLayout::BTN_PADDING_Y, io.DisplaySize.y)));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 1.0f, 1.0f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.12f, 0.12f, 0.88f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.24f, 0.24f, 0.95f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.38f, 0.38f, 0.38f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.20f, 0.20f, 0.60f));

    // Position matching 32-bit launcher (dev7_copy gui.cpp:211: ImVec2(2.0f, io.DisplaySize.y / 2.8 - vecButSize.x / 2))
    float keysPosX = ClassicHudLayout::ScaleX(ClassicHudLayout::BTN_POS_X, io.DisplaySize.x);
    float keysPosY = io.DisplaySize.y / 2.8f - (btnW / 2.0f);

    ImGui::SetNextWindowPos(ImVec2(keysPosX, keysPosY), ImGuiCond_Always);
    ImGui::Begin("###classic_keys", nullptr,
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::SetWindowFontScale(fontScale);

    uint32_t now = GetTickCount();

    // 1. Expand / Collapse toggle button
    static uint32_t s_lastToggleTick = 0;
    if (ImGui::Button(m_bKeysExpanded ? "<<" : ">>", vecBtnStd)) {
        if (now - s_lastToggleTick >= 300) {
            s_lastToggleTick = now;
            m_bKeysExpanded = !m_bKeysExpanded;
        }
    }

    // 2. Alt button (Walk on foot / Fire in car)
    ImGui::SameLine();
    static uint32_t s_lastAltTick = 0;
    if (ImGui::Button("Alt", vecBtnStd)) {
        if (now - s_lastAltTick >= 400) {
            s_lastAltTick = now;
            if (!bInVehicle && !bIsPassenger) {
                LocalPlayerKeys.bKeys[ePadKeys::KEY_WALK] = true;
            } else {
                LocalPlayerKeys.bKeys[ePadKeys::KEY_FIRE] = true;
            }
        }
    }

    // 3. TAB button (Scoreboard toggle)
    ImGui::SameLine();
    static uint32_t s_lastTabTick = 0;
    if (ImGui::Button("TAB", vecBtnStd)) {
        if (now - s_lastTabTick >= 350) {
            s_lastTabTick = now;
            if (pUI && pUI->playertablist()) {
                if (pUI->playertablist()->visible()) pUI->playertablist()->hide();
                else pUI->playertablist()->show();
            }
        }
    }

    // 4. L. Ctrl button (Driver only, matching 32-bit launcher)
    // Preserved in both closed and open states whenever the player is driving
    if (bIsDriver) {
        ImGui::SameLine();
        static uint32_t s_lastCtrlTick = 0;
        if (ImGui::Button("L. Ctrl", vecBtnCtrl)) {
            if (now - s_lastCtrlTick >= 400) {
                s_lastCtrlTick = now;
                LocalPlayerKeys.bKeys[ePadKeys::KEY_ACTION] = true;
            }
        }
    }

    // 5. Expanded keys when opened: Y | N | H | G (No T button!)
    if (m_bKeysExpanded) {
        static uint32_t s_lastYTick = 0;
        static uint32_t s_lastNTick = 0;
        static uint32_t s_lastHTick = 0;

        ImGui::SameLine();
        if (ImGui::Button("Y", vecBtnSingle)) {
            if (now - s_lastYTick >= 400) {
                s_lastYTick = now;
                LocalPlayerKeys.bKeys[ePadKeys::KEY_YES] = true;
            }
        }

        ImGui::SameLine();
        if (ImGui::Button("N", vecBtnSingle)) {
            if (now - s_lastNTick >= 400) {
                s_lastNTick = now;
                LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
            }
        }

        ImGui::SameLine();
        if (ImGui::Button("H", vecBtnSingle)) {
            if (now - s_lastHTick >= 400) {
                s_lastHTick = now;
                LocalPlayerKeys.bKeys[ePadKeys::KEY_CTRL_BACK] = true;
            }
        }

        // 6. G button for passenger entry if near vehicle
        if (bCanPassenger && pTargetVehicle && pPlayerPed && pLocalPlayer) {
            ImGui::SameLine();
            static uint32_t s_lastGTick = 0;
            if (ImGui::Button("G", vecBtnSingle)) {
                if (now - s_lastGTick >= 1000) {
                    s_lastGTick = now;
                    pPlayerPed->EnterVehicle(pTargetVehicle->m_dwGTAId, true);
                    pLocalPlayer->SendEnterVehicleNotification(sNearestVehID, true);
                }
            }
        }
    }

    ImGui::SetWindowFontScale(1.0f);

    ImVec2 winPos = ImGui::GetWindowPos();
    ImVec2 winSize = ImGui::GetWindowSize();
    m_keysWindowRect = ImVec4(winPos.x, winPos.y, winPos.x + winSize.x, winPos.y + winSize.y);

    ImGui::End();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar(5);
}

bool ClassicHud::IsRadarTouch(float posX, float posY)
{
    float screenH = (RsGlobal && RsGlobal->maximumHeight > 0) ? (float)RsGlobal->maximumHeight : 1080.0f;
    float mult = screenH / ClassicHudLayout::BASE_448P_HEIGHT;
    float centerX = ClassicHudLayout::RADAR_CENTER_X_448P * mult;
    float centerY = ClassicHudLayout::RADAR_CENTER_Y_448P * mult;
    float radius = ClassicHudLayout::RADAR_RADIUS_X_448P * mult;
    float touchRadius = radius * 1.35f;

    float dx = posX - centerX;
    float dy = posY - centerY;
    return ((dx * dx + dy * dy) <= (touchRadius * touchRadius));
}

void ClassicHud::UpdateRadarWidget()
{
    if (!CTouchInterface::m_pWidgets) return;
    auto radar = CTouchInterface::m_pWidgets[WIDGET_RADAR];
    if (radar) {
        radar->m_bEnabled = true;
        radar->m_Color = CRGBA(255, 255, 255, 255);

        radar->m_fOriginX = ClassicHudLayout::RADAR_CENTER_X_448P;
        radar->m_fOriginY = ClassicHudLayout::RADAR_CENTER_Y_448P;
        radar->m_fScaleX  = ClassicHudLayout::RADAR_RADIUS_X_448P;
        radar->m_fScaleY  = ClassicHudLayout::RADAR_RADIUS_Y_448P;

        if (RsGlobal && RsGlobal->maximumHeight > 0) {
            float mult = (float)RsGlobal->maximumHeight / ClassicHudLayout::BASE_448P_HEIGHT;
            radar->m_RectScreen.left   = (ClassicHudLayout::RADAR_CENTER_X_448P - ClassicHudLayout::RADAR_RADIUS_X_448P) * mult;
            radar->m_RectScreen.right  = (ClassicHudLayout::RADAR_CENTER_X_448P + ClassicHudLayout::RADAR_RADIUS_X_448P) * mult;
            radar->m_RectScreen.top    = (ClassicHudLayout::RADAR_CENTER_Y_448P - ClassicHudLayout::RADAR_RADIUS_Y_448P) * mult;
            radar->m_RectScreen.bottom = (ClassicHudLayout::RADAR_CENTER_Y_448P + ClassicHudLayout::RADAR_RADIUS_Y_448P) * mult;
        }
    }

    auto playerInfo = CTouchInterface::m_pWidgets[WIDGET_PLAYER_INFO];
    if (playerInfo) {
        playerInfo->m_bEnabled = true;
        playerInfo->m_Color = CRGBA(255, 255, 255, 255);
    }
}
