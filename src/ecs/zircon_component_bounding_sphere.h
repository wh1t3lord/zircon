#pragma once

#include "zircon_component_interface.h"

class zircon_component_bounding_sphere : public zircon_component_interface
{
public:
	zircon_component_bounding_sphere(void);
	~zircon_component_bounding_sphere(void);

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	KUN_KOTEK KUN_KTK float_t get_radius(void) const noexcept;
	void set_radius(KUN_KOTEK KUN_KTK float_t value) noexcept;

	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& get_center(void) const noexcept;
	void set_center(const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& point) noexcept;

	void include(const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& point) noexcept;

private:
	bool m_is_enabled;
#ifdef KOTEK_DEBUG
	KUN_KOTEK KUN_KTK int32_t m_quality;
#endif

	KUN_KOTEK KUN_KTK float_t m_radius;
	KUN_KOTEK KUN_KTK KUN_MATH vec3f_t m_center;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_KTK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_KTK KUN_JSON value& write_to,
	const zircon_component_bounding_sphere& data)
{
	unsigned char p_storage_memory[1024];

	KUN_KOTEK KUN_JSON static_resource storage(p_storage_memory);
	KUN_KOTEK KUN_KTK KUN_JSON object sphere(&storage);

	sphere[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_IS_ENABLED] =
		data.is_enabled();
	sphere[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_RADIUS] =
		data.get_radius();
	sphere[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_CENTER] =
		KUN_KOTEK KUN_KTK KUN_JSON value_from(data.get_center());

	write_to = sphere;
}

inline zircon_component_bounding_sphere tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_to_tag<zircon_component_bounding_sphere>&,
	const KUN_KOTEK KUN_KTK KUN_JSON value& read_from)
{
	auto sphere = read_from.as_object();

	zircon_component_bounding_sphere result;

	result.set_enabled(sphere
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_IS_ENABLED)
			.as_bool());
	result.set_center(KUN_KOTEK KUN_KTK KUN_JSON value_to<KUN_KOTEK KUN_KTK KUN_MATH vec3f_t>(
		sphere.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_CENTER)));
	result.set_radius(
		sphere.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_BOUNDING_SPHERE_FIELD_M_RADIUS)
			.to_number<float>());

	return result;
}
#endif