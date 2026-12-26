#pragma once

#include "zircon_render_sokol_shader_payload.h"

#if defined(KOTEK_USE_RENDER_SOKOL_GL)
static const char grid_vs_glsl[] = R"GLSL(#version 330 core
out vec2 v_ndc;
void main()
{
	int vertex_id = gl_VertexID;
	vec2 ndc = vec2(float((vertex_id << 1) & 2), float(vertex_id & 2)) * 2.0 - 1.0;
	gl_Position = vec4(ndc, 0.0, 1.0);
	v_ndc = ndc;
}
)GLSL";
static const unsigned int grid_vs_glsl_len = sizeof(grid_vs_glsl) - 1;

static const char grid_fs_glsl[] = R"GLSL(#version 330 core
in vec2 v_ndc;
layout(location = 0) out vec4 o_color;
uniform mat4 u_editorInvViewProj;
uniform vec4 u_cameraPos;
uniform vec4 u_editorGridRight;
uniform vec4 u_editorGridUp;
uniform vec4 u_editorGridForward;
uniform vec4 u_editorGridProjection;
const float kMajorLineEvery = 10.0;
const float kFadeDistance = 75.0;
const float kCellAlpha = 0.35;
const float kMajorAlpha = 0.70;
const float kAxisAlpha = 0.90;
const vec3 kCellColor = vec3(0.42, 0.42, 0.45);
const vec3 kMajorColor = vec3(0.60, 0.60, 0.64);
const vec3 kAxisXColor = vec3(0.86, 0.28, 0.28);
const vec3 kAxisZColor = vec3(0.28, 0.46, 0.86);
float grid_coverage(vec2 coord)
{
	vec2 derivative = fwidth(coord);
	vec2 distance_to_line = abs(fract(coord - 0.5) - 0.5) /
		max(derivative, vec2(1e-6, 1e-6));
	return 1.0 - min(min(distance_to_line.x, distance_to_line.y), 1.0);
}
float axis_coverage(float coordinate)
{
	float derivative = fwidth(coordinate);
	return 1.0 - min(abs(coordinate) / max(derivative, 1e-6), 1.0);
}
void main()
{
	vec3 ray_origin;
	vec3 ray_direction;
	bool is_orthographic = u_editorGridProjection.x > 0.5;
	uint grid_plane = is_orthographic ? uint(u_editorGridProjection.w + 0.5) : 0u;
	if (is_orthographic)
	{
		ray_origin = u_cameraPos.xyz + u_editorGridRight.xyz * v_ndc.x +
			u_editorGridUp.xyz * v_ndc.y;
		ray_direction = u_editorGridForward.xyz;
	}
	else
	{
		vec4 unprojected_near = u_editorInvViewProj * vec4(v_ndc, -1.0, 1.0);
		vec4 unprojected_far = u_editorInvViewProj * vec4(v_ndc, 1.0, 1.0);
		vec3 point_near = unprojected_near.xyz / unprojected_near.w;
		vec3 point_far = unprojected_far.xyz / unprojected_far.w;
		ray_origin = u_cameraPos.xyz;
		ray_direction = normalize(point_far - point_near);
	}
	float plane_origin = ray_origin.y;
	float plane_direction = ray_direction.y;
	if (grid_plane == 1u)
	{
		plane_origin = ray_origin.z;
		plane_direction = ray_direction.z;
	}
	else if (grid_plane == 2u)
	{
		plane_origin = ray_origin.x;
		plane_direction = ray_direction.x;
	}
	if (abs(plane_direction) < 1e-6)
		discard;
	float ray_length = -plane_origin / plane_direction;
	if (ray_length <= 0.0)
		discard;
	vec3 world = ray_origin + ray_direction * ray_length;
	float fade = 1.0 - clamp(ray_length / kFadeDistance, 0.0, 1.0);
	fade *= fade;
	vec2 grid_coordinates = world.xz;
	vec3 first_axis_color = kAxisXColor;
	vec3 second_axis_color = kAxisZColor;
	if (grid_plane == 1u)
	{
		grid_coordinates = world.xy;
		second_axis_color = vec3(0.28, 0.78, 0.32);
	}
	else if (grid_plane == 2u)
	{
		grid_coordinates = world.zy;
		first_axis_color = kAxisZColor;
		second_axis_color = vec3(0.28, 0.78, 0.32);
	}
	float cell = grid_coverage(grid_coordinates);
	float major = grid_coverage(grid_coordinates / kMajorLineEvery);
	float first_axis = axis_coverage(grid_coordinates.y);
	float second_axis = axis_coverage(grid_coordinates.x);
	vec3 color = kCellColor;
	float alpha = cell * kCellAlpha;
	color = mix(color, kMajorColor, major);
	alpha = max(alpha, major * kMajorAlpha);
	color = mix(color, first_axis_color, first_axis);
	alpha = max(alpha, first_axis * kAxisAlpha);
	color = mix(color, second_axis_color, second_axis);
	alpha = max(alpha, second_axis * kAxisAlpha);
	alpha *= fade;
	if (alpha <= 0.0)
		discard;
	o_color = vec4(color, alpha);
}
)GLSL";
static const unsigned int grid_fs_glsl_len = sizeof(grid_fs_glsl) - 1;
#else
#include "zircon_render_sokol_grid_vs_blob.inc"
#include "zircon_render_sokol_grid_fs_blob.inc"
#endif

inline zircon_sokol_shader_payload_t zircon_sokol_grid_vs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {grid_vs_glsl, grid_vs_glsl_len};
#else
	return {grid_vs_dxbc, grid_vs_dxbc_len};
#endif
}

inline zircon_sokol_shader_payload_t zircon_sokol_grid_fs(void)
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return {grid_fs_glsl, grid_fs_glsl_len};
#else
	return {grid_fs_dxbc, grid_fs_dxbc_len};
#endif
}
