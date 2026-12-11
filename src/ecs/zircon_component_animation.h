#pragma once

#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>
#include "zircon_component_interface.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

class zircon_component_animation : public zircon_component_interface
{
public:
	zircon_component_animation(void);
	~zircon_component_animation(void);

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

private:
	bool m_is_enabled;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to, const zircon_component_animation& data)
{
	unsigned char p_storage_memory[1024];
	KUN_KOTEK KUN_JSON static_resource storage(p_storage_memory);
	KUN_KOTEK KUN_JSON object animation(&storage);

	animation[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_ANIMATION_FIELD_M_IS_ENABLED] =
		data.is_enabled();

	write_to = animation;
}

inline zircon_component_animation tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<zircon_component_animation>&,
	const KUN_KOTEK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_animation result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_ANIMATION_FIELD_M_IS_ENABLED)
			.as_bool());

	return result;
}
#endif
