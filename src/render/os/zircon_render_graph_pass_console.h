#pragma once

#include <kotek.render.shared.bgfx/include/kotek_render_graph_simplified_render_pass.h>

class zircon_render_graph_pass_console : public KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass
{
public:
	zircon_render_graph_pass_console(
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager, KUN_KOTEK KUN_CORE ktkWindowConsole* p_console);
	~zircon_render_graph_pass_console();

	void OnCreateResources(KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource) override;

	void OnUpdate(const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

	void OnRender(const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
			p_previous_pass,
		KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

private:
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	KUN_KOTEK KUN_CORE ktkWindowConsole* m_p_console;
};