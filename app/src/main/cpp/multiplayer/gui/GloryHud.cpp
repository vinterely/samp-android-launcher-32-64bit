#include "GloryHud.h"
#include "gui.h"
#include "uisettings.h"
#include "../main.h"
#include "../game/game.h"
#include "../net/netgame.h"
#include "../game/pad.h"
#include "../game/Widgets/TouchInterface.h"
#include "widgets/label.h"
#include <algorithm>

extern CNetGame* pNetGame;
extern CGame* pGame;
extern UI* pUI;
extern RsGlobalType* RsGlobal;
extern CSettings* pSettings;

bool GloryHud::m_bKeysStatus = false;
ImVec4 GloryHud::m_keysWindowRect = ImVec4(0, 0, 0, 0);

void GloryHud::RenderButtons()
{
    if (!pNetGame) return;
    if (pUI && pUI->dialog() && pUI->dialog()->visible()) return;
    if (pGame && !pGame->IsToggledHUDElement(HUD_ELEMENT_BUTTONS)) return;

    ImGuiIO& io = ImGui::GetIO();
    float btnH = pUI ? pUI->ScaleY(54.0f) : (io.DisplaySize.y * (54.0f / 1080.0f));
    if (btnH < 44.0f) btnH = 44.0f;
    float btnW = btnH * 1.40f;
    ImVec2 vecButSize = ImVec2(btnW, btnH);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(2.0f, 2.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(pUI ? pUI->ScaleX(6.0f) : (io.DisplaySize.x * (6.0f / 1920.0f)), 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, pUI ? pUI->ScaleY(6.0f) : (io.DisplaySize.y * (6.0f / 1080.0f)));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(0.0f, 0.0f));

    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.96f, 0.70f, 0.16f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.26f, 0.28f, 0.80f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.35f, 0.38f, 0.42f, 0.90f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.18f, 0.20f, 0.22f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));

    float spacingY = pUI ? pUI->ScaleY(12.0f) : (io.DisplaySize.y * (12.0f / 1080.0f));
    float keysPosY = std::max(io.DisplaySize.y * 0.33f, UISettings::chatPos().y + UISettings::chatSize().y + spacingY);
    float keysPosX = UISettings::chatPos().x;
    ImGui::SetNextWindowPos(ImVec2(keysPosX, keysPosY), ImGuiCond_Always);
    ImGui::Begin("###keys", nullptr,
        ImGuiWindowFlags_NoTitleBar |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoScrollbar |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_AlwaysAutoResize);
    ImGui::SetWindowFontScale(0.85f);

    // 1. Toggle button << / >>
    if (ImGui::Button(m_bKeysStatus ? "<<" : ">>", vecButSize))
    {
        m_bKeysStatus = !m_bKeysStatus;
    }

    // 2. Alt button
    ImGui::SameLine();
    if (ImGui::Button("Alt", vecButSize))
    {
        CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
        if (pPlayerPool && pPlayerPool->GetLocalPlayer())
        {
            CPlayerPed* pPed = pPlayerPool->GetLocalPlayer()->GetPlayerPed();
            if (pPed && !pPed->IsInVehicle() && !pPed->IsAPassenger())
            {
                LocalPlayerKeys.bKeys[ePadKeys::KEY_WALK] = true;
                pNetGame->SendChatCommand("/alt");
            }
            else
            {
                LocalPlayerKeys.bKeys[ePadKeys::KEY_FIRE] = true;
            }
        }
    }

    // 3. Situational G button
    CVehiclePool* pVehiclePool = pNetGame->GetVehiclePool();
    if (pVehiclePool)
    {
        CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
        if (pPlayerPool && pPlayerPool->GetLocalPlayer())
        {
            CPlayerPed* pPed = pPlayerPool->GetLocalPlayer()->GetPlayerPed();
            if (pPed && !pPed->IsInVehicle() && !pPed->IsAPassenger())
            {
                VEHICLEID sNearestID = pVehiclePool->FindNearestToLocalPlayerPed();
                if (sNearestID < MAX_VEHICLES && pVehiclePool->GetSlotState(sNearestID))
                {
                    CVehicle* pVehicle = pVehiclePool->GetAt(sNearestID);
                    if (pVehicle && pVehicle->m_pVehicle)
                    {
                        if (pVehicle->m_pVehicle->GetDistanceFromLocalPlayerPed() < 5.0f)
                        {
                            ImGui::SameLine();
                            if (ImGui::Button("G", vecButSize))
                            {
                                pPed->EnterVehicle(pVehicle->m_dwGTAId, true);
                                pPlayerPool->GetLocalPlayer()->SendEnterVehicleNotification(sNearestID, true);
                            }
                        }
                    }
                }
            }
        }
    }

    // 4. Situational Ctrl button
    CPlayerPool* pPlayerPool = pNetGame->GetPlayerPool();
    if (pPlayerPool && pPlayerPool->GetLocalPlayer())
    {
        CPlayerPed* pPed = pPlayerPool->GetLocalPlayer()->GetPlayerPed();
        if (pPed && pPed->IsInVehicle() && !pPed->IsAPassenger())
        {
            ImGui::SameLine();
            static uint32_t s_lastCtrlTick = 0;
            if (ImGui::Button("Ctrl", vecButSize))
            {
                uint32_t now = GetTickCount();
                if (now - s_lastCtrlTick >= 400)
                {
                    s_lastCtrlTick = now;
                    LocalPlayerKeys.bKeys[ePadKeys::KEY_ACTION] = true;
                }
            }
        }
    }

    // 5. Expandable buttons Y, N, H, T
    if (m_bKeysStatus)
    {
        ImGui::SameLine();
        if (ImGui::Button("Y", vecButSize))
        {
            LocalPlayerKeys.bKeys[ePadKeys::KEY_YES] = true;
            pNetGame->SendChatCommand("/yes");
        }

        ImGui::SameLine();
        if (ImGui::Button("N", vecButSize))
        {
            LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
            pNetGame->SendChatCommand("/no");
        }

        ImGui::SameLine();
        if (ImGui::Button("H", vecButSize))
        {
            LocalPlayerKeys.bKeys[ePadKeys::KEY_CTRL_BACK] = true;
            pNetGame->SendChatCommand("/h");
        }
    }

    ImGui::SetWindowFontScale(1.0f);
    ImVec2 winPos = ImGui::GetWindowPos();
    ImVec2 winSize = ImGui::GetWindowSize();
    m_keysWindowRect = ImVec4(winPos.x, winPos.y, winPos.x + winSize.x, winPos.y + winSize.y);

    ImGui::End();
    ImGui::PopStyleColor(6);
    ImGui::PopStyleVar(4);
}

