#include "GloryHud.h"
#include "../game/ClassicHud.h"
#include "../main.h"



#include "../game/game.h"



#include "../net/netgame.h"



#include "gui.h"



#include "../playertags.h"



#include "../net/playerbubblepool.h"



#include "vendor/str_obfuscator/str_obfuscator.hpp"



#include "../game/mobile/MobileMenu/MobileMenu.h"



// voice



#include "../voice_new/Plugin.h"



#include "../voice_new/MicroIcon.h"



#include "../voice_new/SpeakerList.h"



#include "../voice_new/Network.h"







#include "../gui/samp_widgets/voicebutton.h"



#include "game/Textures/TextureDatabaseRuntime.h"



#include "game/Streaming.h"



#include "game/Pools.h"



#include "game/CGPS.hpp"







#include "../java/jniutil.h"



#include "../game/pad.h"



#include "../net/localplayer.h"







extern GPS* pGPS;



extern CNetGame* pNetGame;



extern CPlayerTags* pPlayerTags;



extern CJavaWrapper* pJavaWrapper;



extern UI* pUI;



extern CMobileMenu* CMobileMenu;



extern CSettings* pSettings;



extern CGame* pGame;



extern "C" bool IsClassicHudMode();







static bool bAFKInitialized = false;







UI::UI(const ImVec2& display_size, const std::string& font_path)



        : Widget(), ImGuiWrapper(display_size, font_path), m_pJavaWrapper(nullptr)



{



    UISettings::Initialize(display_size);



    this->setFixedSize(display_size);







    // Загружаем сохраненное состояние FPS info



    if(pSettings) {



        m_bShowFPSInfo = pSettings->GetFPSInfo();



    }



}







bool UI::initialize()



{



    if (!ImGuiWrapper::initialize()) return false;







    m_splashScreen = new SplashScreen();



    this->addChild(m_splashScreen);



    m_splashScreen->setFixedSize(size());



    m_splashScreen->setPosition(ImVec2(0.0f, 0.0f));



    m_splashScreen->setVisible(true);







    m_chat = new Chat();



    this->addChild(m_chat);



    m_chat->setFixedSize(UISettings::chatSize());



    m_chat->setPosition(UISettings::chatPos());



    m_chat->setItemSize(UISettings::chatItemSize());



    m_chat->setVisible(false);







    m_buttonPanel = new ButtonPanel();



    this->addChild(m_buttonPanel);



    m_buttonPanel->setFixedSize(UISettings::buttonPanelSize());



    m_buttonPanel->setPosition(UISettings::buttonPanelPos());



    m_buttonPanel->setVisible(false);







    m_voiceButton = new VoiceButton();



    this->addChild(m_voiceButton);



    m_voiceButton->setFixedSize(UISettings::buttonVoiceSize());



    m_voiceButton->setPosition(UISettings::buttonVoicePos());



    m_voiceButton->setVisible(false);







    m_spawn = new Spawn();



    this->addChild(m_spawn);



    m_spawn->setFixedSize(UISettings::spawnSize());



    m_spawn->setPosition(UISettings::spawnPos());



    m_spawn->setVisible(false);







    m_dialog = new Dialog();



    this->addChild(m_dialog);



    m_dialog->setVisible(false);



    m_dialog->setMinSize(UISettings::dialogMinSize());



    m_dialog->setMaxSize(UISettings::dialogMaxSize());







    m_keyboard = new Keyboard();



    this->addChild(m_keyboard);



    m_keyboard->setFixedSize(UISettings::keyboardSize());



    m_keyboard->setPosition(UISettings::keyboardPos());



    m_keyboard->setVisible(false);







    m_playerTabList = new PlayerTabList();



    //this->addChild(m_playerTabList);







    label = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);



    pUI->addChild(label);







    label2 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);



    pUI->addChild(label2);







    label3 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);



    pUI->addChild(label3);







    label4 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);



    pUI->addChild(label4);







/*



    Label* d_label1;



    if(VER_x32)



    {



        d_label1 = new Label(cryptor::create("2.10 SA-MP (armeabi-v7a)").decrypt(), ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2.5);



        this->addChild(d_label1);



        d_label1->setPosition(ImVec2(3.0, 3.0));



    }



    else



    {



        d_label1 = new Label(cryptor::create("2.10 SA-MP (arm64-v8a)").decrypt(), ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2.5);



        this->addChild(d_label1);



        d_label1->setPosition(ImVec2(3.0, 3.0));



    }



*/







    return true;



}







#include "../game/CGPS.hpp"



#include "../game/pad.h"



void UI::render()



