#include "zircon_component_sdk_camera.h"

zircon_component_sdk_camera::zircon_component_sdk_camera() :
	m_is_enabled{true}, m_is_initialized{}
{
}

zircon_component_sdk_camera::~zircon_component_sdk_camera() {}

const zircon_component_camera&
zircon_component_sdk_camera::get_camera(void) const noexcept
{
	return this->m_camera;
}

zircon_component_camera&
zircon_component_sdk_camera::get_camera(void) noexcept
{
	return this->m_camera;
}

void zircon_component_sdk_camera::set_camera(
	const zircon_component_camera& data
) noexcept
{
	this->m_camera = data;
}

/*
void zircon_component_sdk_camera::draw_imgui(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
) noexcept
{
	if (p_main_manager)
	{
		this->m_camera.draw_imgui(p_main_manager);
	}
}

KUN_KOTEK KUN_JSON value zircon_component_sdk_camera::serialize(void
) noexcept
{
	return KUN_KOTEK KUN_JSON value_from(*this);
}

void zircon_component_sdk_camera::deserialize(
	const KUN_KOTEK KUN_JSON value& data
) noexcept
{
	*this =
		KUN_KOTEK KUN_JSON value_to<zircon_component_sdk_camera>(data
	    );
}

KUN_KOTEK KUN_JSON value zircon_component_sdk_camera::serialize(
	unsigned char* p_raw_memory, KUN_KOTEK size_t size
)
{
	KOTEK_ASSERT(
		p_raw_memory, "you passed an invalid part of memory!"
	);
	KUN_KOTEK KUN_JSON static_resource res(p_raw_memory, size);
	KUN_KOTEK KUN_JSON storage_ptr ptr(&res);
	return KUN_KOTEK KUN_JSON value_from(*this, ptr);
}
*/

KUN_KOTEK uint8_t
zircon_component_sdk_camera::get_component_type(void
) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_sdk_camera
	);
}

bool zircon_component_sdk_camera::is_enabled(void
) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_sdk_camera::set_enabled(bool status
) noexcept
{
	this->m_is_enabled = status;
}

bool zircon_component_sdk_camera::is_initialized(void) const
{
	return m_is_initialized;
}

void zircon_component_sdk_camera::set_initialized(bool status)
{
	this->m_is_initialized = status;
}