void GloryHud::RenderFps(Label* label)
{
    if (!label) return;
    if (!pSettings || !pSettings->Get().iFPSCounter) {
        label->setText(" ");
        return;
    }
    if (pUI && pUI->chat() && pUI->chat()->active()) {
        label->setText(" ");
        return;
    }
    if (pUI && pUI->keyboard() && pUI->keyboard()->visible()) {
        label->setText(" ");
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    char szFps[32];
    snprintf(szFps, sizeof(szFps), "FPS: %.0f", io.Framerate);
    label->setText(szFps);
    float fontSize = UISettings::fontSize();
    float x = pUI ? pUI->ScaleX(40.0f) : (io.DisplaySize.x * (40.0f / 1920.0f));
    float y = pUI ? pUI->ScaleY(1080.0f - fontSize * 3.5f) : (io.DisplaySize.y - fontSize * 3.5f);
    label->setPosition(ImVec2(x, y));
}

void GloryHud::UpdateRadarWidget()
{
    if (!CTouchInterface::m_pWidgets) return;
    auto radar = CTouchInterface::m_pWidgets[WIDGET_RADAR];
    if (!radar) return;

    radar->m_bEnabled = true;
    radar->m_Color = CRGBA(255, 255, 255, 255);

    float virtWidth = (RsGlobal && RsGlobal->maximumHeight > 0)
        ? (448.0f * (float)RsGlobal->maximumWidth / (float)RsGlobal->maximumHeight)
        : 800.0f;

    float centerX = virtWidth - GloryHudLayout::RADAR_OFFSET_RIGHT;
    float centerY = GloryHudLayout::RADAR_Y;
    float radiusX = GloryHudLayout::RADAR_RADIUS;
    float radiusY = GloryHudLayout::RADAR_RADIUS;

    if (pSettings && pSettings->Get().fHudRadarX > 0.0f) {
        centerX = pSettings->Get().fHudRadarX;
        centerY = pSettings->Get().fHudRadarY;
        radiusX = pSettings->Get().fHudRadarScale;
        radiusY = (pSettings->Get().fHudRadarScaleY > 0.0f) ? pSettings->Get().fHudRadarScaleY : radiusX;
    }

    radar->m_fOriginX = centerX;
    radar->m_fOriginY = centerY;
    radar->m_fScaleX  = radiusX;
    radar->m_fScaleY  = radiusY;

    if (RsGlobal && RsGlobal->maximumHeight > 0) {
        float mult = (float)RsGlobal->maximumHeight / 448.0f;
        radar->m_RectScreen.left   = (centerX - radiusX) * mult;
        radar->m_RectScreen.right  = (centerX + radiusX) * mult;
        radar->m_RectScreen.top    = (centerY - radiusY) * mult;
        radar->m_RectScreen.bottom = (centerY + radiusY) * mult;
    }
}

bool GloryHud::IsRadarTouch(float posX, float posY)
{
    if (!CTouchInterface::m_pWidgets) return false;
    auto radar = CTouchInterface::m_pWidgets[WIDGET_RADAR];
    if (!radar || !radar->m_bEnabled) return false;

    float pad = 30.0f;
    return (posX >= (radar->m_RectScreen.left - pad) &&
            posX <= (radar->m_RectScreen.right + pad) &&
            posY >= (radar->m_RectScreen.top - pad) &&
            posY <= (radar->m_RectScreen.bottom + pad));
}
