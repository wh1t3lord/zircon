#include "zircon_component_actor.h"

zircon_component_actor::zircon_component_actor(void) :
	m_is_enabled{true}
{
}

zircon_component_actor::~zircon_component_actor(void) {}

/*
void zircon_component_actor::draw_imgui(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
) noexcept
{
	if (p_main_manager)
	{
		auto* p_wrapper_imgui =
			p_main_manager->Get_ImguiWrapper();

		if (p_wrapper_imgui)
		{
			if (p_wrapper_imgui->CollapsingHeader("actor"))
			{
			}
		}
	}
}*/

/*
KUN_KOTEK KUN_JSON value zircon_component_actor::serialize(void
) noexcept
{
	return KUN_KOTEK KUN_JSON value_from(*this);
}

void zircon_component_actor::deserialize(
	const KUN_KOTEK KUN_JSON value& data
) noexcept
{
	*this = KUN_KOTEK KUN_JSON value_to<zircon_component_actor>(data);
}

KUN_KOTEK KUN_JSON value zircon_component_actor::serialize(
	unsigned char* p_raw_memory, KUN_KOTEK size_t size
)
{
	KOTEK_ASSERT(
		p_raw_memory, "you passed an invalid part of memory!"
	);
	KUN_KOTEK KUN_JSON static_resource res(p_raw_memory, size);
	KUN_KOTEK KUN_JSON storage_ptr ptr(&res);
	return KUN_KOTEK KUN_JSON value_from(*this, ptr);
}*/

KUN_KOTEK uint8_t zircon_component_actor::get_component_type(void
) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_actor
	);
}

bool zircon_component_actor::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_actor::set_enabled(bool status) noexcept
{
	this->m_is_enabled = status;
}