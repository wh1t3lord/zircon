#pragma once

#include "zircon_render_graph_pass_meshlet_cluster_nri.h"

namespace no_streaming
{
	constexpr const char* kZircon_RenderGraphPassEditorModelStaticNri_Name =
		"no_streaming::zircon_render_graph_pass_editor_model_static_nri";

	/// Real editor geometry: the same GPU-culled indexed draw as the game
	/// path, registered separately for independent editor pass-set edits.
	class zircon_render_graph_pass_editor_model_static_nri
		: public zircon_render_graph_pass_meshlet_cluster_nri
	{
	public:
		const char* Get_Name(void) const noexcept override
		{
			return kZircon_RenderGraphPassEditorModelStaticNri_Name;
		}
	};
}