{



    ImGuiWrapper::render();







#ifndef NDEBUG
    if(m_bShowFPSInfo) {



        renderDebug();



    } else {



        if(label) label->setText(" ");



        if(label2) label2->setText(" ");



        if(label3) label3->setText(" ");



        if(label4) label4->setText(" ");



    }















#endif
    ProcessPushedTextdraws();







    if (m_bNeedClearMousePos) {



        ImGuiIO& io = ImGui::GetIO();



        io.MousePos = ImVec2(-1, -1);



        m_bNeedClearMousePos = false;



    }







    if (m_playerTabList && m_playerTabList->visible())
        m_playerTabList->Tick();

    if (m_chat) {
        if (m_chat->position().x != UISettings::chatPos().x || 
            m_chat->position().y != UISettings::chatPos().y ||
            m_chat->size().x != UISettings::chatSize().x ||
            m_chat->size().y != UISettings::chatSize().y) {
            m_chat->setPosition(UISettings::chatPos());
            m_chat->setFixedSize(UISettings::chatSize());
            m_chat->setItemSize(UISettings::chatItemSize());
            m_chat->performLayout();
        }
    }
}







void UI::ToggleFPSInfo()



{



    m_bShowFPSInfo = !m_bShowFPSInfo;







    // Сохраняем настройку



    if(pSettings) {



        pSettings->SetFPSInfo(m_bShowFPSInfo);



    }



}







void UI::shutdown()



{



    ImGuiWrapper::shutdown();



}







#ifdef NDEBUG
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include <cstdio>

namespace {
double HudClock(clockid_t clock) {
    timespec ts{};
    if (clock_gettime(clock,&ts)!=0) return 0;
    return double(ts.tv_sec)+double(ts.tv_nsec)*1e-9;
}

// Process RSS and CPU are sampled once per second, independently of GTA's timer.
// This is read-only: showing performance must not trigger streaming eviction.
void DrawReleaseStats() {
    if (!pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED) return;
    static double last=HudClock(CLOCK_MONOTONIC);
    static double cpuLast=HudClock(CLOCK_PROCESS_CPUTIME_ID);
    static unsigned frames=0;
    static char text[160]{};
    const double now=HudClock(CLOCK_MONOTONIC);
    ++frames;
    if (now-last>=1.0) {
        const double cpuNow=HudClock(CLOCK_PROCESS_CPUTIME_ID);
        const double elapsed=now-last;
        const long cores=std::max(1L,sysconf(_SC_NPROCESSORS_ONLN));
        const double cpu=std::clamp(100.*(cpuNow-cpuLast)/(cores*elapsed),0.,100.);
        const double fps=frames/elapsed;
        last=now; cpuLast=cpuNow; frames=0;
        char rss[24]="--";
        if (FILE* f=fopen("/proc/self/statm","r")) {
            unsigned long pages=0;
            if (fscanf(f,"%*lu %lu",&pages)==1)
                snprintf(rss,sizeof(rss),"%.0f",double(pages)*getpagesize()/1048576.);
            fclose(f);
        }
        // Report millions of texels. Pixel format and GPU allocation size are unknown.
        static const auto texels=[]() -> const uint32_t* {
            auto lib=dlopen("libGTASA.so", RTLD_NOW | RTLD_NOLOAD);
            if (!lib) return nullptr;
            auto p=static_cast<const uint32_t*>(dlsym(lib,"_ZN22TextureDatabaseRuntime12storedTexelsE"));
            dlclose(lib);
            return p;
        }();
        char tex[32]="--";
        if (texels) snprintf(tex,sizeof(tex),"%.1f Mtex",double(*texels)/1000000.);
        snprintf(text,sizeof(text),"%s FPS: %.0f   CPU: %.0f%%\nMEM: %s MB  (stream %.0f/%.0f MB)  (Tex %s)",
                 VER_x32 ? "x32" : "x64",fps,cpu,rss,double(CStreaming::ms_memoryUsed)/1048576.,
                 double(CStreaming::ms_memoryAvailable)/1048576.,tex);
    }
    if (!*text) return;
    const auto display=ImGui::GetIO().DisplaySize;
    const float h=std::clamp(display.y*.017f,12.f,23.f);
    auto font=ImGui::GetFont();
    auto draw=ImGui::GetForegroundDrawList();
    const float pad=std::max(5.f,h*.45f);
    const float y=display.y-pad-h*3.5f;
    const float w=font->CalcTextSizeA(h,10000.f,0.f,text).x;
    draw->AddRectFilled({pad-4,y-3},{pad+w+5,y+h*2+3},IM_COL32(0,0,0,116),3.f);
    draw->AddText(font,h,{pad+1,y+1},IM_COL32(0,0,0,245),text);
    draw->AddText(font,h,{pad,y},IM_COL32(255,255,255,255),text);
}
}
#endif

