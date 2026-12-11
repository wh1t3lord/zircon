#pragma once

#include <kotek.render.shared.bgfx/include/kotek_render_graph_simplified_render_pass.h>

class zircon_session_game_manager;

class zircon_render_graph_pass_bgfx
	: public KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass
{
public:
	zircon_render_graph_pass_bgfx();
	~zircon_render_graph_pass_bgfx();

	virtual void OnRegisterManagers(
		zircon_session_game_manager* p_manager_session_game) noexcept;

protected:
	zircon_session_game_manager* m_p_manager_session_game;
};