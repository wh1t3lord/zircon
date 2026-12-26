#include "zircon_component_field_editor.h"

#include "../../core/zircon_editor_command_history_interface.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../ecs/zircon_factory.h"
#include "../../world/zircon_world.h"
#include "../commands/zircon_command_edit_component_state.h"
#include "../commands/zircon_command_history.h"
#include "zircon_ui_test_harness.h"

zircon_component_field_editor::zircon_component_field_editor(
	zircon_session_editor_manager_interface* p_manager_session_editor,
	zircon_factory* p_factory,
	zircon_ui_test_widget_registry* p_widget_registry) noexcept :
	m_p_wrapper{}, m_p_manager_session_editor{p_manager_session_editor},
	m_p_factory{p_factory}, m_p_widget_registry{p_widget_registry},
	m_p_component{}, m_entity{KUN_KOTEK KUN_KTK kInvalidECSEntity},
	m_state_before{}, m_has_before{}, m_commit_requested{}
{
}

void zircon_component_field_editor::reset(void) noexcept
{
	this->m_p_component = nullptr;
	this->m_entity = KUN_KOTEK KUN_KTK kInvalidECSEntity;
	this->m_has_before = false;
	this->m_commit_requested = false;
}

void zircon_component_field_editor::track(const char* p_label) const noexcept
{
	zircon_ui_test_track_widget(this->m_p_wrapper, this->m_p_widget_registry,
		zircon_ui_test_window_names::kComponentInspector, p_label);
}

bool zircon_component_field_editor::observe_item(
	bool changed, bool commit_immediately) noexcept
{
	if (this->m_p_component == nullptr)
		return false;

	if ((changed || this->m_p_wrapper->IsItemActivated()) &&
		this->m_has_before == false)
	{
		this->m_has_before = this->m_state_before.capture(this->m_p_component);
		if (this->m_has_before == false)
		{
			KOTEK_MESSAGE_ERROR(
				"[inspector] failed to capture the component's edit-start state");
			return false;
		}
	}

	if (this->m_has_before &&
		(commit_immediately || this->m_p_wrapper->IsItemDeactivatedAfterEdit()))
	{
		this->m_commit_requested = true;
	}

	return changed && this->m_has_before;
}

