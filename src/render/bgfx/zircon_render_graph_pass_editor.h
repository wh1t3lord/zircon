#pragma once

#include <kotek.render.shared.bgfx/include/kotek_render_graph_simplified_render_pass.h>

class zircon_session_editor_manager;
struct zircon_editor_modelling_state_t;

class zircon_render_graph_pass_editor_bgfx
	: public KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass
{
public:
	zircon_render_graph_pass_editor_bgfx();
	~zircon_render_graph_pass_editor_bgfx();
	
	virtual void OnRegisterManagers(
		zircon_session_editor_manager* p_manager_session_editor) noexcept;


protected:
	const zircon_editor_modelling_state_t* get_modelling_state(
		void) const noexcept;
	zircon_editor_modelling_state_t* get_modelling_state(void) noexcept;

	zircon_session_editor_manager* m_p_manager_session_editor;
};