#pragma once

// Legacy pass registry: names and metadata stay identical to the bgfx tables.
// Sokol passes are installed by the executor, not by bgfx's generated factory.

#include <cstring>

static const char* const zircon_render_game_passes_registry[] = {
	"no_streaming::zircon_render_graph_pass_model_static_bgfx",
	"no_streaming::zircon_render_graph_pass_model_static_gpu_driven_bgfx",
	"no_streaming::zircon_render_graph_pass_present_bgfx"
};
static const unsigned zircon_render_game_passes_registry_count = 3;

static const char* const zircon_render_editor_passes_registry[] = {
	"no_streaming::zircon_render_graph_pass_editor_csg_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_gizmo_imguizmo_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_gizmo_own_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_grid_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_imgui_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_model_static_bgfx",
	"no_streaming::zircon_render_graph_pass_editor_present_bgfx"
};
static const unsigned zircon_render_editor_passes_registry_count = 7;

inline unsigned zircon_passlib_get_count(void)
{
	return zircon_render_game_passes_registry_count +
		zircon_render_editor_passes_registry_count;
}

inline const char* zircon_passlib_get_name(unsigned index)
{
	if (index < zircon_render_game_passes_registry_count)
		return zircon_render_game_passes_registry[index];
	index -= zircon_render_game_passes_registry_count;
	return index < zircon_render_editor_passes_registry_count
		? zircon_render_editor_passes_registry[index]
		: nullptr;
}

inline KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
zircon_passlib_create(const char* p_pass_name)
{
	for (unsigned index = 0; index < zircon_passlib_get_count(); ++index)
	{
		const char* p_registered = zircon_passlib_get_name(index);
		if (p_registered && p_pass_name &&
			strcmp(p_registered, p_pass_name) == 0)
		{
			// Metadata-only placeholder. It is never dereferenced by the legacy
			// graph; real Sokol pass objects are owned by the Sokol executor.
			return reinterpret_cast<KUN_KOTEK KUN_RENDER bgfx::
				ktkRenderGraphSimplifiedRenderPass*>(static_cast<uintptr_t>(1));
		}
	}
	return nullptr;
}

inline void zircon_passlib_destroy(
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*)
{
}
