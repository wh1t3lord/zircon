#pragma once

#include "../core/zircon_defs.h"

class zircon_factory;
class zircon_config;
struct zircon_ecs_context_t;

// TODO: probably I need to be sure that this class I can use
// like thread safe otherwise I need to implement that because
// thread safe is only factory...
class zircon_world
{
public:
	zircon_world(KUN_KOTEK uint8_t id);
	zircon_world(void);
	~zircon_world(void);

	void initialize(
		const KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_WORLD_NAME_MAX_STRING_LENGTH>& name,
		zircon_config* p_config,
		KUN_KOTEK KUN_CORE ktkConsole* p_console,
		KUN_KOTEK KUN_CORE ktkIInput* p_input,
		zircon_factory* p_factory,
		KUN_KOTEK uint32_t max_limit_entity_count =
			ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT
	) noexcept;

	void shutdown(zircon_factory* p_factory) noexcept;

	const char* get_name(void) const noexcept;

	zircon_ecs_context_t* get_ecs_context(void) const noexcept;

	/// @brief \~english non-owning pointer to the factory that
	/// created this world's ecs context (factory is owned by
	/// zircon_game_manager)
	zircon_factory* get_factory(void) noexcept;
	const zircon_factory* get_factory(void) const noexcept;

	KUN_KOTEK uint8_t get_id(void) const noexcept;

	KUN_KOTEK uint32_t get_entity_count_max_limit(void
	) const noexcept;

	bool is_initialized(void) const noexcept;

private:
	bool m_is_initialized;
	KUN_KOTEK uint8_t m_id;
	KUN_KOTEK uint32_t m_entity_count_max_limit;
	/// @brief for pico is ecs_new instance and for entt it is
	/// entt::registry
	zircon_ecs_context_t* m_p_ecs_factory;
	/// @brief non-owning pointer, the factory is owned by
	/// zircon_game_manager
	zircon_factory* m_p_factory;
	KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_WORLD_NAME_MAX_STRING_LENGTH>
		m_name;
};