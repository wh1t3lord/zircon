#pragma once

#include "zircon_render_graph_pass_present_nri.h"

namespace no_streaming
{
	constexpr const char* kZircon_RenderGraphPassEditorPresentNri_Name =
		"no_streaming::zircon_render_graph_pass_editor_present_nri";

	/// The editor clear is a distinct registry entry so editor and game
	/// pass sets can evolve independently; recording stays shared.
	class zircon_render_graph_pass_editor_present_nri
		: public zircon_render_graph_pass_present_nri
	{
	public:
		const char* Get_Name(void) const noexcept override
		{
			return kZircon_RenderGraphPassEditorPresentNri_Name;
		}
	};
}
