#pragma once

// One call-site contract for backend shader data. D3D11 receives DXBC bytes;
// GLCORE33 receives the same pointer as a null-terminated GLSL source string.
struct zircon_sokol_shader_payload_t
{
	const void* m_data;
	KUN_KOTEK uint32_t m_size;
};
