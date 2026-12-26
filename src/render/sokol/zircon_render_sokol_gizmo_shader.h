#pragma once

#include "zircon_render_sokol_shader_payload.h"

#if defined(KOTEK_USE_RENDER_SOKOL_GL)
static const char gizmo_vs_glsl[] = R"GLSL(#version 330 core
layout(location = 0) in vec3 a_position;
uniform mat4 u_modelViewProj;
void main()
{
	gl_Position = u_modelViewProj * vec4(a_position, 1.0);
}
)GLSL";
static const unsigned int gizmo_vs_glsl_len = sizeof(gizmo_vs_glsl) - 1;
static const char gizmo_fs_glsl[] = R"GLSL(#version 330 core
layout(location = 0) out vec4 o_color;
uniform vec4 u_color;
void main()
{
	o_color = u_color;
}
)GLSL";
static const unsigned int gizmo_fs_glsl_len = sizeof(gizmo_fs_glsl) - 1;
#else
#include "zircon_render_sokol_gizmo_vs_blob.inc"
#include "zircon_render_sokol_gizmo_fs_blob.inc"
#endif

inline zircon_sokol_shader_payload_t zircon_sokol_gizmo_vs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {gizmo_vs_glsl, gizmo_vs_glsl_len};
#else
	return {gizmo_vs_dxbc, gizmo_vs_dxbc_len};
#endif
}

inline zircon_sokol_shader_payload_t zircon_sokol_gizmo_fs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {gizmo_fs_glsl, gizmo_fs_glsl_len};
#else
	return {gizmo_fs_dxbc, gizmo_fs_dxbc_len};
#endif
}
