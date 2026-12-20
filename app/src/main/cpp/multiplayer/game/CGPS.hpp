//
// Created by kuzia on 15.09.2025.
//

#ifndef LR64_GPS_H
#define LR64_GPS_H
#include "jni.h"
#include "main.h"
#include "Vector.h"

class GPS {
public:
    static inline CVector to;
    static void DoPathDraw();
    static void Set(CVector pos, bool toggle);
    static inline  bool enabled = false;

    GPS();
    static inline RwTexture* marker = nullptr;

    static void RenderMarker();
    static void Waypoint(int id, CVector pos);
    static void ClearWaypoint(int id);
    static void DrawRoute(bool map);
};


#endif //LR64_GPS_H
