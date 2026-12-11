#pragma once

#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"

// STUB (task Z24): the CBT terrain — GPU concurrent-binary-tree
// tessellation, the modern open-world answer — is the PLANNED
// tessellation upgrade (B5b+) over the static chunk grid. The
// correctness/proof floor that actually renders today is
// zircon_component_terrain_static (the static heightfield chunked into
// the B1 GPU-driven pool — see its header for the format and the build
// path). Do NOT implement CBT here until B5b.
class zircon_component_terrain_cbt : public zircon_component_interface
{
public:
	zircon_component_terrain_cbt();
	~zircon_component_terrain_cbt();

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

private:
	bool m_is_enabled;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to, const zircon_component_terrain_cbt& data)
{
	KUN_KOTEK KUN_JSON object info;

	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TERRAIN_CBT_FIELD_M_IS_ENABLED] =
		data.is_enabled();

	write_to = info;
}

inline zircon_component_terrain_cbt tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<zircon_component_terrain_cbt>&,
	const KUN_KOTEK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_terrain_cbt result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TERRAIN_CBT_FIELD_M_IS_ENABLED)
			.as_bool());

	return result;
}
#endif
