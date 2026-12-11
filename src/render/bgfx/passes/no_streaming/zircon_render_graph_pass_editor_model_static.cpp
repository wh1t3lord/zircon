#include "zircon_render_graph_pass_editor_model_static.h"
#include <kotek.render.bgfx/include/kotek_render_resource_manager.h>
#include <kotek.render.bgfx/include/kotek_render_geometry_manager.h>
#include <kotek.render.bgfx/include/kotek_render_shader_manager.h>

#include "../../../../ecs/zircon_factory.h"
#include "../../../../world/zircon_world.h"
#include "../../../../editor/session/zircon_session_editor.h"
#include "../../../../editor/session/zircon_session_editor_manager.h"

namespace no_streaming
{
	zircon_render_graph_pass_editor_model_static_bgfx::
		zircon_render_graph_pass_editor_model_static_bgfx() :
		zircon_render_graph_pass_editor_bgfx(), m_p_manager_render_resource{}
	{
	}

	zircon_render_graph_pass_editor_model_static_bgfx::
		~zircon_render_graph_pass_editor_model_static_bgfx()
	{
	}

	void zircon_render_graph_pass_editor_model_static_bgfx::OnCreateResources(
		KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
	{
	}

	void zircon_render_graph_pass_editor_model_static_bgfx::OnDestroyResources()
	{
	}

	void zircon_render_graph_pass_editor_model_static_bgfx::OnUpdate(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
	}

	void zircon_render_graph_pass_editor_model_static_bgfx::OnRender(
		const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
	{
	}

} // namespace no_streaming