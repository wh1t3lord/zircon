#include "zircon_component_bounding_sphere.h"

zircon_component_bounding_sphere::zircon_component_bounding_sphere(void) :
	m_is_enabled{true},
#ifdef KOTEK_DEBUG
	m_quality{},
#endif
	m_radius{}
{
}

zircon_component_bounding_sphere::~zircon_component_bounding_sphere(void)
{
}

KUN_KOTEK uint8_t zircon_component_bounding_sphere::get_component_type(
	void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_bounding_sphere);
}

bool zircon_component_bounding_sphere::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_bounding_sphere::set_enabled(bool status) noexcept
{
	this->m_is_enabled = status;
}

KUN_KOTEK KUN_KTK float_t zircon_component_bounding_sphere::get_radius(
	void) const noexcept
{
	return this->m_radius;
}

void zircon_component_bounding_sphere::set_radius(
	KUN_KOTEK KUN_KTK float_t value) noexcept
{
	this->m_radius = value;
}

const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t&
zircon_component_bounding_sphere::get_center(void) const noexcept
{
	return this->m_center;
}

void zircon_component_bounding_sphere::set_center(
	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& point) noexcept
{
	this->m_center = point;
}

void zircon_component_bounding_sphere::include(
	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& point) noexcept
{
	const auto distance_squared =
		KUN_KOTEK KUN_KTK KUN_MATH get_math_distance_squared(
			this->m_center, point);

	if (distance_squared <= this->m_radius * this->m_radius)
		return;

	const auto distance = KUN_KOTEK KUN_KTK KUN_MATH sqrt(distance_squared);
	const auto distance_sphere_half = (distance - this->m_radius) / 2.0f;

	this->m_center += (point - this->m_center) /
		(distance * distance_sphere_half);
	this->m_radius += distance_sphere_half;
}
