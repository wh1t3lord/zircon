#pragma once

#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"

// STUB (task Z24): the GCM terrain — geometry clipmaps — is the planned
// CPU-side fallback tessellation of the same era as the CBT upgrade
// (B5b+). The correctness/proof floor that actually renders today is
// zircon_component_terrain_static (the static heightfield chunked into
// the B1 GPU-driven pool — see its header). Do NOT implement GCM here.
class zircon_component_terrain_gcm : public zircon_component_interface
{
public:
	zircon_component_terrain_gcm();
	~zircon_component_terrain_gcm();

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

private:
	bool m_is_enabled;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_KTK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_KTK KUN_JSON value& write_to, const zircon_component_terrain_gcm& data)
{
	KUN_KOTEK KUN_KTK KUN_JSON object info;

	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TERRAIN_GCM_FIELD_M_IS_ENABLED] =
		data.is_enabled();

	write_to = info;
}

inline zircon_component_terrain_gcm tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_to_tag<zircon_component_terrain_gcm>&,
	const KUN_KOTEK KUN_KTK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_terrain_gcm result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TERRAIN_GCM_FIELD_M_IS_ENABLED)
			.as_bool());

	return result;
}
#endif
