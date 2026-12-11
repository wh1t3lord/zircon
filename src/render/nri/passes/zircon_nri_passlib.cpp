#include "zircon_nri_passlib.h"

namespace
{
	using create_pfn_t = KUN_KOTEK KUN_CORE ktkIRenderFramePass* (*)(void);

	template<typename T>
	KUN_KOTEK KUN_CORE ktkIRenderFramePass* create_pass(void)
	{
		return new T();
	}

	struct pass_entry_t
	{
		const char* p_name;
		create_pfn_t p_create;
	};

	constexpr pass_entry_t k_passes[] = {
		{no_streaming::kZircon_RenderGraphPassPresentNri_Name,
			&create_pass<no_streaming::zircon_render_graph_pass_present_nri>},
		{no_streaming::kZircon_RenderGraphPassMeshletClusterNri_Name,
			&create_pass<no_streaming::zircon_render_graph_pass_meshlet_cluster_nri>},
		{no_streaming::kZircon_RenderGraphPassEditorPresentNri_Name,
			&create_pass<no_streaming::zircon_render_graph_pass_editor_present_nri>},
		{no_streaming::kZircon_RenderGraphPassEditorModelStaticNri_Name,
			&create_pass<no_streaming::zircon_render_graph_pass_editor_model_static_nri>}
	};

	bool names_equal(const char* p_left, const char* p_right) noexcept
	{
		if (!p_left || !p_right)
			return false;
		while (*p_left && (*p_left == *p_right))
		{
			++p_left;
			++p_right;
		}
		return *p_left == *p_right;
	}
}

extern "C"
{
	unsigned zircon_nri_passlib_get_count(void)
	{
		return static_cast<unsigned>(sizeof(k_passes) / sizeof(k_passes[0]));
	}

	const char* zircon_nri_passlib_get_name(unsigned index)
	{
		return index < zircon_nri_passlib_get_count() ? k_passes[index].p_name : nullptr;
	}

	KUN_KOTEK KUN_CORE ktkIRenderFramePass* zircon_nri_passlib_create(
		const char* p_pass_name)
	{
		for (const auto& entry : k_passes)
		{
			if (names_equal(p_pass_name, entry.p_name))
				return entry.p_create();
		}
		return nullptr;
	}

	void zircon_nri_passlib_initialize(
		KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
	{
		if (!p_pass)
			return;

		zircon_render_graph_pass_nri* p_nri_pass =
			dynamic_cast<zircon_render_graph_pass_nri*>(p_pass);
		if (p_nri_pass)
			p_nri_pass->Initialize_Nri(p_main_manager);
		else
			KOTEK_MESSAGE_ERROR("NRI pass '{}' has no NRI lifecycle hook",
				p_pass->Get_Name());
	}

	void zircon_nri_passlib_destroy(
		KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass)
	{
		delete p_pass;
	}
}
