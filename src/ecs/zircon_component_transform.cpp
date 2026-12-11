#include "zircon_component_transform.h"
#include <kotek.core.main_manager/include/kotek_core_main_manager.h>

zircon_component_transform::zircon_component_transform(void) :
	m_is_enabled{true},
	m_position(0.0f, 0.0f, 0.0f), m_scale(1.0f, 1.0f, 1.0f),
	m_rotation(0.0f, 0.0f, 0.0f, 1.0f)
{
}

zircon_component_transform::~zircon_component_transform(void) {}

const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t&
zircon_component_transform::get_position(void) const noexcept
{
	return this->m_position;
}

KUN_KOTEK KUN_KTK KUN_MATH vec3f_t&
zircon_component_transform::get_position(void) noexcept
{
	return this->m_position;
}

void zircon_component_transform::set_position(
	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& pos
) noexcept
{
	this->m_position = pos;
}

const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t&
zircon_component_transform::get_scale(void) const noexcept
{
	return this->m_scale;
}

void zircon_component_transform::set_scale(
	const KUN_KOTEK KUN_KTK KUN_MATH vec3f_t& scale
) noexcept
{
	this->m_scale = scale;
}

const KUN_KOTEK KUN_KTK KUN_MATH quatf_t&
zircon_component_transform::get_rotation(void) const noexcept
{
	return this->m_rotation;
}

void zircon_component_transform::set_rotation(
	const KUN_KOTEK KUN_KTK KUN_MATH quatf_t& rot
) noexcept
{
	this->m_rotation = rot;
}
/*

void zircon_component_transform::draw_imgui(
	KUN_KOTEK KUN_CORE ktkMainManager* main_manager
) noexcept
{
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper_imgui =
		main_manager->Get_ImguiWrapper();

	if (p_wrapper_imgui)
	{
		if (p_wrapper_imgui->BeginTabBar(
				"ZirconComponentTransform"
			))
		{
			if (p_wrapper_imgui->BeginTabItem(
					"info##zircon_component_transform"
				))
			{
				p_wrapper_imgui->Text(
					"position: %.3f %.3f %.3f",
					this->m_position.x(),
					this->m_position.y(),
					this->m_position.z()
				);
				p_wrapper_imgui->Text(
					"scale: %.3f %.3f %.3f",
					this->m_scale.x(),
					this->m_scale.y(),
					this->m_scale.z()
				);
				p_wrapper_imgui->Text(
					"rotation: %.3f %.3f %.3f %.3f",
					this->m_rotation.x(),
					this->m_rotation.y(),
					this->m_rotation.z(),
					this->m_rotation.w()
				);

				p_wrapper_imgui->EndTabItem();
			}

			if (p_wrapper_imgui->BeginTabItem(
					"edit##zircon_component_transform"
				))
			{
				p_wrapper_imgui->PushID(1);
				kun_kotek kun_ui DragVec3f(
					p_wrapper_imgui,
					"position",
					&this->m_position
				);
				p_wrapper_imgui->PopID();

				p_wrapper_imgui->PushID(2);
				kun_kotek kun_ui DragVec3f(
					p_wrapper_imgui, "scale", &this->m_scale
				);
				p_wrapper_imgui->PopID();

				p_wrapper_imgui->PushID(3);
				kun_kotek kun_ui DragQuatf(
					p_wrapper_imgui,
					"rotation",
					&this->m_rotation
				);
				p_wrapper_imgui->PopID();

				p_wrapper_imgui->EndTabItem();
			}

			p_wrapper_imgui->EndTabBar();
		}
	}
}*/

KUN_KOTEK uint8_t
zircon_component_transform::get_component_type(void
) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(
		eZirconComponentType::kzircon_component_transform
	);
}

bool zircon_component_transform::is_enabled(void) const noexcept
{
	return this->m_is_enabled;
}

void zircon_component_transform::set_enabled(bool status
) noexcept
{
	this->m_is_enabled = status;
}
