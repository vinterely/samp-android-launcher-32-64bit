#pragma once
#include <algorithm>
#include <array>
#include <cstdlib>
#include <strings.h>
#include <functional>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <limits>
#include <queue>
#include <vector>

namespace roads {
struct Point { float x,y,z; };
inline float squared(Point a,Point b,float vertical=1.f) {
    float x=a.x-b.x,y=a.y-b.y,z=(a.z-b.z)*vertical;
    return x*x+y*y+z*z;
}
inline Point project(Point p,Point a,Point b) {
    float x=b.x-a.x, y=b.y-a.y;
    float t=std::clamp(((p.x-a.x)*x+(p.y-a.y)*y)/std::max(.01f,x*x+y*y),0.f,1.f);
    return {a.x+x*t,a.y+y*t,a.z+(b.z-a.z)*t};
}
class Graph {
    struct Edge { int from,to; float length; };
    struct Node { Point pos; bool road; std::vector<int> incoming, outgoing; };
    std::vector<Node> nodes;
    std::vector<Edge> edges;
    std::vector<int> next;
    std::vector<float> cost;
    Point goal{},finish{};
    template<class T> static T read(const uint8_t* p) {
        T v; memcpy(&v,p,sizeof(v)); return v;
    }
    struct Area {
        std::vector<uint8_t> data;
        unsigned total=0,cars=0,nav=0,links=0,base=0;
        const uint8_t* node(unsigned i) const { return data.data()+20+28*i; }
    };
public:
    // Read just the 64 path entries of the installed VER2 archive. Node and
    // navigation-link records are disk structures, independent of pointer width.
    bool load(FILE* file) {
        nodes.clear(); edges.clear(); next.clear(); cost.clear();
        uint8_t header[8];
        if (!file || fread(header,1,8,file)!=8 || memcmp(header,"VER2",4)) return false;
        unsigned count=read<uint32_t>(header+4);
        if (!count || count>100000) return false;
        std::vector<uint8_t> directory(count*32);
        if (fread(directory.data(),32,count,file)!=count) return false;
        std::array<Area,64> areas;
        for (unsigned i=0;i<count;++i) {
            auto entry=directory.data()+32*i;
            char name[25]={};
            memcpy(name,entry+8,24);
            if (strncasecmp(name,"nodes",5)) continue;
            char* end=nullptr;
            long index=strtol(name+5,&end,10);
            if (end==name+5 || index<0 || index>=64 || strcasecmp(end,".dat")) continue;
            auto& area=areas[index];
            unsigned bytes=2048u*read<uint16_t>(entry+4);
            uint64_t offset=2048ull*read<uint32_t>(entry);
            if (!bytes || bytes>512*1024 || !area.data.empty() || offset>0x7fffffffu ||
                fseek(file,long(offset),SEEK_SET)) return false;
            area.data.resize(bytes);
            auto d=area.data.data();
            if (fread(d,1,bytes,file)!=bytes) return false;
            area.total=read<uint32_t>(d);
            area.cars=read<uint32_t>(d+4);
            area.nav=read<uint32_t>(d+12);
            area.links=read<uint32_t>(d+16);
            if (area.total>12000 || area.cars>area.total || area.nav>1024 || area.links>65535 ||
                20+28*area.total+14*area.nav+6*area.links+768>bytes) return false;
            area.base=nodes.size();
            if (nodes.size()+area.cars>100000) return false;
            for (unsigned j=0;j<area.cars;++j) {
                auto p=area.node(j);
                if (read<uint16_t>(p+18)!=index || read<uint16_t>(p+20)!=j) return false;
                Point pos{read<int16_t>(p+8)/8.f,read<int16_t>(p+10)/8.f,read<int16_t>(p+12)/8.f};
                nodes.push_back({pos,!(p[24]&0x80),{},{}}); // exclude boat nodes
            }
        }
        for (unsigned a=0;a<64;++a) {
            auto& area=areas[a];
            if (area.data.empty()) return false;
            auto links=area.node(area.total)+14*area.nav;
            auto refs=links+4*area.links+768;
            for (unsigned i=0;i<area.cars;++i) {
                int from=area.base+i;
                if (!nodes[from].road) continue;
                auto p=area.node(i);
                unsigned start=read<uint16_t>(p+16),stop=start+(p[24]&15);
                if (stop>area.links) return false;
                for (unsigned j=start;j<stop;++j) {
                    unsigned b=read<uint16_t>(links+4*j), k=read<uint16_t>(links+4*j+2);
                    if (b>=64 || k>=areas[b].cars) continue;
                    int to=areas[b].base+k;
                    if (!nodes[to].road || from==to) continue;
                    unsigned ref=read<uint16_t>(refs+2*j);
                    auto& owner=areas[ref>>10];
                    if ((ref&1023)>=owner.nav) continue;
                    auto nav=owner.node(owner.total)+14*(ref&1023);
                    bool forward=read<uint16_t>(nav+4)==a && read<uint16_t>(nav+6)==i;
                    if (!((nav[11]>>(forward?3:0))&7)) continue;
                    float length=std::sqrt(squared(nodes[from].pos,nodes[to].pos));
                    if (length<.01f) continue;
                    nodes[to].incoming.push_back(edges.size());
                    nodes[from].outgoing.push_back(to);
                    edges.push_back({from,to,length});
                }
            }
        }
        return !edges.empty();
    }
    // A reverse shortest-path tree is reusable while driving, even after a wrong turn.
    bool target(Point dest,Point origin) {
        goal=dest;
        cost.assign(nodes.size(),std::numeric_limits<float>::infinity());
        next.assign(nodes.size(),-1);
        // Some airport and service roads are disconnected. Snap the pin to
        // a road reachable from the starting neighbourhood, even on a one-way.
        std::vector<uint8_t> reachable(nodes.size());
        std::vector<int> pending;
        float nearest=std::numeric_limits<float>::infinity();
        for (auto& node:nodes)
            if (!node.outgoing.empty()) nearest=std::min(nearest,squared(origin,node.pos,1.6f));
        float radius=std::sqrt(nearest)+40.f;
        for (size_t i=0;i<nodes.size();++i) {
            if (squared(origin,nodes[i].pos,1.6f)>radius*radius) continue;
            reachable[i]=1;
            pending.push_back(i);
        }
        while (!pending.empty()) {
            int id=pending.back(); pending.pop_back();
            for (int out:nodes[id].outgoing) {
                if (reachable[out]) continue;
                reachable[out]=1;
                pending.push_back(out);
            }
        }
        float best=300.f*300.f;
        for (auto& e:edges) {
            if (!reachable[e.from]) continue;
            Point q=project(dest,nodes[e.from].pos,nodes[e.to].pos);
            float d=squared(q,dest,0.f);
            if (d<best) { best=d; finish=q; }
        }
        if (best>=300.f*300.f) return false;
        using Item=std::pair<float,int>;
        std::priority_queue<Item,std::vector<Item>,std::greater<Item>> queue;
        for (auto& e:edges) {
            auto p=nodes[e.from].pos;
            if (squared(project(finish,p,nodes[e.to].pos),finish)>.01f) continue;
            float d=std::sqrt(squared(p,finish));
            if (d<cost[e.from]) { cost[e.from]=d; queue.emplace(d,e.from); }
        }
        while (!queue.empty()) {
            auto [d,id]=queue.top(); queue.pop();
            if (d>cost[id]) continue;
            for (int i:nodes[id].incoming) {
                auto& edge=edges[i];
                float candidate=d+edge.length;
                if (candidate<cost[edge.from]) {
                    next[edge.from]=id;
                    cost[edge.from]=candidate;
                    queue.emplace(candidate,edge.from);
                }
            }
        }
        return true;
    }
    std::vector<Point> route(Point start) const {
        if (cost.empty()) return {};
        float best=250.f*250.f, length=std::numeric_limits<float>::infinity();
        Point first{};
        int id=-1;
        for (auto& e:edges) {
            auto a=nodes[e.from].pos,b=nodes[e.to].pos;
            auto p=project(start,a,b);
            float d=squared(start,p,1.6f);
            if (d>best+.01f) continue;
            bool direct=squared(project(finish,p,b),finish)<.01f;
            float remaining=direct ? std::sqrt(squared(p,finish)) : std::sqrt(squared(p,b))+cost[e.to];
            if (!std::isfinite(remaining) || (d>=best-.01f && remaining>=length)) continue;
            best=d; length=remaining; first=p; id=direct ? -1 : e.to;
        }
        if (!std::isfinite(length)) return {};
        std::vector<Point> result{start,first};
        while (id>=0 && result.size()<nodes.size()+2) {
            result.push_back(nodes[id].pos); id=next[id];
        }
        result.push_back(finish);
        result.push_back(goal);
        return result;
    }
};
}
