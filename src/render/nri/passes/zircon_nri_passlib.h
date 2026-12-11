#pragma once

#include <kotek.core.api/include/kotek_api.h>

#include "no_streaming/zircon_render_graph_pass_meshlet_cluster_nri.h"
#include "no_streaming/zircon_render_graph_pass_present_nri.h"
#include "no_streaming/zircon_render_graph_pass_editor_model_static_nri.h"
#include "no_streaming/zircon_render_graph_pass_editor_present_nri.h"
#include "zircon_render_graph_pass_nri.h"

/// Stable C ABI of the static and hot-swappable NRI pass libraries.
/// Creation, initialization and destruction all execute in the originating
/// module; callers destroy every pass before unloading it.
#ifdef ZIRCON_NRI_PASSLIB_SHARED
	#define ZIRCON_NRI_PASSLIB_EXPORT __declspec(dllexport)
#else
	#define ZIRCON_NRI_PASSLIB_EXPORT
#endif

#define ZIRCON_DEF_NRI_PASSLIB_REGISTRY_MAX_COUNT 8

constexpr const char* kZircon_NriPasslib_DefaultGamePasses =
	"no_streaming::zircon_render_graph_pass_present_nri,"
	"no_streaming::zircon_render_graph_pass_meshlet_cluster_nri";
constexpr const char* kZircon_NriPasslib_DefaultEditorPasses =
	"no_streaming::zircon_render_graph_pass_editor_present_nri,"
	"no_streaming::zircon_render_graph_pass_editor_model_static_nri";

extern "C"
{
	ZIRCON_NRI_PASSLIB_EXPORT unsigned zircon_nri_passlib_get_count(void);
	ZIRCON_NRI_PASSLIB_EXPORT const char* zircon_nri_passlib_get_name(
		unsigned index);
	ZIRCON_NRI_PASSLIB_EXPORT KUN_KOTEK KUN_CORE ktkIRenderFramePass*
	zircon_nri_passlib_create(const char* p_pass_name);
	ZIRCON_NRI_PASSLIB_EXPORT void zircon_nri_passlib_initialize(
		KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
	ZIRCON_NRI_PASSLIB_EXPORT void zircon_nri_passlib_destroy(
		KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass);
}