void UI::drawList()



{



    if (!visible()) return;







    if (pPlayerTags) pPlayerTags->Render(renderer());



    if (pNetGame && pNetGame->GetTextLabelPool()) pNetGame->GetTextLabelPool()->Render(renderer());



    if (pNetGame && pNetGame->GetPlayerBubblePool()) pNetGame->GetPlayerBubblePool()->Render(renderer());







    if (pGPS) pGPS->DoPathDraw();
#ifdef NDEBUG
    DrawReleaseStats();
#endif







    draw(renderer());



}







void UI::touchEvent(const ImVec2& pos, TouchType type)



{



    if(!visible()) return;







    if (m_keyboard->visible() && m_keyboard->contains(pos))



    {



        m_keyboard->touchEvent(pos, type);



        return;



    }







    if (m_dialog->visible() && m_dialog->contains(pos))



    {



        m_dialog->touchEvent(pos, type);



        return;



    }







    if (m_chat && m_chat->isVisible() && (m_chat->contains(pos) || m_chat->isInteracting()))



    {



        m_chat->touchEvent(pos, type);



        return;



    }







    Widget::touchEvent(pos, type);



}







enum eTouchType



{



    TOUCH_POP = 1,



    TOUCH_PUSH = 2,



    TOUCH_MOVE = 3



};







static ImVec4 s_keysWindowRect = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);







bool UI::isKeysWindowHovered(const ImVec2& pos)
{
    if (!visible()) return false;
    return (pos.x >= s_keysWindowRect.x && pos.x <= s_keysWindowRect.z &&
            pos.y >= s_keysWindowRect.y && pos.y <= s_keysWindowRect.w);
}







static int s_iActiveImGuiPointer = -1;







bool UI::OnTouchEvent(int type, int num, int x, int y)



{



    ImGuiIO& io = ImGui::GetIO();







    switch (type)



    {



        case TOUCH_PUSH:



        {



            bool isKeysHit = isKeysWindowHovered(ImVec2(x, y));



            if (isKeysHit || s_iActiveImGuiPointer == -1)



            {



                s_iActiveImGuiPointer = num;



                io.MousePos = ImVec2(x, y);



                io.MouseDown[0] = true;



            }



            break;



        }







        case TOUCH_POP:



        {



            if (s_iActiveImGuiPointer == num || s_iActiveImGuiPointer == -1)



            {



                s_iActiveImGuiPointer = -1;



                io.MouseDown[0] = false;



                m_bNeedClearMousePos = true;



            }



            break;



        }







        case TOUCH_MOVE:



        {



            if (s_iActiveImGuiPointer == num || s_iActiveImGuiPointer == -1)



            {



                io.MousePos = ImVec2(x, y);



            }



            break;



        }



    }







    return true;



}







#include "../settings.h"



void UI::renderDebug()



{



    static bool s_labelsCleared = false;



    if (!s_labelsCleared) {



        if(label2) label2->setText(" ");



        if(label3) label3->setText(" ");



        if(label4) label4->setText(" ");



        s_labelsCleared = true;



    }







    // Throttle expensive mallinfo heap walk to once every 3 seconds



    static uint32_t s_lastMemCheck = 0;



    uint32_t nowTicks = CTimer::m_snTimeInMillisecondsNonClipped;



    if (nowTicks - s_lastMemCheck > 3000) {



        s_lastMemCheck = nowTicks;



        struct mallinfo memInfo = mallinfo();



        int totalAllocatedMB  = memInfo.uordblks / (1024 * 1024);



        if (totalAllocatedMB >= 600)



        {



            CStreaming::MakeSpaceFor(500);



        }



    }







    if (!m_bShowFPSInfo || !pSettings->Get().iFPSCounter || m_chat->active() || m_keyboard->visible() || IsClassicHudMode())



    {



        if(label) label->setText(" ");



        return;



    }







    static float fps = 60.f;



    static auto lastTick = CTimer::m_snTimeInMillisecondsNonClipped;



    if(CTimer::m_snTimeInMillisecondsNonClipped - lastTick > 500) {



        lastTick = CTimer::m_snTimeInMillisecondsNonClipped;



        fps = std::clamp(CTimer::game_FPS, 10.f, (float) 120);



    }







    char szStr[30];



    snprintf(&szStr[0], sizeof(szStr), "FPS: %.0f", fps);



    ImVec2 pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(1080.0f - UISettings::fontSize() * 3.5));



    label->setText(&szStr[0]);



    label->setPosition(pos);



}







