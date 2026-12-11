#pragma once

#include "zircon_component_interface.h"

// A small lookup table is faster than hashing here and keeps the component
// bounded in the embedded configuration. Duplicate names are rejected.
#define ZIRCON_DEF_COMPONENT_UI_CAMERA_MAX_PREDEFINED_PAGES 16

/// \~russian @brief ������������ ��� �������� ���������� ����
class zircon_component_ui_camera
	: public zircon_component_interface
{
public:
	zircon_component_ui_camera();
	~zircon_component_ui_camera();

	KUN_KOTEK uint8_t get_component_type(void
	) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	const KUN_KOTEK cstring_t& get_current_page(void
	) const noexcept;
	void set_current_page(const KUN_KOTEK cstring_t& page_name
	) noexcept;
	void clear_current_page(void) noexcept;

	const KUN_KOTEK static_vector_t<KUN_KOTEK cstring_t,
		ZIRCON_DEF_COMPONENT_UI_CAMERA_MAX_PREDEFINED_PAGES>&
	get_predefined_pages(void) const noexcept;
	void add_page(const KUN_KOTEK cstring_t& page_name) noexcept;
	void clear_predefined_pages(void) noexcept;

	void clear_all(void) noexcept;

private:
	bool m_is_enabled;
	KUN_KOTEK cstring_t m_current_page;
	KUN_KOTEK static_vector_t<KUN_KOTEK cstring_t,
		ZIRCON_DEF_COMPONENT_UI_CAMERA_MAX_PREDEFINED_PAGES> m_predefined_pages;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(
	const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to,
	const zircon_component_ui_camera& data
)
{
	unsigned char p_storage_memory[1024];
	KUN_KOTEK KUN_JSON static_resource storage(p_storage_memory);
	KUN_KOTEK KUN_JSON object ui_camera(&storage);

	ui_camera
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_UI_CAMERA_FIELD_M_IS_ENABLED] =
			data.is_enabled();

	write_to = ui_camera;
}

inline zircon_component_ui_camera tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<
		zircon_component_ui_camera>&,
	const KUN_KOTEK KUN_JSON value& read_from
)
{
	auto data = read_from.as_object();

	zircon_component_ui_camera result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_UI_CAMERA_FIELD_M_IS_ENABLED
	    )
			.as_bool()
	);

	return result;
}
#endif
