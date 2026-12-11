#pragma once

#include "zircon_component_interface.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

#define ZIRCON_DEF_COMPONENT_SDK_SCENE_NAME_MAX_LENGTH 64

class zircon_component_sdk_scene_name : public zircon_component_interface
{
public:
	zircon_component_sdk_scene_name();
	~zircon_component_sdk_scene_name();

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	const char* get_name(void) const noexcept;
	void set_name(const KUN_KOTEK static_cstring_view_t& name) noexcept;

private:
	bool m_is_enabled;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_COMPONENT_SDK_SCENE_NAME_MAX_LENGTH>
		m_name;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_KTK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_KTK KUN_JSON value& write_to,
	const zircon_component_sdk_scene_name& data)
{
	KUN_KOTEK KUN_KTK KUN_JSON object info;

	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_SCENE_NAME_FIELD_M_IS_ENABLED] =
		data.is_enabled();
	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_SCENE_NAME_FIELD_M_NAME] =
		data.get_name();

	write_to = info;
}

inline zircon_component_sdk_scene_name tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_to_tag<zircon_component_sdk_scene_name>&,
	const KUN_KOTEK KUN_KTK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_sdk_scene_name result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_SCENE_NAME_FIELD_M_IS_ENABLED).as_bool());
	result.set_name(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_SCENE_NAME_FIELD_M_NAME)
			.as_string()
			.c_str());

	return result;
}
#endif
