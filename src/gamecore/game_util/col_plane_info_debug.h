#pragma once

#include "game_util_decls.h"
#include "../camera/camera_slope_cntrl_struct.h"

namespace gamecore {
// Exact port of GAMEUTIL_disp_col_plane_info_debug (PREVIEW GAMECORE 0x40107ED0)
// UPGRADED: mods -- GAMEUTIL_disp_col_plane_info_debug is hookable
inline float GAMEUTIL_disp_col_plane_info_debug(float posX, float posY, float lineHeight, ColPlaneInfoFilter* data) {
    AOM_MOD_HOOK(GAMEUTIL_disp_col_plane_info_debug, posX, posY, lineHeight, data);
    int32_t x = static_cast<int32_t>(posX);
    ::manager::kColor(0.6f, 1.0f, 0.6f, 1.0f, 0);

    float y;

    if (data->exist == 1) {
        // 40107f60 kPrintf(s6, (int)posY, 0x4020B198); delay slot 40107f64 does the add,
        // so the printed y is the PRE-increment posY.
        ::manager::kPrintf(
            x, static_cast<int32_t>(posY),
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strColPlanePresent)));
        y = posY + lineHeight;
        int32_t yNormal = static_cast<int32_t>(y);  // s3, 40107f70/f74

        double n0 = static_cast<double>(data->plane[0]);  // 40107f78
        y = y + lineHeight;                               // 40107f80
        int32_t yPosition = static_cast<int32_t>(y);      // s4, f88/f8c
        double n1 = static_cast<double>(data->plane[1]);  // 40107f90
        double n2 = static_cast<double>(data->plane[2]);  // 40107fa0
        y = y + lineHeight;                               // 40107fa4
        ::manager::kPrintf(
            x, yNormal, ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strNormalFmt)),
            n0, n1, n2);  // 40107fc0

        double p0 = static_cast<double>(data->position[0]);  // 40107fcc
        double p1 = static_cast<double>(data->position[1]);  // 40107fd8
        double p2 = static_cast<double>(data->position[2]);  // 40107fe4
        ::manager::kPrintf(
            x, yPosition,
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strPositionFmt)), p0, p1,
            p2);  // 40108000

        if (data->geometryP != 0) {
            ::manager::kPrintf(x, static_cast<int32_t>(y),
                               ::kernel::ps2mem::ps2ptr<const char>(
                                   static_cast<std::uint32_t>(cell::gamecore::strGeometryPPresent)));  // 40108024
        } else {
            ::manager::kPrintf(x, static_cast<int32_t>(y),
                               ::kernel::ps2mem::ps2ptr<const char>(
                                   static_cast<std::uint32_t>(cell::gamecore::strGeometryPAbsent)));  // 40108048
        }
        y = y + lineHeight;  // 40108030/54
    } else {
        // 40108058: f20 is still posY here — the 40107f64 add is on the taken path only.
        ::manager::kPrintf(
            static_cast<int32_t>(posX), static_cast<int32_t>(posY),
            ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strColPlaneAbsent)));
        y = posY + lineHeight;  // 40108074
    }
    return y;
}

// Exact port of GAMEUTIL_disp_col_plane_info_filter_debug (PREVIEW GAMECORE 0x40109768)
// UPGRADED: mods -- GAMEUTIL_disp_col_plane_info_filter_debug is hookable
inline float GAMEUTIL_disp_col_plane_info_filter_debug(float posX, float posY, float lineHeight,
                                                       ColPlaneInfoFilter* data) {
    AOM_MOD_HOOK(GAMEUTIL_disp_col_plane_info_filter_debug, posX, posY, lineHeight, data);
    int32_t x = static_cast<int32_t>(posX);  // s4

    float y = GAMEUTIL_disp_col_plane_info_debug(posX, posY, lineHeight, data);

    int32_t yLine1 = static_cast<int32_t>(y);                // s3, 4097b8/bc
    double a = static_cast<double>(data->nonexistenceTime);  // 401097c0
    y = y + lineHeight;                                      // (delay) 4097c4
    double b = static_cast<double>(data->eraseTime);         // 401097cc
    ::manager::kPrintf(
        x, yLine1,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strAbsentEraseTimeFmt)), a,
        b);  // 401097e4

    int32_t yLine2 = static_cast<int32_t>(y);                           // s2, 4097f4/f8
    double c = static_cast<double>(::vu0::ps2_sqrt(data->distanceSq));  // 4097fc
    y = y + lineHeight;                                                 // 40109804
    double d = static_cast<double>(data->updateDistance);               // 40109810
    ::manager::kPrintf(
        x, yLine2,
        ::kernel::ps2mem::ps2ptr<const char>(static_cast<std::uint32_t>(cell::gamecore::strCurrentUpdateDistFmt)), c,
        d);  // 40109828

    return y + lineHeight;  // 40109830
}

}  // namespace gamecore
