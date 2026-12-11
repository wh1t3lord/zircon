#include "zircon_render_graph_pass_editor.h"

#include "../../editor/session/zircon_session_editor_manager.h"

zircon_render_graph_pass_editor_bgfx::zircon_render_graph_pass_editor_bgfx() :
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass(),
	m_p_manager_session_editor{}
{
}

zircon_render_graph_pass_editor_bgfx::~zircon_render_graph_pass_editor_bgfx() {}

void zircon_render_graph_pass_editor_bgfx::OnRegisterManagers(
	zircon_session_editor_manager* p_manager_session_editor) noexcept
{
	KOTEK_ASSERT(p_manager_session_editor,
		"you must pass a valid editor session manager!");

	this->m_p_manager_session_editor = p_manager_session_editor;
}

const zircon_editor_modelling_state_t*
zircon_render_graph_pass_editor_bgfx::get_modelling_state(void) const noexcept
{
	if (this->m_p_manager_session_editor == nullptr)
		return nullptr;

	zircon_session_editor* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());

	return p_session && p_session->get_ui_state()
		? &p_session->get_ui_state()->get_modelling_state()
		: nullptr;
}

zircon_editor_modelling_state_t*
zircon_render_graph_pass_editor_bgfx::get_modelling_state(void) noexcept
{
	if (this->m_p_manager_session_editor == nullptr)
		return nullptr;

	zircon_session_editor* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());

	return p_session && p_session->get_ui_state()
		? &p_session->get_ui_state()->get_modelling_state()
		: nullptr;
}
