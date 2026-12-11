#pragma once

#include "../../zircon_render_graph_pass_editor.h"

namespace no_streaming
{
	class zircon_render_graph_pass_editor_imgui_bgfx
		: public zircon_render_graph_pass_editor_bgfx
	{
	public:
		zircon_render_graph_pass_editor_imgui_bgfx();
		~zircon_render_graph_pass_editor_imgui_bgfx(void);

		void OnCreateResources(KUN_KOTEK KUN_CORE ktkMainManager* p_manager_main,
			KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_manager_resource)
			override;

		void OnUpdate(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

		void OnRender(
			const KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_previous_pass, KUN_KOTEK KUN_KTK uint32_t my_id_in_queue) override;

	private:
		/// task Z18 (batch 1): the icon-font merge table was the file-scope
		/// static array s_fontRangeMerge — it is read-only per-pass config,
		/// so it lives as a const member initialized by the constructor (no
		/// static storage duration, zircon rule §2.1a)
		struct FontRangeMerge
		{
			const void* data;
			size_t size;
			ImWchar ranges[3];
		};

		KUN_KOTEK KUN_CORE ktkIImguiWrapper* m_p_imgui_wrapper;

		bgfx::ProgramHandle m_program;
		bgfx::ProgramHandle m_programImage;
		bgfx::VertexLayout m_layout;
		bgfx::UniformHandle m_imageLodEnabled;
		bgfx::UniformHandle m_tex;
		bgfx::TextureHandle m_texture;
		ImFont* m_font[2];
		int64_t m_last;
		int32_t m_lastScroll;
		// resolved imgui.ini location (data_user/sdk/settings) — persistent
		// storage for io.IniFilename, which imgui reads at load/save time
		KUN_KOTEK static_cstring_t<KOTEK_DEF_MAXIMUM_OS_PATH_LENGTH>
			m_imgui_ini_path;

		// icon-font merge table (was the file-scope s_fontRangeMerge, task
		// Z18 batch 1) — read-only after construction, hence const
		const FontRangeMerge m_font_range_merge[2];
	};
}