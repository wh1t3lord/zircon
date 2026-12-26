#pragma once

#include "zircon_render_sokol_shader_payload.h"

#if defined(KOTEK_USE_RENDER_SOKOL_GL)
static const char editor_csg_fs_glsl[] = R"GLSL(#version 330 core
in vec3 v_worldPos;
in vec3 v_normal;
in vec4 v_color0;
layout(location = 0) out vec4 o_color;
uniform vec4 u_lightDir;
uniform vec4 u_lightColor;
uniform vec4 u_ambient;
uniform vec4 u_cameraPos;
void main()
{
	vec3 normal = normalize(v_normal);
	vec3 light_dir = normalize(u_lightDir.xyz);
	vec3 view_dir = normalize(u_cameraPos.xyz - v_worldPos);
	float ndotl = clamp(dot(normal, -light_dir), 0.0, 1.0);
	float specular = 0.0;
	if (ndotl > 0.0)
	{
		vec3 reflected = reflect(light_dir, normal);
		specular = pow(clamp(dot(reflected, view_dir), 0.0, 1.0), 32.0);
	}
	vec3 lighting = clamp(u_ambient.xyz + u_lightColor.xyz * (ndotl + specular),
		vec3(0.0), vec3(1.0));
	o_color = vec4(v_color0.rgb * lighting, v_color0.a);
}
)GLSL";
static const unsigned int editor_csg_fs_glsl_len = sizeof(editor_csg_fs_glsl) - 1;
#else
#include "zircon_render_sokol_model_fs_blob.inc"
#endif

inline zircon_sokol_shader_payload_t zircon_sokol_phong_fs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {editor_csg_fs_glsl, editor_csg_fs_glsl_len};
#else
	return {editor_csg_fs_dxbc, editor_csg_fs_dxbc_len};
#endif
}
