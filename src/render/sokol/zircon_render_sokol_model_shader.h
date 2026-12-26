#pragma once

#include "zircon_render_sokol_shader_payload.h"
#include "zircon_render_sokol_phong_fragment.h"

#if defined(KOTEK_USE_RENDER_SOKOL_GL)
static const char model_static_vs_glsl[] = R"GLSL(#version 330 core
layout(location = 0) in vec3 a_position;
layout(location = 1) in vec3 a_normal;
layout(location = 2) in vec4 a_color0;
uniform mat4 u_model;
uniform mat4 u_viewProj;
out vec3 v_worldPos;
out vec3 v_normal;
out vec4 v_color0;
void main()
{
	vec4 world = u_model * vec4(a_position, 1.0);
	gl_Position = u_viewProj * world;
	v_worldPos = world.xyz;
	v_normal = mat3(u_model) * a_normal;
	v_color0 = a_color0;
}
)GLSL";
static const unsigned int model_static_vs_glsl_len = sizeof(model_static_vs_glsl) - 1;
#else
#include "zircon_render_sokol_model_vs_blob.inc"
#endif

inline zircon_sokol_shader_payload_t zircon_sokol_model_vs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {model_static_vs_glsl, model_static_vs_glsl_len};
#else
	return {model_static_vs_dxbc, model_static_vs_dxbc_len};
#endif
}
