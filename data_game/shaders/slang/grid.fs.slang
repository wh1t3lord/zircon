// grid.fs.slang — editor infinite grid, fragment stage. Conventions: see
// zircon_core.slang. Perspective rays come from the inverse view-projection;
// orthographic rays come from the explicit camera basis. Top/bottom use the
// world XZ plane, front/back XY and left/right ZY. Every view draws 1 m cells,
// 10 m major lines and its two colored world axes with distance fade. The pass
// renders alpha-blended, depth-tested with no depth write, under scene geometry.
//
// The perspective ray math is mirrored by the C++ helpers in
// zircon_render_graph_pass_editor_grid.h (the unit tests pin it) — keep them
// in sync.

import zircon_core;

// fragment-stage uniform buffer. The slot depends on the compile target:
// bgfx-vulkan expects the FS cbuffer at set 0 / binding 1
// (kSpirvFragmentBinding) and the NRI-dx12 path at register(b1, space0),
// but the bgfx d3d11 route (slang -target hlsl + fxc, compiled with
// -DZIRCON_SLANG_BGFX_FXC from cmake/zircon_slang_shaders.cmake) MUST sit
// at b0 — bgfx's d3d renderers bind the uniform cbuffer at slot 0 for BOTH
// stages (renderer_d3d11.cpp PSSetConstantBuffers(0, ...)), so a b1
// declaration there reads zeros (the 2026-09-03 "black screen" bug).
// Byte offsets are mirrored in cmake/zircon_slang_shaders.cmake. The inverse
// is deliberately pass-owned: bgfx's predefined cache can go stale when the
// editor switches cameras or projection kinds.
#ifdef ZIRCON_SLANG_BGFX_FXC
cbuffer GridParams : register(b0, space0)
#else
[[vk::binding(1, 0)]]
cbuffer GridParams : register(b1, space0)
#endif
{
	column_major float4x4 u_editorInvViewProj;
	float4 u_cameraPos; // xyz = world camera position (w unused, 16-byte slot)
	float4 u_editorGridRight;
	float4 u_editorGridUp;
	float4 u_editorGridForward;
	// x = projection kind, yz = ortho extents, w = grid plane (XZ/XY/ZY = 0/1/2)
	float4 u_editorGridProjection;
};

// cell/line parameters are shader constants (task Z3 P2d); the fade is in
// meters of ray length
static const float kMajorLineEvery = 10.0;   // one major line per N cells
static const float kFadeDistance = 75.0;     // ray length of full fade-out
static const float kCellAlpha = 0.35;        // peak alpha of the 1 m cells
static const float kMajorAlpha = 0.70;       // peak alpha of the 10 m lines
static const float kAxisAlpha = 0.90;        // peak alpha of the axis lines
static const float3 kCellColor = float3(0.42, 0.42, 0.45);
static const float3 kMajorColor = float3(0.60, 0.60, 0.64);
static const float3 kAxisXColor = float3(0.86, 0.28, 0.28); // X axis, red
static const float3 kAxisZColor = float3(0.28, 0.46, 0.86); // Z axis, blue

// antialiased coverage of the unit lattice through `coord` (filtered grid:
// the distance to the nearest lattice line measured in pixel units via
// fwidth, so a line is ~1 pixel wide at any zoom)
float grid_coverage(float2 coord)
{
	float2 derivative = fwidth(coord);
	float2 distance_to_line =
		abs(frac(coord - 0.5) - 0.5) / max(derivative, float2(1e-6, 1e-6));

	return 1.0 - min(min(distance_to_line.x, distance_to_line.y), 1.0);
}

// antialiased coverage of the single world line coordinate == 0 (the axis
// lines), same pixel-unit filtering as grid_coverage
float axis_coverage(float coordinate)
{
	float derivative = fwidth(coordinate);

	return 1.0 - min(abs(coordinate) / max(derivative, 1e-6), 1.0);
}

[shader("fragment")]
float4 fs_main(ZirconVsToFs_grid input) : SV_Target
{
	float3 ray_origin;
	float3 ray_direction;
	const bool is_orthographic = u_editorGridProjection.x > 0.5;
	// 0 = XZ (perspective/top/bottom), 1 = XY (front/back), 2 = ZY (sides)
	const uint grid_plane = is_orthographic
		? uint(u_editorGridProjection.w + 0.5)
		: 0;

	if (is_orthographic)
	{
		// the basis vectors already carry the orthographic extents
		ray_origin = u_cameraPos.xyz +
			u_editorGridRight.xyz * input.v_ndc.x +
			u_editorGridUp.xyz * input.v_ndc.y;
		ray_direction = u_editorGridForward.xyz;
	}
	else
	{
		// any two distinct depths stay on the same perspective view ray
		float4 unprojected_near =
			mul(u_editorInvViewProj, float4(input.v_ndc, -1.0, 1.0));
		float4 unprojected_far =
			mul(u_editorInvViewProj, float4(input.v_ndc, 1.0, 1.0));

		float3 point_near = unprojected_near.xyz / unprojected_near.w;
		float3 point_far = unprojected_far.xyz / unprojected_far.w;
		ray_origin = u_cameraPos.xyz;
		ray_direction = normalize(point_far - point_near);
	}

	float plane_origin = ray_origin.y;
	float plane_direction = ray_direction.y;
	if (grid_plane == 1)
	{
		plane_origin = ray_origin.z;
		plane_direction = ray_direction.z;
	}
	else if (grid_plane == 2)
	{
		plane_origin = ray_origin.x;
		plane_direction = ray_direction.x;
	}

	// parallel or behind the camera means no grid pixel
	if (abs(plane_direction) < 1e-6)
		discard;

	float ray_length = -plane_origin / plane_direction;
	if (ray_length <= 0.0)
		discard;

	float3 world = ray_origin + ray_direction * ray_length;

	// quadratic distance fade to the horizon (grazing rays report huge
	// lengths, so the grid dissolves instead of moiré-ing at the horizon)
	float fade = 1.0 - saturate(ray_length / kFadeDistance);
	fade *= fade;

	float2 grid_coordinates = world.xz;
	float3 first_axis_color = kAxisXColor;
	float3 second_axis_color = kAxisZColor;
	if (grid_plane == 1)
	{
		grid_coordinates = world.xy;
		second_axis_color = float3(0.28, 0.78, 0.32);
	}
	else if (grid_plane == 2)
	{
		grid_coordinates = world.zy;
		first_axis_color = kAxisZColor;
		second_axis_color = float3(0.28, 0.78, 0.32);
	}

	float cell = grid_coverage(grid_coordinates);
	float major = grid_coverage(grid_coordinates / kMajorLineEvery);
	float first_axis = axis_coverage(grid_coordinates.y);
	float second_axis = axis_coverage(grid_coordinates.x);

	// layering: cells, then majors over them, then the axes on top
	float3 color = kCellColor;
	float alpha = cell * kCellAlpha;

	color = lerp(color, kMajorColor, major);
	alpha = max(alpha, major * kMajorAlpha);

	color = lerp(color, first_axis_color, first_axis);
	alpha = max(alpha, first_axis * kAxisAlpha);

	color = lerp(color, second_axis_color, second_axis);
	alpha = max(alpha, second_axis * kAxisAlpha);

	alpha *= fade;
	if (alpha <= 0.0)
		discard;

	return float4(color, alpha);
}
