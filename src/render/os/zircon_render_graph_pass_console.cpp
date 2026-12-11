#include "zircon_render_graph_pass_console.h"

zircon_render_graph_pass_console::zircon_render_graph_pass_console(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager, KUN_KOTEK KUN_CORE ktkWindowConsole* p_console) :
	m_p_main_manager{p_main_manager}, m_p_console{p_console}
{
}

zircon_render_graph_pass_console::~zircon_render_graph_pass_console()
{
}

void zircon_render_graph_pass_console::OnCreateResources(
	KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
	KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
{
}

void zircon_render_graph_pass_console::OnUpdate(
	const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
		p_previous_pass,
	KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
{
	if (this->m_p_console)
	{
		this->m_p_console->Update();
	}
}

void zircon_render_graph_pass_console::OnRender(
	const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
		p_previous_pass,
	KUN_KOTEK KUN_KTK uint32_t my_id_in_queue)
{
}
