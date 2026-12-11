#include "zircon_render_graph_pass_editor_present.h"
#include "zircon_render_editor_viewport.h"

namespace no_streaming
{
	zircon_render_graph_pass_editor_present_bgfx::
		zircon_render_graph_pass_editor_present_bgfx(void)
	{
	}

	zircon_render_graph_pass_editor_present_bgfx::
		~zircon_render_graph_pass_editor_present_bgfx(void)
	{
	}

	void zircon_render_graph_pass_editor_present_bgfx::OnCreateResources(
		KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
	{
	}

	void zircon_render_graph_pass_editor_present_bgfx::OnUpdate(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
	}

	void zircon_render_graph_pass_editor_present_bgfx::OnRender(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
		bgfx::ViewId pass_id = static_cast<bgfx::ViewId>(zircon_editor_view_id(my_id_in_queue, 0));

		bgfx::touch(pass_id);
		bgfx::setViewClear(pass_id, BGFX_CLEAR_COLOR);
		bgfx::setViewRect(pass_id, 0, 0, bgfx::BackbufferRatio::Equal);
	}
} // namespace no_streaming
