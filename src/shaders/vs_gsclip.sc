$input a_position, a_color0
$output v_color0

#include <bgfx_shader.sh>

// Host GS path 1: the vertex is already in the target's clip space, so it bypasses the view's
// camera. Cancelling the camera with its inverse moved the primitive by up to a few pixels as the
// camera changed (float error in model * view * proj).
void main()
{
    gl_Position = vec4(a_position, 1.0);
    v_color0 = a_color0;
}
