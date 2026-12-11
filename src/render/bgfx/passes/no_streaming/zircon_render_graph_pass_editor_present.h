#pragma once

#include "../../zircon_render_graph_pass_editor.h"

namespace no_streaming
{
	class zircon_render_graph_pass_editor_present_bgfx
		: public zircon_render_graph_pass_editor_bgfx
	{
	public:
		zircon_render_graph_pass_editor_present_bgfx(void);
		~zircon_render_graph_pass_editor_present_bgfx(void);

		void OnCreateResources(KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
			KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
			override;
		void OnUpdate(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;
		void OnRender(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;
	};
}