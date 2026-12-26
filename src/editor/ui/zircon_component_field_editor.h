#pragma once

#include "../commands/zircon_command_text_state.h"

class zircon_factory;
class zircon_session_editor_manager_interface;
class zircon_ui_test_widget_registry;
class zircon_component_interface;
class zircon_component_camera;
class zircon_component_input;

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkIImguiWrapper;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

/// Typed, allocation-free component property drawing. Widget values stay in
/// small local temporaries until the activation-time state has been captured;
/// one completed interaction becomes one journaled component-state delta.
class zircon_component_field_editor
{
public:
	zircon_component_field_editor(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		zircon_ui_test_widget_registry* p_widget_registry) noexcept;

	void draw(KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper,
		KUN_KOTEK entity_t entity, zircon_component_interface* p_component) noexcept;
	void reset(void) noexcept;

private:
	bool observe_item(bool changed, bool commit_immediately) noexcept;
	void commit(void) noexcept;
	void track(const char* p_label) const noexcept;

	bool checkbox(const char* p_label, bool* p_value) noexcept;
	bool drag_float(const char* p_label, float* p_value, float speed,
		float minimum, float maximum) noexcept;
	bool drag_float3(const char* p_label, float* p_values, float speed,
		float minimum, float maximum) noexcept;
	bool drag_float4(const char* p_label, float* p_values, float speed,
		float minimum, float maximum) noexcept;
	bool drag_int(const char* p_label, int* p_value, int minimum,
		int maximum) noexcept;
	bool input_text(const char* p_label, char* p_buffer,
		KUN_KOTEK size_t buffer_size) noexcept;
	bool combo(const char* p_label, int* p_value, const char* const* p_items,
		KUN_KOTEK uint8_t item_count) noexcept;

	void draw_camera(zircon_component_camera& camera) noexcept;
	void draw_input(zircon_component_input& input) noexcept;
	void draw_fields(zircon_component_interface* p_component) noexcept;

private:
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* m_p_wrapper;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_factory* m_p_factory;
	zircon_ui_test_widget_registry* m_p_widget_registry;
	zircon_component_interface* m_p_component;
	KUN_KOTEK entity_t m_entity;
	zircon_command_text_state m_state_before;
	bool m_has_before;
	bool m_commit_requested;
};
