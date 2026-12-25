#pragma once

// Exact port of set_camera_direction (PREVIEW MANAGER 0x402DB9D8):
void set_camera_direction(
    uint8_t* camCtx,
    const float* dir);

int32_t create_clip_screen(int32_t partition, int32_t width, int32_t height, float viewAngle);
int32_t create_transform_matrix_set(int32_t partition);
void update_camera_obj(uint8_t* camObj);  // canonical: manager/camera/camera_update.h:946

// Exact port of gluGetLookAtPosition (PREVIEW MANAGER 0x40213670):
// UPGRADED: mods -- gluGetLookAtPosition is hookable
inline void gluGetLookAtPosition(float* out, float distance) {
    AOM_MOD_HOOK(gluGetLookAtPosition, out, distance);
    CameraContext* ctx = get_cur_camera_context();
    const float* dir = ctx->direction;  // 4006368c addiu v1,v0,336
    const float* pos = ctx->position;   // 400636a4 addiu v0,v0,320
    out[0] = pos[0] + dir[0] * distance;
    out[1] = pos[1] + dir[1] * distance;
    out[2] = pos[2] + dir[2] * distance;
    out[3] = pos[3];
}
