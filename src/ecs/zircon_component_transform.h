#pragma once

#include <kotek.core.math/include/kotek_core_math.h>
#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

class zircon_component_transform : public zircon_component_interface
{
public:
	zircon_component_transform(void);
	~zircon_component_transform(void);

	const KUN_KOTEK KUN_MATH vec3f_t& get_position(void) const noexcept;
	KUN_KOTEK KUN_MATH vec3f_t& get_position(void) noexcept;
	void set_position(const KUN_KOTEK KUN_MATH vec3f_t& pos) noexcept;

	const KUN_KOTEK KUN_MATH vec3f_t& get_scale(void) const noexcept;
	void set_scale(const KUN_KOTEK KUN_MATH vec3f_t& scale) noexcept;

	const KUN_KOTEK KUN_MATH quatf_t& get_rotation(void) const noexcept;
	void set_rotation(const KUN_KOTEK KUN_MATH quatf_t& rot) noexcept;

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

private:
	bool m_is_enabled;
	KUN_KOTEK KUN_MATH vec3f_t m_position;
	KUN_KOTEK KUN_MATH vec3f_t m_scale;
	KUN_KOTEK KUN_MATH quatf_t m_rotation;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to, const zircon_component_transform& data)
{
	KUN_KOTEK KUN_JSON object info;

	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_IS_ENABLED] =
		data.is_enabled();
	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_POSITION] =
		KUN_KOTEK KUN_JSON value_from(data.get_position());
	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_SCALE] =
		KUN_KOTEK KUN_JSON value_from(data.get_scale());
	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_ROTATION] =
		KUN_KOTEK KUN_JSON value_from(data.get_rotation());

	write_to = info;
}

inline zircon_component_transform tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<zircon_component_transform>&,
	const KUN_KOTEK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_transform result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_IS_ENABLED)
			.as_bool());

	result.set_position(KUN_KOTEK KUN_JSON value_to<KUN_KOTEK KUN_MATH vec3f_t>(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_POSITION)));
	result.set_scale(KUN_KOTEK KUN_JSON value_to<KUN_KOTEK KUN_MATH vec3f_t>(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_SCALE)));

	// NOTE: the quaternion is parsed manually through the mutable
	// accessors because value_to<quatf_t> builds the quaternion via
	// the (x,y,z,w) ctor which forwards to glm::quat in (w,x,y,z)
	// order under KOTEK_MATH_LIBRARY=GLM and swaps the components
	// (kotek-side bug, kotek/ sources must not be modified)
	{
		const auto& rotation_array =
			data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_TRANSFORM_FIELD_M_ROTATION)
				.as_array();

		KUN_KOTEK KUN_MATH quatf_t rotation;

		rotation.x() = static_cast<float>(
			rotation_array[0].as_double()
		);
		rotation.y() = static_cast<float>(
			rotation_array[1].as_double()
		);
		rotation.z() = static_cast<float>(
			rotation_array[2].as_double()
		);
		rotation.w() = static_cast<float>(
			rotation_array[3].as_double()
		);

		result.set_rotation(rotation);
	}

	return result;
}
#endif
