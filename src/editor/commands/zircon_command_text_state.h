#pragma once

#include "zircon_command_definitions.h"

class zircon_component_interface;
class zircon_factory;
struct zircon_ecs_context_t;
enum eZirconComponentType : KUN_KOTEK enum_base_t;

/// One component state as bounded JSON text. Serialization and destruction
/// of backend JSON objects happen inside their owning module; only bytes
/// cross the ECS <-> commands DLL boundary (task Z9).
class zircon_command_text_state
{
public:
	bool capture(zircon_component_interface* p_component) noexcept;
	bool assign_text(const KUN_KOTEK cstring_view_t& text,
		KUN_KOTEK KUN_KTK KUN_JSON error_code& parse_error) noexcept;
	bool assign_json(const KUN_KOTEK KUN_KTK KUN_JSON value& state) noexcept;
	bool apply(zircon_factory* p_factory,
		zircon_component_interface* p_component) const noexcept;
	bool create_component(zircon_factory* p_factory,
		zircon_ecs_context_t* p_context, KUN_KOTEK entity_t id,
		eZirconComponentType type) const noexcept;

	const char* c_str(void) const noexcept;
	KUN_KOTEK cstring_view_t text(void) const noexcept;
	KUN_KOTEK size_t size(void) const noexcept;
	bool empty(void) const noexcept;

private:
	KUN_KOTEK static_cstring_t<zircon_DEF_COMMAND_SDK_ENTITY_SIZE_JSON> m_text;
};
