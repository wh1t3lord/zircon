#pragma once

#include "zircon_ecs.h"
#include "../core/zircon_defs.h"
#include "../core/zircon_embedded_defaults.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

#define ZIRCON_DEF_RESOURCE_MANAGER_FSTREAMS_POOL 4
#define ZIRCON_DEF_RESOURCE_MANAGER_LOAD_QUEUE_SIZE 32
#define ZIRCON_DEF_RESOURCE_MANAGER_SAVE_QUEUE_SIZE \
	ZIRCON_DEF_RESOURCE_MANAGER_LOAD_QUEUE_SIZE

// note: honestly you should specify exact amount only when you
// know the data set based on real statistic of your pre-release
// data that will be use in game (or any other kinds of
// productions)

#define ZIRCON_DEF_RESOURCE_MANAGER_USE_STATIC_CACHE_RESOURCE_TEXT \
	1

#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_TINY_AMOUNT \
	128
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_SMALL_COUNT \
	64
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MEDIUM_COUNT \
	32
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_BIG_COUNT \
	16
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_LARGE_COUNT \
	8
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_FAT_COUNT \
	4
#define ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MASS_COUNT \
	2

// currently loaded and used by system
#define ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT 128

#define ZIRCON_DEF_RESOURCE_MANAGER_DYNAMIC_RESOURCE_COUNT 16

#define ZIRCON_DEF_RESOURCE_MANAGER_ENABLE_WORKER_THREAD 1

#if ZIRCON_DEF_RESOURCE_MANAGER_ENABLE_WORKER_THREAD == 1
	#define ZIRCON_DEF_RESOURCE_MANAGER_MAX_QUEUE_LOADING_REQUESTS \
		8
	#define ZIRCON_DEF_RESOURCE_MANAGER_STREAM_BUFFER_SIZE 4096
#endif

#ifdef KOTEK_USE_TESTS_RUNTIME
	#define ZIRCON_DEF_UNIT_TEST_RESOURCE_MANAGER 1
#endif

using zircon_resource_id_t = KUN_KOTEK uint16_t;

struct zircon_cache_resource_text_handle
{
	zircon_resource_id_t id = zircon_resource_id_t(-1);
};

class zircon_static_cache_resource_text
{
public:
	KUN_KOTEK KUN_CORE ktkResourceViewText
	add(KUN_KOTEK size_t file_length, unsigned char* p_data)
	{
		KUN_KOTEK KUN_CORE ktkResourceViewText result;

		if (file_length <=
		    ZIRCON_DEF_RESOURCE_TEXT_JSON_TINY_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_SMALL_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_MEDIUM_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_BIG_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_LARGE_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_FAT_FILE_LENGTH)
		{
		}
		else if (file_length <=
		         ZIRCON_DEF_RESOURCE_TEXT_JSON_MASS_FILE_LENGTH)
		{
		}
		else
		{
			KOTEK_ASSERT(
				false,
				"unsupported length of file, you should think "
				"carefully how to prepare data for your "
				"production, should you split it? requested "
				"size to insert to cache is={}",
				file_length
			);
		}

		return result;
	}

private:
#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_TINY_AMOUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_tiny_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_TINY_AMOUNT>
		cache_tiny_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_SMALL_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_small_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_SMALL_COUNT>
		cache_small_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MEDIUM_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_medium_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MEDIUM_COUNT>
		cache_medium_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_BIG_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_big_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_BIG_COUNT>
		cache_big_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_LARGE_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_large_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_LARGE_COUNT>
		cache_large_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_FAT_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_fat_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_FAT_COUNT>
		cache_fat_jsons;
#endif

#if ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MASS_COUNT > \
	0
	KUN_KOTEK static_vector_t<
		zircon_resource_json_mass_t,
		ZIRCON_DEF_RESOURCE_MANAGER_STATIC_CACHE_RESOURCE_TEXT_MASS_COUNT>
		cache_mass_jsons;
#endif
};

enum class eZirconResourceType : KUN_KOTEK KUN_KTK uint8_t
{
	kText,
	kTexture,
	kSound,
	kAnimation3D,
	kAnimation2D,
	kAnimation3DGUI,
	kAnimation2DGUI,
	kMaterial,
	kLevel,
	kUnknown
};

class zircon_resource_manager;

const zircon_resource_id_t _kZirconInvalidResourceID = -1;

