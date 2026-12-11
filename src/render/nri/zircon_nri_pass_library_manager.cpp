#include "zircon_nri_pass_library_manager.h"

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
namespace
{
	void* zircon_nri_load_library(const char* p_path) noexcept
	{
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		return reinterpret_cast<void*>(LoadLibraryA(p_path));
#else
		(void)p_path;
		return nullptr;
#endif
	}

	void* zircon_nri_get_export(void* p_library, const char* p_name) noexcept
	{
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		return p_library ? reinterpret_cast<void*>(GetProcAddress(
			reinterpret_cast<HMODULE>(p_library), p_name)) : nullptr;
#else
		(void)p_library;
		(void)p_name;
		return nullptr;
#endif
	}

	bool zircon_nri_read_file_state(KUN_KOTEK uint64_t& out_write_time,
		KUN_KOTEK uint64_t& out_size) noexcept
	{
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		WIN32_FILE_ATTRIBUTE_DATA data;
		if (!GetFileAttributesExA(ZIRCON_DEF_NRI_PASS_LIBRARY_SHARED_FILE_PATH,
			GetFileExInfoStandard, &data))
		{
			return false;
		}

		out_write_time =
			(static_cast<KUN_KOTEK uint64_t>(data.ftLastWriteTime.dwHighDateTime)
				<< 32) |
			data.ftLastWriteTime.dwLowDateTime;
		out_size =
			(static_cast<KUN_KOTEK uint64_t>(data.nFileSizeHigh) << 32) |
			data.nFileSizeLow;
		return true;
#else
		(void)out_write_time;
		(void)out_size;
		return false;
#endif
	}

	void zircon_nri_append_unsigned(KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& path,
		unsigned value) noexcept
	{
		KUN_KOTEK array_t<char, 10> digits{};
		KUN_KOTEK uint8_t count = 0;
		do
		{
			digits[count] = static_cast<char>('0' + (value % 10));
			value /= 10;
			++count;
		} while (value != 0);

		while (count > 0)
		{
			--count;
			path.push_back(digits[count]);
		}
	}

	void zircon_nri_build_shadow_path(unsigned counter,
		KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& out_path) noexcept
	{
		out_path = "passes/.shadow_nri_";
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		zircon_nri_append_unsigned(
			out_path, static_cast<unsigned>(GetCurrentProcessId()));
#else
		out_path.push_back('0');
#endif
		out_path.push_back('_');
		zircon_nri_append_unsigned(out_path, counter);
		out_path += ".dll";
	}

	void zircon_nri_delete_file(const char* p_path) noexcept
	{
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		if (p_path && p_path[0] != '\0')
			DeleteFileA(p_path);
#else
		(void)p_path;
#endif
	}

