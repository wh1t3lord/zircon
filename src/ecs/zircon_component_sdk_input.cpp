#include "zircon_component_sdk_input.h"

zircon_component_sdk_input::zircon_component_sdk_input() :
	m_is_enabled{true}
{
}

zircon_component_sdk_input::zircon_component_sdk_input(
	const KUN_KOTEK KUN_CORE ktkIInput* p_input) : m_input(p_input)
{
}

zircon_component_sdk_input::~zircon_component_sdk_input() {}

const zircon_component_input& zircon_component_sdk_input::get_input(
	void) const noexcept
{
	return this->m_input;
}

zircon_component_input& zircon_component_sdk_input::get_input(void) noexcept
{
	return this->m_input;
}

/*
void zircon_component_sdk_input::draw_imgui(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) noexcept
{
	if (p_main_manager)
	{
		this->m_input.draw_imgui(p_main_manager);
	}
}

KUN_KOTEK KUN_JSON value zircon_component_sdk_input::serialize(void) noexcept
{
	return KUN_KOTEK KUN_JSON value_from(*this);
}

void zircon_component_sdk_input::deserialize(
	const KUN_KOTEK KUN_JSON value& data) noexcept
{
	*this = KUN_KOTEK KUN_JSON value_to<zircon_component_sdk_input>(data);
}

KUN_KOTEK KUN_JSON value zircon_component_sdk_input::serialize(
	unsigned char* p_raw_memory, KUN_KOTEK size_t size)
{
	KOTEK_ASSERT(p_raw_memory, "you passed an invalid part of memory!");
	KUN_KOTEK KUN_JSON static_resource res(p_raw_memory, size);
	KUN_KOTEK KUN_JSON storage_ptr ptr(&res);
	return KUN_KOTEK KUN_JSON value_from(*this, ptr);
}
*/

KUN_KOTEK uint8_t zircon_component_sdk_input::get_component_type(
	void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(eZirconComponentType::kzircon_component_sdk_input);
}

bool zircon_component_sdk_input::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_sdk_input::set_enabled(bool status) noexcept
{
	this->m_is_enabled = status;
}