struct zircon_resource_desc_t
{
	friend class zircon_resource_manager;

	/// @brief \~english indicates if current resource was
	/// streamed fully or loaded
	bool is_loaded = false;

	/// @brief \~english task Z23 (plan Part B4): the content is the
	/// EMBEDDED DEFAULT, not real file bytes — the dispatcher chain
	/// (data_user/data_game/mounted packs) produced nothing usable for
	/// this resource. is_loaded stays true (the default is valid
	/// content); the editor badges defaulted resources later (recorded
	/// here, not built)
	bool is_default = false;

	eZirconResourceLoadingFlags flags =
		eZirconResourceLoadingFlags::kNone;

	/// @brief use this field to cast to appropriate view struct
	/// according to resource type
	eZirconResourceType type = eZirconResourceType::kUnknown;

#ifdef KOTEK_DEBUG
	KUN_KOTEK static_cstring_t<KOTEK_DEF_MAXIMUM_OS_PATH_LENGTH>
		debug_filename;
#endif

private:
	/// @brief lookupid for cache slot based on type field
	zircon_resource_id_t cache_id = _kZirconInvalidResourceID;
};

struct zircon_view_handle_t
{
	/// @brief \~english resource view reprensetation that was
	/// allocated using memory from own
	/// zircon_resource_desc_t::_view_storage field using
	/// placement new as allocation policy
	/// for reading only operations you can do nothing in terms
	/// of syncronization access but for writing operations you
	/// should syncronize since we expect that you use access to
	/// data in thread safety approach like separated threads
	/// and you access to different resources types based on
	/// different threads like render thread accesses rendering
	/// resource types and like simulation thread accesses more
	/// general data than 'graphics' otherwise writing
	/// operations use only through resource manager so the
	/// general tendency to reduce different thread accesses to
	/// same resource otherwise provide own sync routes to
	/// resource that you access
	void* p_view;

	/// @brief \~english placement new buffer storage of
	/// allocating ktkResourceViewXXX where XXX is
	/// ZirconResourceType
	unsigned char _view_storage[64];
};

struct zircon_resource_t
{
	zircon_resource_t() :
		desc_id{_kZirconInvalidResourceID},
		view_id{_kZirconInvalidResourceID}
	{
	}
	~zircon_resource_t() {}

	zircon_resource_id_t desc_id;
	zircon_resource_id_t view_id;
};

class zircon_resource_manager
{
	struct zircon_async_load_request_t
	{
		KUN_KOTEK static_path_t path;
		eZirconResourceLoadingFlags flags;
		zircon_resource_id_t desc_id;
		zircon_resource_t* p_resource;
	};

	struct zircon_async_unload_request_t
	{
		zircon_resource_id_t desc_id =
			_kZirconInvalidResourceID;
	};

	struct zircon_resource_allocation_header_t
	{
		KUN_KOTEK uint64_t size;
		KUN_KOTEK uint64_t reserved;
	};

	struct zircon_resource_alloc_state_t
	{
		enum : KUN_KOTEK KUN_KTK size_t
		{
			k_buffer_size = ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT *
				(sizeof(zircon_resource_t) + 64u)
		};

		void* allocate_bytes(KUN_KOTEK KUN_KTK size_t byte_count) noexcept
		{
			KUN_KOTEK mt::lock_guard_t<KUN_KOTEK mt::mutex_t> lock(mutex);
			byte_count = (byte_count + 15u) & ~KUN_KOTEK KUN_KTK size_t(15u);

			KUN_KOTEK uint16_t best = free_blocks.size();
			for (KUN_KOTEK uint16_t i = 0; i < free_blocks.size(); ++i)
			{
				auto* p_header = reinterpret_cast<zircon_resource_allocation_header_t*>(
					static_cast<unsigned char*>(free_blocks[i]) -
					sizeof(zircon_resource_allocation_header_t));
				if (p_header->size >= byte_count &&
					(best == free_blocks.size() ||
						p_header->size < reinterpret_cast<
							zircon_resource_allocation_header_t*>(
								static_cast<unsigned char*>(free_blocks[best]) -
								sizeof(zircon_resource_allocation_header_t))->size))
					best = i;
			}

			if (best != free_blocks.size())
			{
				void* p_result = free_blocks[best];
				free_blocks[best] = free_blocks.back();
				free_blocks.pop_back();
				return p_result;
			}

			if (offset + sizeof(zircon_resource_allocation_header_t) + byte_count >
				buffer.size())
			{
				KOTEK_ASSERT(false, "resource allocator capacity exhausted");
				return nullptr;
			}

			auto* p_header = reinterpret_cast<zircon_resource_allocation_header_t*>(
				buffer.data() + offset);
			p_header->size = byte_count;
			p_header->reserved = 0;
			offset += static_cast<KUN_KOTEK uint32_t>(
				sizeof(zircon_resource_allocation_header_t) + byte_count);
			return p_header + 1;
		}