	void zircon_nri_sweep_stale_shadows(void) noexcept
	{
#ifdef KOTEK_USE_PLATFORM_WINDOWS
		WIN32_FIND_DATAA find_data;
		HANDLE h_search = FindFirstFileA("passes/.shadow_nri_*.dll", &find_data);
		if (h_search == INVALID_HANDLE_VALUE)
			return;

		do
		{
			if ((find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
			{
				KUN_KOTEK static_cstring_t<
					ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>
					path("passes/");
				path += find_data.cFileName;
				DeleteFileA(path.c_str());
			}
		} while (FindNextFileA(h_search, &find_data) != 0);

		FindClose(h_search);
#endif
	}
}
#endif

void zircon_nri_pass_library_manager::Initialize(bool prefer_shared_library,
	zircon_nri_pass_get_count_pfn_t p_static_get_count,
	zircon_nri_pass_get_name_pfn_t p_static_get_name,
	zircon_nri_pass_create_pfn_t p_static_create,
	zircon_nri_pass_initialize_pfn_t p_static_initialize,
	zircon_nri_pass_destroy_pfn_t p_static_destroy) noexcept
{
	KOTEK_ASSERT(p_static_get_count && p_static_get_name && p_static_create &&
		p_static_initialize && p_static_destroy,
		"the five static NRI pass-library entries must be valid");

	this->m_p_static_get_count = p_static_get_count;
	this->m_p_static_get_name = p_static_get_name;
	this->m_p_static_create = p_static_create;
	this->m_p_static_initialize = p_static_initialize;
	this->m_p_static_destroy = p_static_destroy;

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (prefer_shared_library)
	{
		zircon_nri_sweep_stale_shadows();
		this->m_shadow_counter = 1;
		this->m_is_shared_library_active =
			this->load_shadow(this->m_active, this->m_active_shadow_path,
				this->m_shadow_counter);

		if (this->m_is_shared_library_active)
		{
			KOTEK_MESSAGE("[nri passlib]: loaded '{}' (shadow of '{}')",
				this->m_active_shadow_path.c_str(),
				ZIRCON_DEF_NRI_PASS_LIBRARY_SHARED_FILE_PATH);
		}
		else
		{
			KOTEK_MESSAGE_WARNING(
				"[nri passlib]: shared library unavailable; using static passes");
		}

		this->m_watcher_stop.store(false);
		this->m_reload_requested.store(false);
		this->m_watcher_thread = KUN_KOTEK mt::thread_t(
			&zircon_nri_pass_library_manager::watch_pass_library_file, this);
		this->m_is_file_watcher_active = true;
		KOTEK_MESSAGE("[nri passlib]: watching '{}' for changes",
			ZIRCON_DEF_NRI_PASS_LIBRARY_SHARED_FILE_PATH);
	}
#else
	if (prefer_shared_library)
	{
		KOTEK_MESSAGE_WARNING(
			"[nri passlib]: graphics development was requested in a static-pass build");
	}
#endif
}

void zircon_nri_pass_library_manager::Shutdown(void) noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (this->m_watcher_thread.joinable())
	{
		this->m_watcher_stop.store(true);
		this->m_watcher_thread.join();
	}
	this->m_is_file_watcher_active = false;

	if (this->m_candidate.library.p_lib)
		this->unload(this->m_candidate, this->m_candidate_shadow_path);
	if (this->m_replaced_library.p_lib)
	{
		this->m_replaced_library.unload();
		zircon_nri_delete_file(this->m_replaced_shadow_path.c_str());
		this->m_replaced_shadow_path.clear();
	}
	if (this->m_active.library.p_lib)
	{
		KOTEK_ASSERT(this->m_passes_created_via_library ==
			this->m_passes_destroyed_via_library,
			"NRI passes outlive their library (created {}, destroyed {})",
			this->m_passes_created_via_library,
			this->m_passes_destroyed_via_library);
		this->unload(this->m_active, this->m_active_shadow_path);
	}
#endif
	this->m_is_shared_library_active = false;
}

KUN_KOTEK KUN_CORE ktkIRenderFramePass* zircon_nri_pass_library_manager::Create(
	const char* p_name, KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) noexcept
{
	if (!p_name)
		return nullptr;

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (this->m_is_shared_library_active)
	{
		KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass =
			this->m_active.p_create(p_name);
		if (p_pass)
		{
			this->m_active.p_initialize(p_pass, p_main_manager);
			++this->m_passes_created_via_library;
		}
		return p_pass;
	}
#endif

	if (!this->m_p_static_create || !this->m_p_static_initialize)
		return nullptr;

	KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass =
		this->m_p_static_create(p_name);
	if (p_pass)
		this->m_p_static_initialize(p_pass, p_main_manager);
	return p_pass;
}

void zircon_nri_pass_library_manager::Destroy(
	KUN_KOTEK KUN_CORE ktkIRenderFramePass* p_pass) noexcept
{
	if (!p_pass)
		return;

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (this->m_is_shared_library_active)
	{
		this->m_active.p_destroy(p_pass);
		++this->m_passes_destroyed_via_library;
		return;
	}
#endif
	if (this->m_p_static_destroy)
		this->m_p_static_destroy(p_pass);
}

unsigned zircon_nri_pass_library_manager::Get_Count(void) const noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (this->m_is_shared_library_active)
		return this->m_active.p_get_count();
#endif
	return this->m_p_static_get_count ? this->m_p_static_get_count() : 0;
}

const char* zircon_nri_pass_library_manager::Get_Name(unsigned index) const noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	if (this->m_is_shared_library_active)
		return this->m_active.p_get_name(index);
#endif
	return this->m_p_static_get_name ? this->m_p_static_get_name(index) : nullptr;
}

bool zircon_nri_pass_library_manager::is_shared_library_active(void) const noexcept
{
	return this->m_is_shared_library_active;
}

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
bool zircon_nri_pass_library_manager::load_shadow(library_api_t& out_api,
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& shadow_path,
	unsigned shadow_counter) noexcept
{
	zircon_nri_build_shadow_path(shadow_counter, shadow_path);
#ifdef KOTEK_USE_PLATFORM_WINDOWS
	if (CopyFileA(ZIRCON_DEF_NRI_PASS_LIBRARY_SHARED_FILE_PATH,
		shadow_path.c_str(), FALSE) == 0)
	{
		KOTEK_MESSAGE_WARNING(
			"[nri passlib]: copy failed (GetLastError={}); keeping current passes",
			GetLastError());
		shadow_path.clear();
		return false;
	}
#endif

	out_api.library.p_lib = zircon_nri_load_library(shadow_path.c_str());
	if (!out_api.library.p_lib)
	{
		zircon_nri_delete_file(shadow_path.c_str());
		shadow_path.clear();
		return false;
	}

	out_api.p_get_count = reinterpret_cast<zircon_nri_pass_get_count_pfn_t>(
		zircon_nri_get_export(out_api.library.p_lib, "zircon_nri_passlib_get_count"));
	out_api.p_get_name = reinterpret_cast<zircon_nri_pass_get_name_pfn_t>(
		zircon_nri_get_export(out_api.library.p_lib, "zircon_nri_passlib_get_name"));
	out_api.p_create = reinterpret_cast<zircon_nri_pass_create_pfn_t>(
		zircon_nri_get_export(out_api.library.p_lib, "zircon_nri_passlib_create"));
	out_api.p_initialize = reinterpret_cast<zircon_nri_pass_initialize_pfn_t>(
		zircon_nri_get_export(out_api.library.p_lib, "zircon_nri_passlib_initialize"));
	out_api.p_destroy = reinterpret_cast<zircon_nri_pass_destroy_pfn_t>(
		zircon_nri_get_export(out_api.library.p_lib, "zircon_nri_passlib_destroy"));

	if (!out_api.p_get_count || !out_api.p_get_name || !out_api.p_create ||
		!out_api.p_initialize || !out_api.p_destroy)
	{
		KOTEK_MESSAGE_WARNING(
			"[nri passlib]: one or more of the five exports is missing");
		this->unload(out_api, shadow_path);
		return false;
	}
	return true;
}

