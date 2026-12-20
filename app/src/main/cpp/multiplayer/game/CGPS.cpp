#include "CGPS.hpp"
#include "RoadGraph.hpp"
#include "gui/gui.h"
#include "game.h"
#include "playerped.h"
#include "Widgets/TouchInterface.h"
#include "../net/netgame.h"
#include "armhook/patch.h"
#include <future>
#include <memory>

extern CNetGame* pNetGame;
extern CGame* pGame;
namespace {
using roads::Point;
struct Plan {
    std::unique_ptr<roads::Graph> graph;
    unsigned revision=0;
    bool reachable=false;
};
struct Navigator {
    int blip=-1;
    unsigned revision=1;
    Point target{},last{};
    uint32_t updated=0;
    std::vector<Point> line;
    Plan plan;
    std::future<Plan> work;

    void change(int id,Point dest) {
        blip=id;
        target=dest;
        ++revision;
        line.clear();
        updated=0;
    }

    void update(Point here) {
        if (work.valid()) {
            if (work.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return;
            try { plan=work.get(); }
            catch (...) { plan.revision=revision; plan.reachable=false; return; }
            if (!plan.graph) FLog("GPS: unable to read road data from gta3.img");
        }
        if (plan.revision!=revision) {
            if (!g_pszStorage || !*g_pszStorage) return;
            std::string file=std::string(g_pszStorage)+"/texdb/gta3.img";
            // Only immutable coordinates and an owned graph cross threads.
            auto build=[file,here,goal=target,rev=revision,graph=std::move(plan.graph)]() mutable {
                Plan result;
                result.revision=rev;
                if (!graph) {
                    graph=std::make_unique<roads::Graph>();
                    std::unique_ptr<FILE,decltype(&fclose)> in(fopen(file.c_str(),"rb"),fclose);
                    if (!graph->load(in.get())) return result;
                }
                result.reachable=graph->target(goal,here);
                result.graph=std::move(graph);
                return result;
            };
            try { work=std::async(std::launch::async,std::move(build)); }
            catch (...) { plan.revision=revision; plan.reachable=false; }
            return;
        }
        if (!plan.graph || !plan.reachable) return;
        uint32_t now=GetTickCount();
        if (!updated || (now-updated>=300 && roads::squared(last,here)>4.f)) {
            line=plan.graph->route(here);
            last=here;
            updated=now;
        }
        if (!line.empty()) line.front()=here;
    }
};
Navigator nav;

CVector const* playerPosition() {
    if (!pNetGame || pNetGame->GetGameState()!=GAMESTATE_CONNECTED) return nullptr;
    auto pool=pNetGame->GetPlayerPool();
    auto local=pool ? pool->GetLocalPlayer() : nullptr;
    auto player=local ? local->GetPlayerPed() : nullptr;
    if (!player || !player->m_pPed) return nullptr;
    const auto& pos=player->m_pPed->GetPosition();
    return std::isfinite(pos.x) && std::isfinite(pos.y) && std::isfinite(pos.z) ? &pos : nullptr;
}

struct XY { float x,y; };
struct Segment { XY a,b; };

// Clip in normalized radar coordinates before the widget's scale and translation.
bool clip(XY& a,XY& b) {
    float x=b.x-a.x,y=b.y-a.y;
    float len=x*x+y*y, dot=a.x*x+a.y*y;
    float disc=dot*dot-len*(a.x*a.x+a.y*a.y-.90f);
    if (len<1e-10f || disc<=0.f) return false;
    float root=std::sqrt(disc);
    float t0=std::max(0.f,(-dot-root)/len),t1=std::min(1.f,(-dot+root)/len);
    if (t0>=t1) return false;
    b={a.x+x*t1,a.y+y*t1};
    a={a.x+x*t0,a.y+y*t0};
    return true;
}

void paint(const std::vector<Segment>& segments,float width) {
    if (segments.empty() || !RwRenderStateGet || !RwRenderStateSet ||
        !RwIm2DRenderPrimitive || !RwIm2DGetNearScreenZ) return;
    struct State { RwRenderState key; uintptr_t value,old=0; };
    State states[]={{rwRENDERSTATETEXTURERASTER,0},{rwRENDERSTATEZTESTENABLE,0},
        {rwRENDERSTATEZWRITEENABLE,0},{rwRENDERSTATECULLMODE,rwCULLMODECULLNONE},
        {rwRENDERSTATEVERTEXALPHAENABLE,0}};
    for (auto& s:states) if (!RwRenderStateGet(s.key,&s.old)) return;
    for (auto& s:states) RwRenderStateSet(s.key,reinterpret_cast<void*>(s.value));
    const float z=RwIm2DGetNearScreenZ();
    RwIm2DVertex vertices[192]{};
    int used=0;
    auto flush=[&]() {
        if (used) RwIm2DRenderPrimitive(rwPRIMTYPETRILIST,vertices,used);
        used=0;
    };
    for (int pass=0;pass<2;++pass) {
        const float half=width*(pass ? .5f : .82f);
        for (auto& seg:segments) {
            XY a=seg.a,b=seg.b;
            float dx=b.x-a.x,dy=b.y-a.y;
            float len=std::sqrt(dx*dx+dy*dy);
            if (!(len>.02f)) continue;
            dx*=half/len; dy*=half/len;
            XY corners[]={{a.x-dx-dy,a.y-dy+dx},{a.x-dx+dy,a.y-dy-dx},
                          {b.x+dx-dy,b.y+dy+dx},{b.x+dx+dy,b.y+dy-dx}};
            for (int i:{0,1,2,2,1,3}) {
                auto v=&vertices[used++];
                RwIm2DVertexSetScreenX(v,corners[i].x);
                RwIm2DVertexSetScreenY(v,corners[i].y);
                RwIm2DVertexSetScreenZ(v,z);
                RwIm2DVertexSetRecipCameraZ(v,1.f);
                RwIm2DVertexSetIntRGBA(v,pass?197:45,pass?85:21,pass?255:69,255);
            }
            if (used==192) flush();
        }
        flush();
    }
    for (auto& s:states) RwRenderStateSet(s.key,reinterpret_cast<void*>(s.old));
}
}

GPS::GPS() {
    enabled=false;
    marker=CUtil::LoadTextureFromDB("txd","radar_waypoint");
}
void GPS::Set(CVector pos,bool toggle) {
    // Server checkpoints and the player's manual waypoint have independent lifetimes.
    to=pos;
    enabled=toggle;
}
void GPS::Waypoint(int id,CVector pos) {
    if (id!=-1 && std::isfinite(pos.x) && std::isfinite(pos.y))
        nav.change(id,{pos.x,pos.y,std::isfinite(pos.z) ? pos.z : 0.f});
}
void GPS::ClearWaypoint(int id) {
    if (nav.blip==id) nav.change(-1,{});
}
void GPS::DrawRoute(bool map) {
    if (nav.blip==-1 || !RsGlobal) return;
    auto pos=playerPosition();
    if (!pos) return;
    Point here{pos->x,pos->y,pos->z};
    // A server can teleport us to the pin immediately after RPC_MapMarker.
    // Arrival only hides the line. ClearBlip owns the lifetime of the pin.
    if (roads::squared(here,nav.target,0.f)<100.f) {
        nav.line.clear();
        nav.updated=0;
        return;
    }
    nav.update(here);
    if (nav.line.size()<2) return;

    using Transform=void (*)(XY&,const XY&);
    static auto radar=reinterpret_cast<Transform>(CHook::getSym("_ZN6CRadar35TransformRealWorldPointToRadarSpaceER9CVector2DRKS0_"));
    static auto screen=reinterpret_cast<Transform>(CHook::getSym("_ZN6CRadar32TransformRadarPointToScreenSpaceER9CVector2DRKS0_"));
    static std::vector<Segment> segments;
    segments.clear();
    XY previous{};
    radar(previous,{here.x,here.y});
    for (size_t i=1;i<nav.line.size();++i) {
        XY a=previous,b{};
        radar(b,{nav.line[i].x,nav.line[i].y});
        previous=b;
        if (!map && !clip(a,b)) continue;
        Segment seg{};
        screen(seg.a,a); screen(seg.b,b);
        // The pause map uses a 448-unit canvas. The gameplay widget already returns pixels.
        if (map) {
            const float scale=RsGlobal->maximumHeight/448.f;
            seg.a.x*=scale; seg.a.y*=scale;
            seg.b.x*=scale; seg.b.y*=scale;
        }
        if (!std::isfinite(seg.a.x+seg.a.y+seg.b.x+seg.b.y)) continue;
        if (std::max(seg.a.x,seg.b.x)<0 || std::min(seg.a.x,seg.b.x)>RsGlobal->maximumWidth ||
            std::max(seg.a.y,seg.b.y)<0 || std::min(seg.a.y,seg.b.y)>RsGlobal->maximumHeight) continue;
        segments.push_back(seg);
    }
    if (map) {
        paint(segments,std::clamp(RsGlobal->maximumHeight*.0045f,2.5f,7.f));
        return;
    }

    // Draw after GTA composites the radar texture. Use the same ImGui layer as
    // the in-world pin so the radar mask and subsequent map tiles cannot cover it.
    auto draw=ImGui::GetBackgroundDrawList();
    if (!draw || segments.empty()) return;
    const float width=std::clamp(RsGlobal->maximumHeight*.0055f,3.f,8.f);
    for (int pass=0;pass<2;++pass) {
        const auto color=pass ? IM_COL32(255,66,201,255) : IM_COL32(44,12,52,245);
        const float thickness=pass ? width : width+2.5f;
        for (const auto& seg:segments)
            draw->AddLine({seg.a.x,seg.a.y},{seg.b.x,seg.b.y},color,thickness);
    }
}

void GPS::RenderMarker() {
    if ((!enabled && nav.blip==-1) || !marker || !marker->raster) return;
    auto player=playerPosition();
    if (!player) return;
    CVector target=nav.blip!=-1 ? CVector(nav.target.x,nav.target.y,nav.target.z) : to;
    target.z+=1.5f;
    CVector screen{};
    using Project=bool(*)(const CVector&,CVector*,float*,float*,bool,bool);
    static auto project=reinterpret_cast<Project>(CHook::getSym("_ZN7CSprite15CalcScreenCoorsERK5RwV3dPS0_PfS4_bb"));
    float w=0,h=0;
    project(target,&screen,&w,&h,false,false);
    if (!(screen.z>=1.f) || !std::isfinite(screen.x+screen.y)) return;
    auto draw=ImGui::GetBackgroundDrawList();
    if (!draw) return;
    draw->AddImage((ImTextureID)marker->raster,{screen.x-23,screen.y-23},{screen.x+23,screen.y+23});
    float dist=std::hypot(player->x-target.x,player->y-target.y);
    if (nav.blip!=-1 && !nav.line.empty()) {
        dist=0;
        for (size_t i=1;i<nav.line.size();++i)
            dist+=std::sqrt(roads::squared(nav.line[i-1],nav.line[i],0.f));
    }
    char text[32];
    if (dist<1000) snprintf(text,sizeof(text),"%.0f m",dist);
    else snprintf(text,sizeof(text),"%.2f km",dist/1000);
    float x=screen.x-ImGui::CalcTextSize(text).x*.5f;
    draw->AddText({x+1,screen.y+27},IM_COL32(0,0,0,220),text);
    draw->AddText({x,screen.y+26},IM_COL32(255,255,255,255),text);
}
void GPS::DoPathDraw() {
    if (nav.blip!=-1 && pGame && !pGame->IsGamePaused() && CTouchInterface::m_pWidgets) {
        auto widget=CTouchInterface::m_pWidgets[WIDGET_RADAR];
        if (widget && widget->m_bEnabled) DrawRoute(false);
    }
    RenderMarker();
}
