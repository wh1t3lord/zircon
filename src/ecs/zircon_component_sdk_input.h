#pragma once

#include "zircon_component_input.h"

class zircon_component_sdk_input : public zircon_component_interface
{
public:
	zircon_component_sdk_input();
	zircon_component_sdk_input(const KUN_KOTEK KUN_CORE ktkIInput* p_input);
	~zircon_component_sdk_input();

	const zircon_component_input& get_input(void) const noexcept;
	zircon_component_input& get_input(void) noexcept;

	KUN_KOTEK uint8_t get_component_type(void) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

private:
	bool m_is_enabled;
	zircon_component_input m_input;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to, const zircon_component_sdk_input& data)
{
	KUN_KOTEK KUN_JSON object info;

	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_INPUT_FIELD_M_IS_ENABLED] =
		data.is_enabled();
	info[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_INPUT_FIELD_M_INPUT] =
		KUN_KOTEK KUN_JSON value_from(data.get_input());

	write_to = info;
}

inline zircon_component_sdk_input tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<zircon_component_sdk_input>&,
	const KUN_KOTEK KUN_JSON value& read_from)
{
	auto data = read_from.as_object();

	zircon_component_sdk_input result;

	result.set_enabled(
		data.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_INPUT_FIELD_M_IS_ENABLED)
			.as_bool());
	if (const auto* p_input = data.if_contains(
			ZIRCON_DEF_GAME_ZIRCON_COMPONENT_SDK_INPUT_FIELD_M_INPUT))
	{
		result.get_input() = KUN_KOTEK KUN_JSON value_to<zircon_component_input>(
			*p_input);
	}

	return result;
}
#endif