void zircon_nri_pass_library_manager::unload(library_api_t& api,
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_NRI_PASS_LIBRARY_SHADOW_PATH_MAX_LENGTH>& shadow_path) noexcept
{
	if (api.library.p_lib)
		api.library.unload();
	api.p_get_count = nullptr;
	api.p_get_name = nullptr;
	api.p_create = nullptr;
	api.p_initialize = nullptr;
	api.p_destroy = nullptr;
	zircon_nri_delete_file(shadow_path.c_str());
	shadow_path.clear();
}

void zircon_nri_pass_library_manager::request_reload(void) noexcept
{
	if (this->m_is_file_watcher_active)
		this->m_reload_requested.store(true);
}

bool zircon_nri_pass_library_manager::is_reload_requested(void) const noexcept
{
	return this->m_reload_requested.load();
}

bool zircon_nri_pass_library_manager::prepare_reload_candidate(void) noexcept
{
	++this->m_shadow_counter;
	const bool loaded = this->load_shadow(this->m_candidate,
		this->m_candidate_shadow_path, this->m_shadow_counter);
	if (!loaded)
		this->m_reload_requested.store(false);
	return loaded;
}

void zircon_nri_pass_library_manager::commit_reload_candidate(void) noexcept
{
	KOTEK_ASSERT(this->m_candidate.library.p_lib,
		"commit requires a loaded NRI candidate");
	this->m_replaced_library = static_cast<KUN_KOTEK dll::shared_library&&>(
		this->m_active.library);
	this->m_replaced_shadow_path = this->m_active_shadow_path;
	this->m_active = static_cast<library_api_t&&>(this->m_candidate);
	this->m_active_shadow_path = this->m_candidate_shadow_path;
	this->m_candidate_shadow_path.clear();
	this->m_is_shared_library_active = true;
}

void zircon_nri_pass_library_manager::finish_reload(void) noexcept
{
	if (this->m_replaced_library.p_lib)
		this->m_replaced_library.unload();
	zircon_nri_delete_file(this->m_replaced_shadow_path.c_str());
	this->m_replaced_shadow_path.clear();
	this->m_reload_requested.store(false);
}

void zircon_nri_pass_library_manager::watch_pass_library_file(void) noexcept
{
	this->m_watcher_have_last = zircon_nri_read_file_state(
		this->m_watcher_last_write_time, this->m_watcher_last_file_size);
	this->m_watcher_accepted_write_time = this->m_watcher_last_write_time;
	this->m_watcher_accepted_file_size = this->m_watcher_last_file_size;
	this->m_watcher_have_accepted = this->m_watcher_have_last;

	while (!this->m_watcher_stop.load())
	{
		KUN_KOTEK mt::this_thread::sleep_for(KUN_KOTEK chrono::milliseconds(
			ZIRCON_DEF_NRI_PASS_LIBRARY_WATCHER_POLL_INTERVAL_MS));

		KUN_KOTEK uint64_t write_time = 0;
		KUN_KOTEK uint64_t file_size = 0;
		const bool have_current = zircon_nri_read_file_state(write_time, file_size);
		if (!have_current)
		{
			this->m_watcher_stable_reads = 0;
			this->m_watcher_have_last = false;
			continue;
		}

		if (!this->m_watcher_have_last ||
			write_time != this->m_watcher_last_write_time ||
			file_size != this->m_watcher_last_file_size)
		{
			this->m_watcher_last_write_time = write_time;
			this->m_watcher_last_file_size = file_size;
			this->m_watcher_have_last = true;
			this->m_watcher_stable_reads = 1;
			continue;
		}

		if (this->m_watcher_stable_reads <
			ZIRCON_DEF_NRI_PASS_LIBRARY_WATCHER_STABLE_READS_REQUIRED)
			++this->m_watcher_stable_reads;

		if (this->m_watcher_stable_reads >=
				ZIRCON_DEF_NRI_PASS_LIBRARY_WATCHER_STABLE_READS_REQUIRED &&
			(!this->m_watcher_have_accepted ||
				write_time != this->m_watcher_accepted_write_time ||
				file_size != this->m_watcher_accepted_file_size))
		{
			this->m_watcher_accepted_write_time = write_time;
			this->m_watcher_accepted_file_size = file_size;
			this->m_watcher_have_accepted = true;
			this->m_reload_requested.store(true);
		}
	}
}
#endif