bool zircon_component_field_editor::checkbox(
	const char* p_label, bool* p_value) noexcept
{
	const bool changed = this->m_p_wrapper->Checkbox(p_label, p_value);
	const bool apply = this->observe_item(changed, changed);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::drag_float(const char* p_label,
	float* p_value, float speed, float minimum, float maximum) noexcept
{
	const bool changed = this->m_p_wrapper->DragFloat(
		p_label, p_value, speed, minimum, maximum);
	const bool apply = this->observe_item(changed, false);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::drag_float3(const char* p_label,
	float* p_values, float speed, float minimum, float maximum) noexcept
{
	const bool changed = this->m_p_wrapper->DragFloat3(
		p_label, p_values, speed, minimum, maximum);
	const bool apply = this->observe_item(changed, false);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::drag_float4(const char* p_label,
	float* p_values, float speed, float minimum, float maximum) noexcept
{
	const bool changed = this->m_p_wrapper->DragFloat4(
		p_label, p_values, speed, minimum, maximum);
	const bool apply = this->observe_item(changed, false);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::drag_int(
	const char* p_label, int* p_value, int minimum, int maximum) noexcept
{
	const bool changed =
		this->m_p_wrapper->DragInt(p_label, p_value, 1.0f, minimum, maximum);
	const bool apply = this->observe_item(changed, false);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::input_text(const char* p_label,
	char* p_buffer, KUN_KOTEK size_t buffer_size) noexcept
{
	const bool changed =
		this->m_p_wrapper->InputText(p_label, p_buffer, buffer_size);
	const bool apply = this->observe_item(changed, false);
	this->track(p_label);
	return apply;
}

bool zircon_component_field_editor::combo(const char* p_label, int* p_value,
	const char* const* p_items, KUN_KOTEK uint8_t item_count) noexcept
{
	bool changed = false;
	const bool is_valid = *p_value >= 0 && *p_value < item_count;

	if (this->m_p_wrapper->BeginCombo(
			p_label, is_valid ? p_items[*p_value] : "Unknown"))
	{
		for (KUN_KOTEK uint8_t index = 0; index < item_count; ++index)
		{
			if (this->m_p_wrapper->Selectable(p_items[index], *p_value == index))
			{
				changed = *p_value != index;
				*p_value = index;
			}
			this->track(p_items[index]);
		}
		this->m_p_wrapper->EndCombo();
	}

	const bool apply = this->observe_item(changed, changed);
	this->track(p_label);
	return apply;
}

void zircon_component_field_editor::commit(void) noexcept
{
	if (this->m_commit_requested == false || this->m_has_before == false ||
		this->m_p_component == nullptr)
	{
		return;
	}

	this->m_commit_requested = false;
	this->m_has_before = false;

	zircon_session_editor_interface* p_session =
		this->m_p_manager_session_editor->get_session(
			this->m_p_manager_session_editor->get_current_session_id());
	if (p_session == nullptr || p_session->get_command_history() == nullptr)
	{
		this->m_state_before.apply(this->m_p_factory, this->m_p_component);
		return;
	}

	zircon_command_text_state state_after;
	if (state_after.capture(this->m_p_component) == false)
	{
		KOTEK_MESSAGE_ERROR("[inspector] failed to capture the edited state");
		this->m_state_before.apply(this->m_p_factory, this->m_p_component);
		return;
	}

	// Clicking a drag widget without changing it is not a history operation.
	if (this->m_state_before.size() == state_after.size() &&
		KUN_KOTEK KUN_KTK strcmp(
			this->m_state_before.c_str(), state_after.c_str()) == 0)
	{
		return;
	}

	if (this->m_state_before.apply(this->m_p_factory, this->m_p_component) == false)
	{
		KOTEK_MESSAGE_ERROR("[inspector] failed to restore the edit-start state");
		return;
	}

	zircon_editor_command_history_interface* p_history =
		p_session->get_command_history();
	unsigned char* p_memory = p_history->allocate_memory_for_command(
		sizeof(zircon_command_edit_component_state),
		"zircon_command_edit_component_state");
	if (p_memory == nullptr)
	{
		KOTEK_MESSAGE_ERROR("[inspector] command storage is full; edit reverted");
		return;
	}

	auto* p_command = new (p_memory) zircon_command_edit_component_state(
		this->m_p_manager_session_editor, this->m_p_factory, this->m_entity,
		zircon_translate_component_type_enum_to_string(
			static_cast<eZirconComponentType>(
				this->m_p_component->get_component_type())),
		state_after);
	p_history->ExecuteCommand(p_command);
}

void zircon_component_field_editor::draw_camera(
	zircon_component_camera& camera) noexcept
{
	bool enabled = camera.is_enabled();
	if (this->checkbox("Camera Enabled", &enabled))
		camera.set_enabled(enabled);

	float scalar = camera.get_plane_near();
	if (this->drag_float("Near Plane", &scalar, 0.01f, 0.0001f, 100000.0f))
		camera.set_plane_near(scalar);
	scalar = camera.get_plane_far();
	if (this->drag_float("Far Plane", &scalar, 1.0f, 0.001f, 100000.0f))
		camera.set_plane_far(scalar);
	if (camera.get_plane_far() <= camera.get_plane_near())
		camera.set_plane_far(camera.get_plane_near() + 0.001f);

	scalar = camera.get_field_of_view();
	if (this->drag_float("Field Of View", &scalar, 0.1f, 1.0f, 179.0f))
		camera.set_field_of_view(scalar);
	scalar = camera.get_yaw();
	if (this->drag_float("Yaw", &scalar, 0.1f, -360.0f, 360.0f))
		camera.set_yaw(scalar);
	scalar = camera.get_pitch();
	if (this->drag_float("Pitch", &scalar, 0.1f, -89.0f, 89.0f))
		camera.set_pitch(scalar);

	float values[4] = {camera.get_front()[0], camera.get_front()[1],
		camera.get_front()[2], 0.0f};
	if (this->drag_float3("Front", values, 0.01f, -1.0f, 1.0f))
		camera.set_front(KUN_KOTEK KUN_MATH vec3f_t(
			values[0], values[1], values[2]));
	values[0] = camera.get_up()[0];
	values[1] = camera.get_up()[1];
	values[2] = camera.get_up()[2];
	if (this->drag_float3("Up", values, 0.01f, -1.0f, 1.0f))
		camera.set_up(KUN_KOTEK KUN_MATH vec3f_t(
			values[0], values[1], values[2]));

	values[0] = camera.get_rotation_quaternion().x();
	values[1] = camera.get_rotation_quaternion().y();
	values[2] = camera.get_rotation_quaternion().z();
	values[3] = camera.get_rotation_quaternion().w();
	if (this->drag_float4("Rotation Quaternion", values, 0.01f, -1.0f, 1.0f))
	{
		camera.set_rotation_quaternion(KUN_KOTEK KUN_MATH quatf_t(
			values[0], values[1], values[2], values[3]));
	}
}

void zircon_component_field_editor::draw_input(
	zircon_component_input& input) noexcept
{
	bool enabled = input.is_enabled();
	if (this->checkbox("Input Enabled", &enabled))
		input.set_enabled(enabled);

	float sensitivity = input.get_sensetivity();
	if (this->drag_float("Sensitivity", &sensitivity, 0.005f, 0.0f, 100.0f))
		input.set_sensetivity(sensitivity);
	enabled = input.is_invert_mouse_axis_x();
	if (this->checkbox("Invert Mouse X", &enabled))
		input.set_invert_mouse_axis_x(enabled);
	enabled = input.is_invert_mouse_axis_y();
	if (this->checkbox("Invert Mouse Y", &enabled))
		input.set_invert_mouse_axis_y(enabled);
}

void zircon_component_field_editor::draw_fields(
	zircon_component_interface* p_component) noexcept
{
	const eZirconComponentType type =
		static_cast<eZirconComponentType>(p_component->get_component_type());

	if (type == eZirconComponentType::kzircon_component_transform)
	{
		auto& component = *static_cast<zircon_component_transform*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		float values[4] = {component.get_position()[0], component.get_position()[1],
			component.get_position()[2], 0.0f};
		if (this->drag_float3("Position", values, 0.05f, -1000000.0f, 1000000.0f))
			component.set_position(KUN_KOTEK KUN_MATH vec3f_t(
				values[0], values[1], values[2]));
		values[0] = component.get_scale()[0];
		values[1] = component.get_scale()[1];
		values[2] = component.get_scale()[2];
		if (this->drag_float3("Scale", values, 0.01f, 0.0001f, 1000000.0f))
			component.set_scale(KUN_KOTEK KUN_MATH vec3f_t(
				values[0], values[1], values[2]));
		values[0] = component.get_rotation().x();
		values[1] = component.get_rotation().y();
		values[2] = component.get_rotation().z();
		values[3] = component.get_rotation().w();
		if (this->drag_float4("Rotation Quaternion", values, 0.01f, -1.0f, 1.0f))
			component.set_rotation(KUN_KOTEK KUN_MATH quatf_t(
				values[0], values[1], values[2], values[3]));
		return;
	}

	if (type == eZirconComponentType::kzircon_component_geometry)
	{
		auto& component = *static_cast<zircon_component_geometry*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		enabled = component.is_visible();
		if (this->checkbox("Visible", &enabled)) component.set_visible(enabled);
		const char* const types[] = {"Triangle", "Box"};
		int selected = static_cast<int>(component.get_geometry_type());
		if (this->combo("Geometry Type", &selected, types, 2))
			component.set_geometry_type(
				static_cast<KUN_KOTEK KUN_CORE eStaticGeometryType>(selected));
		KUN_KOTEK array_t<char,
			zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH + 1> text{};
		KUN_KOTEK KUN_KTK sprintf(text.data(), text.size(), "%s", component.get_mesh_name());
		if (this->input_text("Mesh Name", text.data(), text.size()))
			component.set_mesh_name(text.data());
	#ifdef KOTEK_USE_SDK_IMGUI
		int count = static_cast<int>(component.get_vertex_count());
		if (this->drag_int("Vertex Count", &count, 0, 0x7fffffff))
			component.set_vertex_count(static_cast<KUN_KOTEK size_t>(count));
		count = static_cast<int>(component.get_index_count());
		if (this->drag_int("Index Count", &count, 0, 0x7fffffff))
			component.set_index_count(static_cast<KUN_KOTEK size_t>(count));
		KUN_KOTEK array_t<char, 256> path{};
		KUN_KOTEK KUN_KTK sprintf(path.data(), path.size(), "%s", component.get_path());
		if (this->input_text("Path", path.data(), path.size()))
			component.set_path(KUN_KOTEK cstring_t(path.data()));
	#endif
		return;
	}

	if (type == eZirconComponentType::kzircon_component_camera)
	{
		this->draw_camera(*static_cast<zircon_component_camera*>(p_component));
		return;
	}

	if (type == eZirconComponentType::kzircon_component_sdk_camera)
	{
		auto& component = *static_cast<zircon_component_sdk_camera*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		this->draw_camera(component.get_camera());
		return;
	}

	if (type == eZirconComponentType::kzircon_component_input)
	{
		this->draw_input(*static_cast<zircon_component_input*>(p_component));
		return;
	}

	if (type == eZirconComponentType::kzircon_component_sdk_input)
	{
		auto& component = *static_cast<zircon_component_sdk_input*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		this->draw_input(component.get_input());
		return;
	}

	if (type == eZirconComponentType::kzircon_component_bounding_sphere)
	{
		auto& component = *static_cast<zircon_component_bounding_sphere*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		float radius = component.get_radius();
		if (this->drag_float("Radius", &radius, 0.01f, 0.0f, 1000000.0f))
			component.set_radius(radius);
		float center[3] = {component.get_center()[0], component.get_center()[1],
			component.get_center()[2]};
		if (this->drag_float3("Center", center, 0.05f, -1000000.0f, 1000000.0f))
			component.set_center(KUN_KOTEK KUN_MATH vec3f_t(
				center[0], center[1], center[2]));
		return;
	}

	if (type == eZirconComponentType::kzircon_component_light)
	{
		auto& component = *static_cast<zircon_component_light*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		const char* const types[] = {"Directional", "Point", "Spot"};
		int selected = static_cast<int>(component.get_light_type());
		if (this->combo("Light Type", &selected, types, 3))
			component.set_light_type(static_cast<eZirconLightType>(selected));
		float color[3] = {component.get_color(0), component.get_color(1),
			component.get_color(2)};
		if (this->drag_float3("Color", color, 0.01f, 0.0f, 1.0f))
			component.set_color(color[0], color[1], color[2]);
		float value = component.get_intensity();
		if (this->drag_float("Intensity", &value, 0.01f, 0.0f, 1000000.0f))
			component.set_intensity(value);
		value = component.get_range();
		if (this->drag_float("Range", &value, 0.05f, 0.0f, 1000000.0f))
			component.set_range(value);
		value = component.get_spot_inner_angle_degrees();
		if (this->drag_float("Spot Inner Angle", &value, 0.1f, 0.0f, 179.0f))
			component.set_spot_angles_degrees(
				value, component.get_spot_outer_angle_degrees());
		value = component.get_spot_outer_angle_degrees();
		if (this->drag_float("Spot Outer Angle", &value, 0.1f, 0.0f, 179.0f))
			component.set_spot_angles_degrees(
				component.get_spot_inner_angle_degrees(), value);
		enabled = component.is_shadow_caster();
		if (this->checkbox("Cast Shadows", &enabled))
			component.set_shadow_caster(enabled);
		return;
	}

	if (type == eZirconComponentType::kzircon_component_terrain_static)
	{
		auto& component = *static_cast<zircon_component_terrain_static*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		const char* const formats[] = {"Gray 8", "Gray 16 LE"};
		int selected = static_cast<int>(component.get_heightmap_format());
		if (this->combo("Heightmap Format", &selected, formats, 2))
			component.set_heightmap_format(
				static_cast<eZirconTerrainHeightmapFormat>(selected));
		int value = component.get_resolution_x();
		if (this->drag_int("Resolution X", &value, 0, 65535))
			component.set_resolution(static_cast<KUN_KOTEK uint16_t>(value),
				component.get_resolution_y());
		value = component.get_resolution_y();
		if (this->drag_int("Resolution Y", &value, 0, 65535))
			component.set_resolution(component.get_resolution_x(),
				static_cast<KUN_KOTEK uint16_t>(value));
		float scalar = component.get_world_size_x();
		if (this->drag_float("World Size X", &scalar, 0.1f, 0.0f, 1000000.0f))
			component.set_world_size(scalar, component.get_world_size_z());
		scalar = component.get_world_size_z();
		if (this->drag_float("World Size Z", &scalar, 0.1f, 0.0f, 1000000.0f))
			component.set_world_size(component.get_world_size_x(), scalar);
		scalar = component.get_height_scale();
		if (this->drag_float("Height Scale", &scalar, 0.1f, 0.0f, 1000000.0f))
			component.set_height_scale(scalar);
		KUN_KOTEK array_t<char,
			zircon_DEF_COMPONENT_TERRAIN_STATIC_HEIGHTMAP_PATH_MAX_LENGTH + 1> path{};
		KUN_KOTEK KUN_KTK sprintf(path.data(), path.size(), "%s",
			component.get_heightmap_path());
		if (this->input_text("Heightmap Path", path.data(), path.size()))
			component.set_heightmap_path(path.data());
		return;
	}

	if (type == eZirconComponentType::kzircon_component_csg_primitive)
	{
		auto& component = *static_cast<zircon_component_csg_primitive*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		const char* const types[] = {"Box", "Wedge", "Cylinder"};
		int selected = static_cast<int>(component.get_primitive_type());
		if (this->combo("Primitive Type", &selected, types, 3))
			component.set_primitive_type(static_cast<eZirconCsgPrimitiveType>(selected));
		enabled = component.is_subtractive();
		if (this->checkbox("Subtractive", &enabled)) component.set_subtractive(enabled);
		int material = component.get_material_id();
		if (this->drag_int("Material", &material, 0, 65535))
			component.set_material_id(static_cast<KUN_KOTEK uint16_t>(material));
		using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
		float values[4]{};
		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			values[axis] = static_cast<float>(traits_t::to_double(component.get_dimension(axis)));
		if (this->drag_float3("Dimensions", values, 0.05f, 0.001f, 1000000.0f))
			component.set_dimensions(traits_t::from_double(values[0]),
				traits_t::from_double(values[1]), traits_t::from_double(values[2]));
		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			values[axis] = static_cast<float>(traits_t::to_double(component.get_position_axis(axis)));
		if (this->drag_float3("Position", values, 0.05f, -1000000.0f, 1000000.0f))
			component.set_position(traits_t::from_double(values[0]),
				traits_t::from_double(values[1]), traits_t::from_double(values[2]));
		for (KUN_KOTEK uint8_t index = 0; index < 4; ++index)
			values[index] = static_cast<float>(traits_t::to_double(component.get_rotation_component(index)));
		if (this->drag_float4("Rotation Quaternion", values, 0.01f, -1.0f, 1.0f))
			component.set_rotation(traits_t::from_double(values[0]),
				traits_t::from_double(values[1]), traits_t::from_double(values[2]),
				traits_t::from_double(values[3]));
		this->m_p_wrapper->Text("Custom Brush: %s",
			component.use_custom_brush() ? "yes (edit in CSG window)" : "no");
		return;
	}

	if (type == eZirconComponentType::kzircon_component_sdk_scene_name)
	{
		auto& component = *static_cast<zircon_component_sdk_scene_name*>(p_component);
		bool enabled = component.is_enabled();
		if (this->checkbox("Enabled", &enabled)) component.set_enabled(enabled);
		KUN_KOTEK array_t<char, ZIRCON_DEF_COMPONENT_SDK_SCENE_NAME_MAX_LENGTH + 1> name{};
		KUN_KOTEK KUN_KTK sprintf(name.data(), name.size(), "%s", component.get_name());
		if (this->input_text("Scene Name", name.data(), name.size()))
			component.set_name(name.data());
		return;
	}

	// All remaining components expose only their serialized enabled state.
	// The compound's member list and custom brush topology stay in the CSG
	// editor; derived matrices, runtime handles and backend pointers are not
	// user-editable properties.
	switch (type)
	{
	case eZirconComponentType::kzircon_component_actor:
	{
		auto& value = *static_cast<zircon_component_actor*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_animation:
	{
		auto& value = *static_cast<zircon_component_animation*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_frustum:
	{
		auto& value = *static_cast<zircon_component_frustum*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_terrain_cbt:
	{
		auto& value = *static_cast<zircon_component_terrain_cbt*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_terrain_gcm:
	{
		auto& value = *static_cast<zircon_component_terrain_gcm*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_ui_surface:
	{
		auto& value = *static_cast<zircon_component_ui_surface*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_ui_camera:
	{
		auto& value = *static_cast<zircon_component_ui_camera*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		break;
	}
	case eZirconComponentType::kzircon_component_csg:
	{
		auto& value = *static_cast<zircon_component_csg*>(p_component);
		bool enabled = value.is_enabled();
		if (this->checkbox("Enabled", &enabled)) value.set_enabled(enabled);
		this->m_p_wrapper->TextDisabled("Edit compound brushes in the CSG window");
		break;
	}
	default:
		this->m_p_wrapper->TextDisabled("No editable serialized fields");
		break;
	}
}

void zircon_component_field_editor::draw(
	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper, KUN_KOTEK entity_t entity,
	zircon_component_interface* p_component) noexcept
{
	if (p_wrapper == nullptr || p_component == nullptr)
	{
		this->reset();
		return;
	}

	if (this->m_p_component != p_component || this->m_entity.id != entity.id)
		this->reset();

	this->m_p_wrapper = p_wrapper;
	this->m_p_component = p_component;
	this->m_entity = entity;
	p_wrapper->PushID(static_cast<int>(p_component->get_component_type()));
	this->draw_fields(p_component);
	p_wrapper->PopID();
	this->commit();
}
