#pragma once

// Backend-free interleaved model vertex: position + normal + packed ABGR
// color. bgfx declares UBYTE4-normalized color; Sokol uses the same layout
// with SG_VERTEXFORMAT_UBYTE4N. Keep this POD free of backend headers.
struct zircon_model_static_vertex_t
{
	float m_position[3];
	float m_normal[3];
	KUN_KOTEK uint32_t m_color_abgr;
};