		void deallocate_bytes(void* p_memory) noexcept
		{
			if (!p_memory)
				return;
			KUN_KOTEK mt::lock_guard_t<KUN_KOTEK mt::mutex_t> lock(mutex);
			KOTEK_ASSERT(free_blocks.size() < free_blocks.capacity(),
				"resource allocator free-list overflow");
			if (free_blocks.size() < free_blocks.capacity())
				free_blocks.push_back(p_memory);
		}

#if defined(KOTEK_USE_LEGACY_COMPILER)
		__declspec(align(16))
#else
		alignas(16)
#endif
		KUN_KOTEK array_t<unsigned char, k_buffer_size> buffer;
		KUN_KOTEK static_vector_t<void*,
			ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT>
			free_blocks;
		KUN_KOTEK uint32_t offset{};
		KUN_KOTEK mt::mutex_t mutex;
	};

	template<typename Type>
	struct zircon_resource_allocator_t
	{
		using value_type = Type;
		using pointer = Type*;
		using const_pointer = const Type*;
		using void_pointer = void*;
		using const_void_pointer = const void*;
		using size_type = KUN_KOTEK KUN_KTK size_t;
		using difference_type = KUN_KOTEK KUN_KTK ptrdiff_t;

		template<typename Other>
		struct rebind
		{
			using other = zircon_resource_allocator_t<Other>;
		};

		zircon_resource_allocator_t(zircon_resource_alloc_state_t* p = nullptr) :
			p_state(p)
		{
		}

		template<typename Other>
		zircon_resource_allocator_t(
			const zircon_resource_allocator_t<Other>& other) :
			p_state(other.p_state)
		{
		}

		Type* allocate(KUN_KOTEK KUN_KTK size_t count) noexcept
		{
			return p_state ? static_cast<Type*>(
				p_state->allocate_bytes(sizeof(Type) * count)) : nullptr;
		}

		void deallocate(Type* p_memory, KUN_KOTEK KUN_KTK size_t) noexcept
		{
			if (p_state)
				p_state->deallocate_bytes(p_memory);
		}

		void destroy(Type* p_memory) noexcept
		{
			if (p_memory)
				p_memory->~Type();
		}

		template<typename Other>
		bool operator==(const zircon_resource_allocator_t<Other>& other) const noexcept
		{
			return p_state == other.p_state;
		}

		template<typename Other>
		bool operator!=(const zircon_resource_allocator_t<Other>& other) const noexcept
		{
			return p_state != other.p_state;
		}

		zircon_resource_alloc_state_t* p_state;
	};

	struct zircon_shared_ptr_allocator_t
	{
		zircon_resource_alloc_state_t state;
		zircon_resource_allocator_t<zircon_resource_t> allocator{&state};
	};

	struct zircon_dynamic_cache_desc_t
	{
		/// @brief \~english literally 'just' memory
		void* p_data = nullptr;

		/// @brief \~english description of cache's size we
		/// created
		size_t size = 0;
	};

public:
	zircon_resource_manager();
	~zircon_resource_manager(void);

	void initialize(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
	);
	void shutdown(void);

	KUN_KOTEK shared_ptr_t<zircon_resource_t> load(
		const KUN_KOTEK static_path_t& path,
		eZirconResourceLoadingFlags flags,
		eZirconResourceType override_type =
			eZirconResourceType::kUnknown
	);

	void unload(zircon_resource_t* p_resource);

	const zircon_resource_desc_t*
	get_desc(zircon_resource_id_t id) const noexcept;

	/// @brief \~english the view slot lookup (the get_desc mirror) —
	/// nullptr on an invalid/out-of-range id. The view of a text
	/// resource is a ktkResourceViewText placement-constructed into
	/// zircon_view_handle_t::_view_storage.
	const zircon_view_handle_t*
	get_view(zircon_resource_id_t id) const noexcept;

