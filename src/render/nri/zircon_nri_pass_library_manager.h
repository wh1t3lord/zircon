#pragma once

#include <kotek.core.api/include/kotek_api.h>

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	#include <kotek.core.containers.dll/include/kotek_std_alias_dll.h>
	#include <kotek.core.containers.multithreading.thread/include/kotek_std_alias_thread.h>
	#include <kotek.core.containers.multithreading.atomic/include/kotek_std_alias_atomic.h>
#endif

/// The NRI pass library has the same ownership contract as the bgfx one:
/// creation, initialization and destruction execute in the originating
/// module, and every pass dies before its library is unloaded.
using zircon_nri_pass_get_count_pfn_t = unsigned (*)(void);
using zircon_nri_pass_get_name_pfn_t = const char* (*)(unsigned);
using zircon_nri_pass_create_pfn_t =
	KUN_KOTEK KUN_CORE ktkIRenderFramePass* (*)(const char*);
using zircon_nri_pass_initialize_pfn_t = void (*)(
	KUN_KOTEK KUN_CORE ktkIRenderFramePass*,
	KUN_KOTEK KUN_CORE ktkMainManager*);
using zircon_nri_pass_destroy_pfn_t =
	void (*)(KUN_KOTEK KUN_CORE ktkIRenderFramePass*);

#define ZIRCON_DEF_NRI_PASS_LIBRARY_SHARED_FILE_PATH \
	"passes/zircon.render.passes.nri.dll"
#define ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH 128
#define ZIRCON_DEF_NRI_PASS_LIBRARY_WATCHER_POLL_INTERVAL_MS 500
#define ZIRCON_DEF_NRI_PASS_LIBRARY_WATCHER_STABLE_READS_REQUIRED 2

class zircon_nri_pass_library_manager
{
public:
	zircon_nri_pass_library_manager(void) = default;
	~zircon_nri_pass_library_manager(void) = default;

	void Initialize(bool prefer_shared_library,
		zircon_nri_pass_get_count_pfn_t p_static_get_count,
		zircon_nri_pass_get_name_pfn_t p_static_get_name,
		zircon_nri_pass_create_pfn_t p_static_create,
		zircon_nri_pass_initialize_pfn_t p_static_initialize,
		zircon_nri_pass_destroy_pfn_t p_static_destroy) noexcept;
	void Shutdown(void) noexcept;

	KUN_KOTEK KUN_CORE ktkIRenderFramePass* Create(
		const char* p_name,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) noexcept;
	void Destroy(KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass) noexcept;

	unsigned Get_Count(void) const noexcept;
	const char* Get_Name(unsigned index) const noexcept;
	bool is_shared_library_active(void) const noexcept;

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	void request_reload(void) noexcept;
	bool is_reload_requested(void) const noexcept;
	bool prepare_reload_candidate(void) noexcept;
	void commit_reload_candidate(void) noexcept;
	void finish_reload(void) noexcept;
#endif

private:
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	struct library_api_t
	{
		KUN_KOTEK dll::shared_library library;
		zircon_nri_pass_get_count_pfn_t p_get_count{};
		zircon_nri_pass_get_name_pfn_t p_get_name{};
		zircon_nri_pass_create_pfn_t p_create{};
		zircon_nri_pass_initialize_pfn_t p_initialize{};
		zircon_nri_pass_destroy_pfn_t p_destroy{};
	};

	bool load_shadow(library_api_t& out_api,
		KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& shadow_path,
		unsigned shadow_counter) noexcept;
	void unload(library_api_t& api,
		KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& shadow_path) noexcept;
	void watch_pass_library_file(void) noexcept;

	library_api_t m_active;
	library_api_t m_candidate;
	KUN_KOTEK dll::shared_library m_replaced_library;
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>
		m_active_shadow_path;
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>
		m_candidate_shadow_path;
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>
		m_replaced_shadow_path;
	unsigned m_shadow_counter{};
	unsigned m_passes_created_via_library{};
	unsigned m_passes_destroyed_via_library{};
	KUN_KOTEK mt::thread_t m_watcher_thread;
	KUN_KOTEK mt::atomic_t<bool> m_watcher_stop{};
	KUN_KOTEK mt::atomic_t<bool> m_reload_requested{};
	KUN_KOTEK uint64_t m_watcher_last_write_time{};
	KUN_KOTEK uint64_t m_watcher_last_file_size{};
	KUN_KOTEK uint64_t m_watcher_accepted_write_time{};
	KUN_KOTEK uint64_t m_watcher_accepted_file_size{};
	unsigned m_watcher_stable_reads{};
	bool m_watcher_have_last{};
	bool m_watcher_have_accepted{};
	bool m_is_file_watcher_active{};
#endif

	zircon_nri_pass_get_count_pfn_t m_p_static_get_count{};
	zircon_nri_pass_get_name_pfn_t m_p_static_get_name{};
	zircon_nri_pass_create_pfn_t m_p_static_create{};
	zircon_nri_pass_initialize_pfn_t m_p_static_initialize{};
	zircon_nri_pass_destroy_pfn_t m_p_static_destroy{};
	bool m_is_shared_library_active{};
};
