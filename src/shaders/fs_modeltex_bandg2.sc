$input v_texcoord0, v_normal, v_color0, v_fog, v_lodw, v_gsz, v_eye

#define MODELTEX_XFADE 1
#define MODELTEX_LEAN 1
#define MODELTEX_FOLD 2
#define MODELTEX_FRONT 1
#define MODELTEX_ATST 5
#define MODELTEX_ANISO 2
#define MODELTEX_MASK 1
#include <bgfx_shader.sh>
#include "modeltex_main.sh"