	/// @brief \~english task Z23 (plan Part B4): the manager's embedded-
	/// defaults instance — the loud-once dedupe set behind every
	/// default-resolution this manager performs (the tests pin the
	/// contract through its diagnostics)
	const zircon_embedded_defaults&
	get_embedded_defaults(void) const noexcept;

private:
	KUN_KOTEK shared_ptr_t<zircon_resource_t> make_request(
		const KUN_KOTEK static_path_t& path,
		eZirconResourceLoadingFlags flags
	);

	bool is_can_allocate_desc(void) const noexcept;
	bool is_can_allocate_view(void) const noexcept;

	zircon_resource_id_t allocate_desc() noexcept;
	zircon_resource_id_t allocate_view() noexcept;

	void load(
		const KUN_KOTEK static_path_t& path,
		eZirconResourceLoadingFlags flags,
		zircon_resource_t* p_result,
		eZirconResourceType override_type =
			eZirconResourceType::kUnknown
	);

	void worker_thread();

private:
	KUN_KOTEK mt::atomic_t<char> m_was_shutdown_called;

#if ZIRCON_DEF_RESOURCE_MANAGER_ENABLE_WORKER_THREAD == 1
	KUN_KOTEK mt::atomic_t<char> m_signaled_worker_thread;
#endif

	zircon_resource_id_t m_current_desc_index;
	KUN_KOTEK KUN_CORE ktkIFileSystem* m_p_filesystem;
	KUN_KOTEK KUN_CORE ktkIFrameworkConfig* m_p_config;
#if ZIRCON_DEF_RESOURCE_MANAGER_ENABLE_WORKER_THREAD == 1
	KUN_KOTEK mt::thread_t m_worker_thread;
	KUN_KOTEK static_queue_t<
		zircon_async_unload_request_t,
		ZIRCON_DEF_RESOURCE_MANAGER_MAX_QUEUE_LOADING_REQUESTS>
		m_wt_queue_unload;
	KUN_KOTEK mt::mutex_t m_wt_queue_mutex;
	KUN_KOTEK mt::mutex_t m_wt_queue_mutex_unload;
#endif

private:
	/// @brief \~english resources that weren't allocated
	/// through caches (static or dynamic) and they formally
	/// don't belong to resource manager since it is just
	/// new/delete allocations and we just store them here
	KUN_KOTEK static_vector_t<
		void*,
		ZIRCON_DEF_RESOURCE_MANAGER_DYNAMIC_RESOURCE_COUNT>
		m_dynamic_resources;

	/// @brief storage for resources that has in description as
	/// is_cached==false && is_temp == true
	KUN_KOTEK static_vector_t<
		zircon_dynamic_cache_desc_t,
		ZIRCON_DEF_RESOURCE_MANAGER_DYNAMIC_RESOURCE_COUNT>
		m_dynamic_cache;

	KUN_KOTEK static_vector_t<
		uint16_t,
		ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT>
		m_resources_desc_free_indices;

	KUN_KOTEK static_vector_t<
		uint16_t,
		ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT>
		m_resources_view_free_indices;

	zircon_shared_ptr_allocator_t m_allocator_shared_ptr;

#if ZIRCON_DEF_RESOURCE_MANAGER_ENABLE_WORKER_THREAD == 1
	KUN_KOTEK static_queue_t<
		zircon_async_load_request_t,
		ZIRCON_DEF_RESOURCE_MANAGER_MAX_QUEUE_LOADING_REQUESTS>
		m_wt_queue;
#endif

	KUN_KOTEK static_vector_t<
		zircon_view_handle_t,
		ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT>
		m_resources_view;

	KUN_KOTEK static_vector_t<
		zircon_resource_desc_t,
		ZIRCON_DEF_RESOURCE_MANAGER_RESOURCE_COUNT>
		m_resources_desc;

#if ZIRCON_DEF_RESOURCE_MANAGER_USE_STATIC_CACHE_RESOURCE_TEXT == \
	1
	zircon_static_cache_resource_text
		static_cache_resource_text;
#endif

	/// @brief \~english task Z23 (plan Part B4): the embedded-defaults
	/// facade behind the fallback chain — owns the loud-once dedupe set
	/// for every default this manager resolves (member-level, house rule
	/// 1a; the same single-threaded-at-a-time discipline as the
	/// filesystem — the sync path and the worker never resolve
	/// concurrently)
	zircon_embedded_defaults m_embedded_defaults;
};