void UI::PushToBufferedQueueTextDrawPressed(uint16_t textdrawId)



{



    BUFFERED_COMMAND_TEXTDRAW* pCmd = m_BufferedCommandTextdraws.WriteLock();







    pCmd->textdrawId = textdrawId;







    m_BufferedCommandTextdraws.WriteUnlock();



}







void UI::ProcessPushedTextdraws()



{



    BUFFERED_COMMAND_TEXTDRAW* pCmd = nullptr;



    while (pCmd = m_BufferedCommandTextdraws.ReadLock())



    {



        RakNet::BitStream bs;



        bs.Write(pCmd->textdrawId);



        pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false, UNASSIGNED_NETWORK_ID, 0);



        m_BufferedCommandTextdraws.ReadUnlock();



    }



}







void UI::SetEat(float eate){



    eat = static_cast<int>(eate);



}



void UI::SetDrink(float drinke){



    drink = static_cast<int>(drinke);



}







void UI::SetBankMoney(uint32_t bank)



{



    bankMoney = bank;



    FLog("SetBankMoney: %u", bankMoney);



}







int UI::GetEat(){



    return eat;



}







int UI::GetDrink(){



    return drink;



}



int UI::GetBankMoney() {



    return bankMoney;



}







void UI::SetFuel(float fuel) {



    m_fuel = static_cast<uint8_t>(fuel);



}







void UI::ShowSpeed(){



    if (!pJavaWrapper) return;



    static bool s_speedAlreadyHidden = false;



    if (s_speedAlreadyHidden) return;



    s_speedAlreadyHidden = true;







    if (!pGame || !pNetGame || !pGame->FindPlayerPed()->IsInVehicle()) {



        pJavaWrapper->HideSpeed();



        return;



    }



    if (pGame->FindPlayerPed()->IsAPassenger()) {



        pJavaWrapper->HideSpeed();



        return;



    }



    //скрытие спидака ебучего #CRMPGOVNO



    if (gMobileMenu->pendingScreen){



        pJavaWrapper->HideSpeed();



        return;



    }







    int i_speed = 0;



    int vehicleHP = 0;



    CVehicle *pVehicle = nullptr;



    CVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();



    CPlayerPed *pPlayerPed = pGame->FindPlayerPed();



    VEHICLEID id = pVehiclePool->FindIDFromGtaPtr(pPlayerPed->GetGtaVehicle());



    pVehicle = pVehiclePool->GetAt(id);







    if (pUI->m_chat->active()){



        pJavaWrapper->HideSpeed();



        return;



    }







    if(pPlayerPed)



    {



        if(pVehicle && pVehicle->m_pVehicle)



        {



            CVector vecMoveSpeed = pVehicle->m_pVehicle->GetMoveSpeed();;



            i_speed = sqrt((vecMoveSpeed.x * vecMoveSpeed.x) + (vecMoveSpeed.y * vecMoveSpeed.y) + (vecMoveSpeed.z * vecMoveSpeed.z)) * 180;



            vehicleHP = (int)(pVehicle->m_pVehicle->fHealth / 10.0f);







            // Holatlarni to'g'ridan-to'g'ri avtomobildan olamiz



            bEngine = pVehicle->m_pVehicle->m_nVehicleFlags.bEngineOn;



            bLights = pVehicle->m_pVehicle->m_nVehicleFlags.bLightsOn;



            



            // Eshiklar holati (0 - ochiq, boshqa qiymatlar - qulflangan)



            bDoor = (pVehicle->m_pVehicle->m_nDoorLock != CARLOCK_UNLOCKED && 



                     pVehicle->m_pVehicle->m_nDoorLock != CARLOCK_NOT_USED) ? 1 : 0;



        }



    }



    // Disabled launcher speedometer per user request (server has its own speedometer)



    pJavaWrapper->HideSpeed();



}



void UI::renderKeys()
{
    if (!pNetGame) return;
    if (m_dialog && m_dialog->visible()) return;
    if (pGame && !pGame->IsToggledHUDElement(HUD_ELEMENT_BUTTONS)) return;

    if (IsClassicHudMode()) {
#ifndef NDEBUG
        ClassicHud::RenderFps();
#endif
        ClassicHud::RenderButtons();
        s_keysWindowRect = ClassicHud::m_keysWindowRect;
    } else {
        GloryHud::RenderButtons();
        s_keysWindowRect = GloryHud::m_keysWindowRect;
    }
}
