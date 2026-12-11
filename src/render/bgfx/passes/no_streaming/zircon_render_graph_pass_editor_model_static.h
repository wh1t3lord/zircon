#pragma once

#include "../../zircon_render_graph_pass_editor.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_RENDER
KOTEK_BEGIN_NAMESPACE_RENDER_BGFX

class ktkRenderResourceManager;
class ktkRenderGeometryManager;
class ktkRenderShaderManager;

KOTEK_END_NAMESPACE_RENDER_BGFX
KOTEK_END_NAMESPACE_RENDER
KOTEK_END_NAMESPACE_KOTEK

class zircon_factory;

namespace no_streaming
{
	class zircon_render_graph_pass_editor_model_static_bgfx
		: public zircon_render_graph_pass_editor_bgfx
	{
	public:
		zircon_render_graph_pass_editor_model_static_bgfx();
		~zircon_render_graph_pass_editor_model_static_bgfx();

		void OnCreateResources(KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
			KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
			override;
		void OnDestroyResources() override;
		void OnUpdate(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

		void OnRender(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

	private:
 

	private:
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderResourceManager*
			m_p_manager_render_resource;
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderGeometryManager*
			m_p_manager_render_geometry;
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderShaderManager* m_p_manager_render_shader;
	};
}