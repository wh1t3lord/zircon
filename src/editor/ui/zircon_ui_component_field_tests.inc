// Included by zircon_ui_test_catalog.cpp inside its anonymous namespace.
// Every field edit uses real ImGui input and proves edit -> undo -> redo.

enum class eZ34Field : KUN_KOTEK uint8_t
{
	kEnabled,
	kPositionX,
	kScaleX,
	kRotationX,
	kVisible,
	kGeometryType,
	kMeshName,
	kVertexCount,
	kIndexCount,
	kPath,
	kCameraEnabled,
	kNear,
	kFar,
	kFov,
	kYaw,
	kPitch,
	kFrontX,
	kUpX,
	kInputEnabled,
	kSensitivity,
	kInvertX,
	kInvertY,
	kRadius,
	kCenterX,
	kLightType,
	kColorR,
	kIntensity,
	kRange,
	kSpotInner,
	kSpotOuter,
	kShadows,
	kHeightFormat,
	kResolutionX,
	kResolutionY,
	kWorldX,
	kWorldZ,
	kHeightScale,
	kHeightmapPath,
	kPrimitiveType,
	kSubtractive,
	kMaterial,
	kDimensionsX,
	kSceneName
};

KUN_KOTEK uint64_t z34_float_value(float value) noexcept
{
	const KUN_KOTEK int64_t scaled = static_cast<KUN_KOTEK int64_t>(
		value * 1000.0f + (value < 0.0f ? -0.5f : 0.5f));
	return static_cast<KUN_KOTEK uint64_t>(scaled);
}

KUN_KOTEK uint64_t z34_quat_value(
	float x, float y, float z, float w) noexcept
{
	KUN_KOTEK uint64_t hash = z34_float_value(x);
	hash = hash * 1099511628211ull ^ z34_float_value(y);
	hash = hash * 1099511628211ull ^ z34_float_value(z);
	hash = hash * 1099511628211ull ^ z34_float_value(w);
	return hash;
}

KUN_KOTEK uint64_t z34_string_value(const char* p_text) noexcept
{
	KUN_KOTEK uint64_t hash = 1469598103934665603ull;
	if (p_text == nullptr)
		return 0;
	while (*p_text)
	{
		hash ^= static_cast<KUN_KOTEK uint8_t>(*p_text++);
		hash *= 1099511628211ull;
	}
	return hash;
}

#define Z34_BOOL(id, value)                                                   \
	if (field == id) { out = (value) ? 1 : 0; return true; }
#define Z34_INT(id, value)                                                    \
	if (field == id) { out = static_cast<KUN_KOTEK uint64_t>(value); return true; }
#define Z34_FLOAT(id, value)                                                  \
	if (field == id) { out = z34_float_value(static_cast<float>(value)); return true; }
#define Z34_STRING(id, value)                                                 \
	if (field == id) { out = z34_string_value(value); return true; }

bool z34_read_camera(const zircon_component_camera& camera,
	eZ34Field field, KUN_KOTEK uint64_t& out) noexcept
{
	Z34_BOOL(eZ34Field::kCameraEnabled, camera.is_enabled())
	Z34_FLOAT(eZ34Field::kNear, camera.get_plane_near())
	Z34_FLOAT(eZ34Field::kFar, camera.get_plane_far())
	Z34_FLOAT(eZ34Field::kFov, camera.get_field_of_view())
	Z34_FLOAT(eZ34Field::kYaw, camera.get_yaw())
	Z34_FLOAT(eZ34Field::kPitch, camera.get_pitch())
	Z34_FLOAT(eZ34Field::kFrontX, camera.get_front()[0])
	Z34_FLOAT(eZ34Field::kUpX, camera.get_up()[0])
	if (field == eZ34Field::kRotationX)
	{
		out = z34_quat_value(camera.get_rotation_quaternion().x(),
			camera.get_rotation_quaternion().y(), camera.get_rotation_quaternion().z(),
			camera.get_rotation_quaternion().w());
		return true;
	}
	return false;
}

bool z34_read_input(const zircon_component_input& input,
	eZ34Field field, KUN_KOTEK uint64_t& out) noexcept
{
	Z34_BOOL(eZ34Field::kInputEnabled, input.is_enabled())
	Z34_FLOAT(eZ34Field::kSensitivity, input.get_sensetivity())
	Z34_BOOL(eZ34Field::kInvertX, input.is_invert_mouse_axis_x())
	Z34_BOOL(eZ34Field::kInvertY, input.is_invert_mouse_axis_y())
	return false;
}

bool z34_read_field(const zircon_ui_test_context_t& ctx,
	eZirconComponentType type, eZ34Field field, KUN_KOTEK uint64_t& out) noexcept
{
	if (!ctx.p_factory || !ctx.p_world)
		return false;
	const KUN_KOTEK entity_t entity = ctx.p_history
		? ctx.p_history->get_live_entity_id(KUN_KOTEK entity_t{ctx.scratch[2]})
		: KUN_KOTEK entity_t{ctx.scratch[2]};
	zircon_component_interface* p_base = ctx.p_factory->get_component_by_enum(
		ctx.p_world->get_ecs_context(), entity, type);
	if (!p_base)
		return false;

	switch (type)
	{
	case eZirconComponentType::kzircon_component_transform:
	{
		auto& c = *static_cast<zircon_component_transform*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_FLOAT(eZ34Field::kPositionX, c.get_position()[0])
		Z34_FLOAT(eZ34Field::kScaleX, c.get_scale()[0])
		if (field == eZ34Field::kRotationX)
		{
			out = z34_quat_value(c.get_rotation().x(), c.get_rotation().y(),
				c.get_rotation().z(), c.get_rotation().w());
			return true;
		}
		return false;
	}
	case eZirconComponentType::kzircon_component_geometry:
	{
		auto& c = *static_cast<zircon_component_geometry*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_BOOL(eZ34Field::kVisible, c.is_visible())
		Z34_INT(eZ34Field::kGeometryType, static_cast<int>(c.get_geometry_type()))
		Z34_STRING(eZ34Field::kMeshName, c.get_mesh_name())
	#ifdef KOTEK_USE_SDK_IMGUI
		Z34_INT(eZ34Field::kVertexCount, c.get_vertex_count())
		Z34_INT(eZ34Field::kIndexCount, c.get_index_count())
		Z34_STRING(eZ34Field::kPath, c.get_path())
	#endif
		return false;
	}
	case eZirconComponentType::kzircon_component_camera:
		return z34_read_camera(*static_cast<zircon_component_camera*>(p_base), field, out);
	case eZirconComponentType::kzircon_component_sdk_camera:
	{
		auto& c = *static_cast<zircon_component_sdk_camera*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		return z34_read_camera(c.get_camera(), field, out);
	}
	case eZirconComponentType::kzircon_component_input:
		return z34_read_input(*static_cast<zircon_component_input*>(p_base), field, out);
	case eZirconComponentType::kzircon_component_sdk_input:
	{
		auto& c = *static_cast<zircon_component_sdk_input*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		return z34_read_input(c.get_input(), field, out);
	}
	case eZirconComponentType::kzircon_component_bounding_sphere:
	{
		auto& c = *static_cast<zircon_component_bounding_sphere*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_FLOAT(eZ34Field::kRadius, c.get_radius())
		Z34_FLOAT(eZ34Field::kCenterX, c.get_center()[0])
		return false;
	}
	case eZirconComponentType::kzircon_component_light:
	{
		auto& c = *static_cast<zircon_component_light*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_INT(eZ34Field::kLightType, static_cast<int>(c.get_light_type()))
		Z34_FLOAT(eZ34Field::kColorR, c.get_color(0))
		Z34_FLOAT(eZ34Field::kIntensity, c.get_intensity())
		Z34_FLOAT(eZ34Field::kRange, c.get_range())
		Z34_FLOAT(eZ34Field::kSpotInner, c.get_spot_inner_angle_degrees())
		Z34_FLOAT(eZ34Field::kSpotOuter, c.get_spot_outer_angle_degrees())
		Z34_BOOL(eZ34Field::kShadows, c.is_shadow_caster())
		return false;
	}
	case eZirconComponentType::kzircon_component_terrain_static:
	{
		auto& c = *static_cast<zircon_component_terrain_static*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_INT(eZ34Field::kHeightFormat, static_cast<int>(c.get_heightmap_format()))
		Z34_INT(eZ34Field::kResolutionX, c.get_resolution_x())
		Z34_INT(eZ34Field::kResolutionY, c.get_resolution_y())
		Z34_FLOAT(eZ34Field::kWorldX, c.get_world_size_x())
		Z34_FLOAT(eZ34Field::kWorldZ, c.get_world_size_z())
		Z34_FLOAT(eZ34Field::kHeightScale, c.get_height_scale())
		Z34_STRING(eZ34Field::kHeightmapPath, c.get_heightmap_path())
		return false;
	}
	case eZirconComponentType::kzircon_component_csg_primitive:
	{
		using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
		auto& c = *static_cast<zircon_component_csg_primitive*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_INT(eZ34Field::kPrimitiveType, static_cast<int>(c.get_primitive_type()))
		Z34_BOOL(eZ34Field::kSubtractive, c.is_subtractive())
		Z34_INT(eZ34Field::kMaterial, c.get_material_id())
		Z34_FLOAT(eZ34Field::kDimensionsX, traits_t::to_double(c.get_dimension(0)))
		Z34_FLOAT(eZ34Field::kPositionX, traits_t::to_double(c.get_position_axis(0)))
		if (field == eZ34Field::kRotationX)
		{
			out = z34_quat_value(
				static_cast<float>(traits_t::to_double(c.get_rotation_component(0))),
				static_cast<float>(traits_t::to_double(c.get_rotation_component(1))),
				static_cast<float>(traits_t::to_double(c.get_rotation_component(2))),
				static_cast<float>(traits_t::to_double(c.get_rotation_component(3))));
			return true;
		}
		return false;
	}
	case eZirconComponentType::kzircon_component_sdk_scene_name:
	{
		auto& c = *static_cast<zircon_component_sdk_scene_name*>(p_base);
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled())
		Z34_STRING(eZ34Field::kSceneName, c.get_name())
		return false;
	}
#define Z34_ENABLED_CASE(enum_value, class_name)                              \
	case enum_value: { auto& c = *static_cast<class_name*>(p_base);            \
		Z34_BOOL(eZ34Field::kEnabled, c.is_enabled()) return false; }
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_actor, zircon_component_actor)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_animation, zircon_component_animation)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_frustum, zircon_component_frustum)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_terrain_cbt, zircon_component_terrain_cbt)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_terrain_gcm, zircon_component_terrain_gcm)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_ui_surface, zircon_component_ui_surface)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_ui_camera, zircon_component_ui_camera)
	Z34_ENABLED_CASE(eZirconComponentType::kzircon_component_csg, zircon_component_csg)
#undef Z34_ENABLED_CASE
	default:
		return false;
	}
}

bool z34_prepare(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	if (!ctx.p_factory || !ctx.p_world || !ctx.p_main_manager ||
		!ctx.p_main_manager->GetGameManager())
		return false;
	const auto type = static_cast<eZirconComponentType>(step.m_params[0]);
	auto* p_console = ctx.p_main_manager->GetGameManager()->GetConsole();
	if (!p_console)
		return false;

	// Every workflow must also run standalone, not only after the View-menu
	// catalog has opened these windows during an --ui_test=all boot.
	p_console->Execute_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
		KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_SDK_ShowWindow),
		KUN_KOTEK KUN_KTK make_console_command_args(static_cast<int>(
			eZirconWindowIDs::kWindow_SDK_ObjectList)));
	p_console->Execute_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
		KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_SDK_ShowWindow),
		KUN_KOTEK KUN_KTK make_console_command_args(static_cast<int>(
			eZirconWindowIDs::kWindow_SDK_ComponentInspector)));

	KUN_KOTEK array_t<KUN_KOTEK entity_t, ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT> ids{};
	const KUN_KOTEK uint32_t count = ctx.p_factory->get_all_entities(
		ctx.p_world->get_ecs_context(), ctx.p_world->get_entity_count_max_limit(),
		ids.data(), ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);
	KUN_KOTEK entity_t entity = KUN_KOTEK KUN_KTK kInvalidECSEntity;
	const bool is_sdk = type == eZirconComponentType::kzircon_component_sdk_camera ||
		type == eZirconComponentType::kzircon_component_sdk_input;

	for (KUN_KOTEK uint32_t index = 0; index < count; ++index)
	{
		if (is_sdk && ctx.p_factory->has_component(ctx.p_world->get_ecs_context(),
				ids[index], type))
		{
			entity = ids[index];
			break;
		}
		if (!is_sdk && ctx.p_factory->has_component(ctx.p_world->get_ecs_context(),
				ids[index], eZirconComponentType::kzircon_component_sdk_scene_name))
		{
			auto* p_name = static_cast<zircon_component_sdk_scene_name*>(
				ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(),
					ids[index], eZirconComponentType::kzircon_component_sdk_scene_name));
			if (p_name && KUN_KOTEK KUN_KTK strncmp(p_name->get_name(), "z34", 3) == 0)
			{
				entity = ids[index];
				break;
			}
		}
	}

	auto create_component = [&](eZirconComponentType component_type) {
		p_console->Execute_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
			KUN_KOTEK KUN_CORE eConsoleCommandIndex::
				kConsoleCommand_SDK_CreateComponentForEntityByEnum),
			KUN_KOTEK KUN_KTK make_console_command_args(
				static_cast<KUN_KOTEK enum_base_t>(component_type),
				static_cast<KUN_KOTEK uint32_t>(entity.id)));
	};

	if (ecs_is_invalid_entity(entity))
	{
		p_console->Execute_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
			KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_SDK_CreateEntity));
		entity.id = probe_max_entity_id(ctx);
		if (is_sdk)
		{
			create_component(eZirconComponentType::kzircon_component_sdk_camera);
			create_component(eZirconComponentType::kzircon_component_sdk_input);
			create_component(eZirconComponentType::kzircon_component_transform);
		}
		else
		{
			create_component(eZirconComponentType::kzircon_component_sdk_scene_name);
			auto* p_name = static_cast<zircon_component_sdk_scene_name*>(
				ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(),
					entity, eZirconComponentType::kzircon_component_sdk_scene_name));
			if (p_name) p_name->set_name("z34");
		}
	}

	if (!ctx.p_factory->has_component(ctx.p_world->get_ecs_context(), entity, type))
	{
		if (type == eZirconComponentType::kzircon_component_transform ||
			type == eZirconComponentType::kzircon_component_animation)
		{
			if (!ctx.p_factory->has_component(ctx.p_world->get_ecs_context(), entity,
					eZirconComponentType::kzircon_component_geometry))
				create_component(eZirconComponentType::kzircon_component_geometry);
		}
		create_component(type);
	}

	ctx.scratch[2] = entity.id;
	if (ctx.p_ui_state)
		ctx.p_ui_state->set_selected_entity(entity);
	return ctx.p_factory->has_component(ctx.p_world->get_ecs_context(), entity, type);
}

bool z34_cleanup(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	(void)step;
	if (!ctx.p_factory || !ctx.p_world || !ctx.p_main_manager ||
		!ctx.p_main_manager->GetGameManager())
		return false;
	KUN_KOTEK array_t<KUN_KOTEK entity_t, ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT> ids{};
	const KUN_KOTEK uint32_t count = ctx.p_factory->get_all_entities(
		ctx.p_world->get_ecs_context(), ctx.p_world->get_entity_count_max_limit(),
		ids.data(), ZIRCON_DEF_WORLD_DEFAULT_ENTITY_COUNT);
	for (KUN_KOTEK uint32_t index = 0; index < count; ++index)
	{
		auto* p_name = static_cast<zircon_component_sdk_scene_name*>(
			ctx.p_factory->get_component_by_enum(ctx.p_world->get_ecs_context(),
				ids[index], eZirconComponentType::kzircon_component_sdk_scene_name));
		if (p_name && KUN_KOTEK KUN_KTK strncmp(p_name->get_name(), "z34", 3) == 0)
		{
			ctx.p_main_manager->GetGameManager()->GetConsole()->Execute_Command(
				static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
					KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_SDK_DeleteEntity),
				KUN_KOTEK KUN_KTK make_console_command_args(
					static_cast<KUN_KOTEK uint32_t>(ids[index].id)));
		}
	}
	return true;
}

bool z34_capture(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	return z34_read_field(ctx, static_cast<eZirconComponentType>(step.m_params[0]),
		static_cast<eZ34Field>(step.m_params[1]), ctx.scratch[0]);
}

bool z34_changed(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	KUN_KOTEK uint64_t current{};
	if (!z34_read_field(ctx, static_cast<eZirconComponentType>(step.m_params[0]),
			static_cast<eZ34Field>(step.m_params[1]), current) ||
		current == ctx.scratch[0])
	{
		KOTEK_MESSAGE("[ui-test]: Z34 field did not change: before={}, after={}",
			ctx.scratch[0], current);
		return false;
	}
	ctx.scratch[1] = current;
	return true;
}

bool z34_original(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	KUN_KOTEK uint64_t current{};
	const bool result = z34_read_field(ctx,
		static_cast<eZirconComponentType>(step.m_params[0]),
		static_cast<eZ34Field>(step.m_params[1]), current) &&
		current == ctx.scratch[0];
	if (!result)
		KOTEK_MESSAGE("[ui-test]: Z34 undo mismatch: expected={}, actual={}",
			ctx.scratch[0], current);
	return result;
}

bool z34_edited(zircon_ui_test_context_t& ctx,
	const zircon_ui_test_step_t& step)
{
	KUN_KOTEK uint64_t current{};
	const bool result = z34_read_field(ctx,
		static_cast<eZirconComponentType>(step.m_params[0]),
		static_cast<eZ34Field>(step.m_params[1]), current) &&
		current == ctx.scratch[1];
	if (!result)
		KOTEK_MESSAGE("[ui-test]: Z34 redo mismatch: expected={}, actual={}",
			ctx.scratch[1], current);
	return result;
}

constexpr zircon_ui_test_step_t z34_mouse_button(KUN_KOTEK uint16_t offset,
	const char* p_label, bool is_down)
{
	return {offset, eZirconUiTestStepAction::kMouseButtonOnWidget,
		ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, "Component Inspector", p_label,
		nullptr, is_down ? "drag press" : "drag release", {0, is_down ? 1 : 0, 0}};
}

constexpr zircon_ui_test_step_t z34_mouse_delta(KUN_KOTEK uint16_t offset,
	const char* p_label, KUN_KOTEK int32_t delta_x = 24)
{
	return {offset, eZirconUiTestStepAction::kMouseMoveBy,
		ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, "Component Inspector", p_label,
		nullptr, "drag horizontally", {delta_x, 0, 0}};
}

constexpr zircon_ui_test_step_t z34_char(KUN_KOTEK uint16_t offset)
{
	return {offset, eZirconUiTestStepAction::kCharInput,
		ZIRCON_DEF_UI_TEST_STEP_FLAG_NONE, nullptr, nullptr, nullptr,
		"type one character", {'X', 0, 0}};
}

#define Z34_CAPTURE(T, type, field)                                            \
	st_probe((T), &z34_capture, "capture the original field value",             \
		static_cast<KUN_KOTEK int32_t>(type), static_cast<KUN_KOTEK int32_t>(field))
#define Z34_CHANGED(T, type, field)                                            \
	st_probe((T), &z34_changed, "the UI interaction changed and captured the field", \
		static_cast<KUN_KOTEK int32_t>(type), static_cast<KUN_KOTEK int32_t>(field))
#define Z34_ORIGINAL(T, type, field)                                           \
	st_probe((T), &z34_original, "undo restored the exact original field",       \
		static_cast<KUN_KOTEK int32_t>(type), static_cast<KUN_KOTEK int32_t>(field))
#define Z34_EDITED(T, type, field)                                             \
	st_probe((T), &z34_edited, "redo restored the exact edited field",           \
		static_cast<KUN_KOTEK int32_t>(type), static_cast<KUN_KOTEK int32_t>(field))
#define Z34_UNDO_REDO(T, type, field)                                          \
	st_click((T) + 14, kTopBar, _kTopBarMenuEdit, "open Edit for field undo"), \
	st_wait((T) + 18, kTopBar, "Undo", 0, "Undo is visible"),                  \
	st_click((T) + 19, kTopBar, "Undo", "undo the field edit"),                \
	Z34_ORIGINAL((T) + 26, type, field),                                       \
	st_click((T) + 28, kTopBar, _kTopBarMenuEdit, "open Edit for field redo"), \
	st_wait((T) + 32, kTopBar, "Redo", 0, "Redo is visible"),                  \
	st_click((T) + 33, kTopBar, "Redo", "redo the field edit"),                \
	Z34_EDITED((T) + 40, type, field)

#define Z34_FIELD_NUMERIC(label, type, field, N) Z34_FIELD_NUMERIC_I(label, type, field, N)
#define Z34_FIELD_NUMERIC_I(label, type, field, N) Z34_FIELD_NUMERIC_II(label, type, field, N)
#define Z34_FIELD_NUMERIC_II(label, type, field, N)                            \
	st_focus(((N) * 80 + 18), kComponentInspector, "raise the inspector for the field"), \
	Z34_CAPTURE(((N) * 80 + 20), type, field),                     \
	z34_mouse_button(((N) * 80 + 22), label, true),                \
	z34_mouse_delta(((N) * 80 + 24), label),                       \
	z34_mouse_button(((N) * 80 + 26), label, false),               \
	Z34_CHANGED(((N) * 80 + 32), type, field),                     \
	Z34_UNDO_REDO(((N) * 80 + 20), type, field)

#define Z34_FIELD_NUMERIC_NEGATIVE(label, type, field, N) Z34_FIELD_NUMERIC_NEGATIVE_I(label, type, field, N)
#define Z34_FIELD_NUMERIC_NEGATIVE_I(label, type, field, N) Z34_FIELD_NUMERIC_NEGATIVE_II(label, type, field, N)
#define Z34_FIELD_NUMERIC_NEGATIVE_II(label, type, field, N)                   \
	st_focus(((N) * 80 + 18), kComponentInspector, "raise the inspector for the field"), \
	Z34_CAPTURE(((N) * 80 + 20), type, field),                     \
	z34_mouse_button(((N) * 80 + 22), label, true),                \
	z34_mouse_delta(((N) * 80 + 24), label, -24),                  \
	z34_mouse_button(((N) * 80 + 26), label, false),               \
	Z34_CHANGED(((N) * 80 + 32), type, field),                     \
	Z34_UNDO_REDO(((N) * 80 + 20), type, field)

#define Z34_FIELD_BOOL(label, type, field, N) Z34_FIELD_BOOL_I(label, type, field, N)
#define Z34_FIELD_BOOL_I(label, type, field, N) Z34_FIELD_BOOL_II(label, type, field, N)
#define Z34_FIELD_BOOL_II(label, type, field, N)                               \
	st_focus(((N) * 80 + 18), kComponentInspector, "raise the inspector for the field"), \
	Z34_CAPTURE(((N) * 80 + 20), type, field),                     \
	st_click(((N) * 80 + 22), kComponentInspector, label,          \
		"toggle the component field"),                                         \
	Z34_CHANGED(((N) * 80 + 28), type, field),                     \
	Z34_UNDO_REDO(((N) * 80 + 20), type, field)

#define Z34_FIELD_COMBO(label, option, type, field, N) Z34_FIELD_COMBO_I(label, option, type, field, N)
#define Z34_FIELD_COMBO_I(label, option, type, field, N) Z34_FIELD_COMBO_II(label, option, type, field, N)
#define Z34_FIELD_COMBO_II(label, option, type, field, N)                      \
	st_focus(((N) * 80 + 18), kComponentInspector, "raise the inspector for the field"), \
	Z34_CAPTURE(((N) * 80 + 20), type, field),                     \
	st_click(((N) * 80 + 22), kComponentInspector, label,          \
		"open the field combo"),                                               \
	st_wait(((N) * 80 + 26), kComponentInspector, option, 60,      \
		"the alternative enum value is visible"),                              \
	st_click(((N) * 80 + 27), kComponentInspector, option,         \
		"select the alternative enum value"),                                  \
	Z34_CHANGED(((N) * 80 + 33), type, field),                     \
	Z34_UNDO_REDO(((N) * 80 + 20), type, field)

#define Z34_FIELD_TEXT(label, type, field, N) Z34_FIELD_TEXT_I(label, type, field, N)
#define Z34_FIELD_TEXT_I(label, type, field, N) Z34_FIELD_TEXT_II(label, type, field, N)
#define Z34_FIELD_TEXT_II(label, type, field, N)                               \
	st_focus(((N) * 80 + 18), kComponentInspector, "raise the inspector for the field"), \
	Z34_CAPTURE(((N) * 80 + 20), type, field),                     \
	st_click(((N) * 80 + 22), kComponentInspector, label,          \
		"activate the text field"),                                            \
	z34_char(((N) * 80 + 26)),                                     \
	Z34_CHANGED(((N) * 80 + 32), type, field),                     \
	st_key(((N) * 80 + 34), 257, "commit text with Enter"),        \
	st_click(((N) * 80 + 36), kTopBar, _kTopBarMenuEdit,          \
		"open Edit for text undo"),                                            \
	st_wait(((N) * 80 + 40), kTopBar, "Undo", 0, "Undo is visible"), \
	st_click(((N) * 80 + 41), kTopBar, "Undo", "undo text"),        \
	Z34_ORIGINAL(((N) * 80 + 48), type, field),                     \
	st_click(((N) * 80 + 50), kTopBar, _kTopBarMenuEdit,          \
		"open Edit for text redo"),                                            \
	st_wait(((N) * 80 + 54), kTopBar, "Redo", 0, "Redo is visible"), \
	st_click(((N) * 80 + 55), kTopBar, "Redo", "redo text"),        \
	Z34_EDITED(((N) * 80 + 62), type, field),                       \
	st_click(((N) * 80 + 64), kTopBar, _kTopBarMenuEdit,          \
		"restore the original asset path after the redo proof"),                \
	st_wait(((N) * 80 + 68), kTopBar, "Undo", 0, "Undo is visible"), \
	st_click(((N) * 80 + 69), kTopBar, "Undo", "restore original text"), \
	Z34_ORIGINAL(((N) * 80 + 76), type, field)

#define Z34_PRELUDE(type, component_name)                                      \
	st_probe(0, &z34_prepare, "create or reuse the component fixture",          \
		static_cast<KUN_KOTEK int32_t>(type), 0),                              \
	st_focus(8, kComponentInspector, "raise the inspector"),                   \
	st_wait(9, kComponentInspector, "component:" component_name, 60,          \
		"the present component row is visible"),                               \
	st_click(10, kComponentInspector, "component:" component_name,            \
		"show the component fields")

#define Z34_CASE_ENTRY(name, table)                                            \
	{name, table, static_cast<KUN_KOTEK uint16_t>(sizeof(table) /               \
		sizeof(zircon_ui_test_step_t)), 2000}

const zircon_ui_test_step_t _kSteps_z34_transform[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_transform, "zircon_component_transform"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_transform, eZ34Field::kEnabled, 0),
	Z34_FIELD_NUMERIC("Position", eZirconComponentType::kzircon_component_transform, eZ34Field::kPositionX, 1),
	Z34_FIELD_NUMERIC("Scale", eZirconComponentType::kzircon_component_transform, eZ34Field::kScaleX, 2),
	Z34_FIELD_NUMERIC_NEGATIVE("Rotation Quaternion", eZirconComponentType::kzircon_component_transform, eZ34Field::kRotationX, 3),
};

const zircon_ui_test_step_t _kSteps_z34_geometry[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_geometry, "zircon_component_geometry"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_geometry, eZ34Field::kEnabled, 0),
	Z34_FIELD_BOOL("Visible", eZirconComponentType::kzircon_component_geometry, eZ34Field::kVisible, 1),
	Z34_FIELD_COMBO("Geometry Type", "Triangle", eZirconComponentType::kzircon_component_geometry, eZ34Field::kGeometryType, 2),
	Z34_FIELD_TEXT("Mesh Name", eZirconComponentType::kzircon_component_geometry, eZ34Field::kMeshName, 3),
	Z34_FIELD_NUMERIC("Vertex Count", eZirconComponentType::kzircon_component_geometry, eZ34Field::kVertexCount, 4),
	Z34_FIELD_NUMERIC("Index Count", eZirconComponentType::kzircon_component_geometry, eZ34Field::kIndexCount, 5),
	Z34_FIELD_TEXT("Path", eZirconComponentType::kzircon_component_geometry, eZ34Field::kPath, 6),
};

#define Z34_CAMERA_FIELDS(type, N)                                             \
	Z34_FIELD_BOOL("Camera Enabled", type, eZ34Field::kCameraEnabled, N),      \
	Z34_FIELD_NUMERIC("Near Plane", type, eZ34Field::kNear, N + 1),            \
	Z34_FIELD_NUMERIC("Far Plane", type, eZ34Field::kFar, N + 2),              \
	Z34_FIELD_NUMERIC("Field Of View", type, eZ34Field::kFov, N + 3),          \
	Z34_FIELD_NUMERIC("Yaw", type, eZ34Field::kYaw, N + 4),                    \
	Z34_FIELD_NUMERIC("Pitch", type, eZ34Field::kPitch, N + 5),                \
	Z34_FIELD_NUMERIC("Front", type, eZ34Field::kFrontX, N + 6),               \
	Z34_FIELD_NUMERIC("Up", type, eZ34Field::kUpX, N + 7),                     \
	Z34_FIELD_NUMERIC_NEGATIVE("Rotation Quaternion", type, eZ34Field::kRotationX, N + 8)

const zircon_ui_test_step_t _kSteps_z34_camera[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_camera, "zircon_component_camera"),
	Z34_CAMERA_FIELDS(eZirconComponentType::kzircon_component_camera, 0),
};

const zircon_ui_test_step_t _kSteps_z34_sdk_camera[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_sdk_camera, "zircon_component_sdk_camera"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_sdk_camera, eZ34Field::kEnabled, 0),
	Z34_CAMERA_FIELDS(eZirconComponentType::kzircon_component_sdk_camera, 1),
};

#define Z34_INPUT_FIELDS(type, N)                                              \
	Z34_FIELD_BOOL("Input Enabled", type, eZ34Field::kInputEnabled, N),        \
	Z34_FIELD_NUMERIC("Sensitivity", type, eZ34Field::kSensitivity, N + 1),    \
	Z34_FIELD_BOOL("Invert Mouse X", type, eZ34Field::kInvertX, N + 2),        \
	Z34_FIELD_BOOL("Invert Mouse Y", type, eZ34Field::kInvertY, N + 3)

const zircon_ui_test_step_t _kSteps_z34_input[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_input, "zircon_component_input"),
	Z34_INPUT_FIELDS(eZirconComponentType::kzircon_component_input, 0),
};

const zircon_ui_test_step_t _kSteps_z34_sdk_input[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_sdk_input, "zircon_component_sdk_input"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_sdk_input, eZ34Field::kEnabled, 0),
	Z34_INPUT_FIELDS(eZirconComponentType::kzircon_component_sdk_input, 1),
};

const zircon_ui_test_step_t _kSteps_z34_bounding_sphere[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_bounding_sphere, "zircon_component_bounding_sphere"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_bounding_sphere, eZ34Field::kEnabled, 0),
	Z34_FIELD_NUMERIC("Radius", eZirconComponentType::kzircon_component_bounding_sphere, eZ34Field::kRadius, 1),
	Z34_FIELD_NUMERIC("Center", eZirconComponentType::kzircon_component_bounding_sphere, eZ34Field::kCenterX, 2),
};

const zircon_ui_test_step_t _kSteps_z34_light[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_light, "zircon_component_light"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_light, eZ34Field::kEnabled, 0),
	Z34_FIELD_COMBO("Light Type", "Directional", eZirconComponentType::kzircon_component_light, eZ34Field::kLightType, 1),
	Z34_FIELD_NUMERIC_NEGATIVE("Color", eZirconComponentType::kzircon_component_light, eZ34Field::kColorR, 2),
	Z34_FIELD_NUMERIC("Intensity", eZirconComponentType::kzircon_component_light, eZ34Field::kIntensity, 3),
	Z34_FIELD_NUMERIC("Range", eZirconComponentType::kzircon_component_light, eZ34Field::kRange, 4),
	Z34_FIELD_NUMERIC("Spot Inner Angle", eZirconComponentType::kzircon_component_light, eZ34Field::kSpotInner, 5),
	Z34_FIELD_NUMERIC("Spot Outer Angle", eZirconComponentType::kzircon_component_light, eZ34Field::kSpotOuter, 6),
	Z34_FIELD_BOOL("Cast Shadows", eZirconComponentType::kzircon_component_light, eZ34Field::kShadows, 7),
};

const zircon_ui_test_step_t _kSteps_z34_terrain[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_terrain_static, "zircon_component_terrain_static"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kEnabled, 0),
	Z34_FIELD_COMBO("Heightmap Format", "Gray 16 LE", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kHeightFormat, 1),
	Z34_FIELD_NUMERIC("Resolution X", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kResolutionX, 2),
	Z34_FIELD_NUMERIC("Resolution Y", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kResolutionY, 3),
	Z34_FIELD_NUMERIC("World Size X", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kWorldX, 4),
	Z34_FIELD_NUMERIC("World Size Z", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kWorldZ, 5),
	Z34_FIELD_NUMERIC("Height Scale", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kHeightScale, 6),
	Z34_FIELD_TEXT("Heightmap Path", eZirconComponentType::kzircon_component_terrain_static, eZ34Field::kHeightmapPath, 7),
};

const zircon_ui_test_step_t _kSteps_z34_csg_primitive[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_csg_primitive, "zircon_component_csg_primitive"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kEnabled, 0),
	Z34_FIELD_COMBO("Primitive Type", "Wedge", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kPrimitiveType, 1),
	Z34_FIELD_BOOL("Subtractive", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kSubtractive, 2),
	Z34_FIELD_NUMERIC("Material", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kMaterial, 3),
	Z34_FIELD_NUMERIC("Dimensions", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kDimensionsX, 4),
	Z34_FIELD_NUMERIC("Position", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kPositionX, 5),
	Z34_FIELD_NUMERIC_NEGATIVE("Rotation Quaternion", eZirconComponentType::kzircon_component_csg_primitive, eZ34Field::kRotationX, 6),
};

const zircon_ui_test_step_t _kSteps_z34_scene_name[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_sdk_scene_name, "zircon_component_sdk_scene_name"),
	Z34_FIELD_BOOL("Enabled", eZirconComponentType::kzircon_component_sdk_scene_name, eZ34Field::kEnabled, 0),
	Z34_FIELD_TEXT("Scene Name", eZirconComponentType::kzircon_component_sdk_scene_name, eZ34Field::kSceneName, 1),
};

#define Z34_ENABLED_TEST(variable, enum_value, class_name)                     \
	const zircon_ui_test_step_t variable[] = {                                 \
		Z34_PRELUDE(enum_value, #class_name),                                 \
		Z34_FIELD_BOOL("Enabled", enum_value, eZ34Field::kEnabled, 0),        \
	}

Z34_ENABLED_TEST(_kSteps_z34_actor, eZirconComponentType::kzircon_component_actor, zircon_component_actor);
Z34_ENABLED_TEST(_kSteps_z34_animation, eZirconComponentType::kzircon_component_animation, zircon_component_animation);
Z34_ENABLED_TEST(_kSteps_z34_frustum, eZirconComponentType::kzircon_component_frustum, zircon_component_frustum);
Z34_ENABLED_TEST(_kSteps_z34_terrain_cbt, eZirconComponentType::kzircon_component_terrain_cbt, zircon_component_terrain_cbt);
Z34_ENABLED_TEST(_kSteps_z34_terrain_gcm, eZirconComponentType::kzircon_component_terrain_gcm, zircon_component_terrain_gcm);
Z34_ENABLED_TEST(_kSteps_z34_ui_surface, eZirconComponentType::kzircon_component_ui_surface, zircon_component_ui_surface);
Z34_ENABLED_TEST(_kSteps_z34_ui_camera, eZirconComponentType::kzircon_component_ui_camera, zircon_component_ui_camera);
Z34_ENABLED_TEST(_kSteps_z34_csg, eZirconComponentType::kzircon_component_csg, zircon_component_csg);

const zircon_ui_test_step_t _kSteps_z34_sdk_delete_restore[] = {
	Z34_PRELUDE(eZirconComponentType::kzircon_component_sdk_input, "zircon_component_sdk_input"),
	st_click(16, kComponentInspector, "Delete component from list box", "delete sdk_input"),
	st_probe(24, &probe_assert_component_on_scratch_entity, "sdk_input was deleted", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_input), 0),
	st_click(26, kTopBar, _kTopBarMenuEdit, "open Edit for sdk_input undo"),
	st_wait(30, kTopBar, "Undo", 0, "Undo is visible"),
	st_click(31, kTopBar, "Undo", "restore sdk_input"),
	st_probe(39, &probe_assert_component_on_scratch_entity, "sdk_input was restored safely", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_input), 1),
	st_click(41, kTopBar, _kTopBarMenuEdit, "open Edit for sdk_input redo"),
	st_wait(45, kTopBar, "Redo", 0, "Redo is visible"),
	st_click(46, kTopBar, "Redo", "delete sdk_input again"),
	st_probe(54, &probe_assert_component_on_scratch_entity, "sdk_input redo deleted it", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_input), 0),
	st_click(56, kTopBar, _kTopBarMenuEdit, "open Edit to restore sdk_input"),
	st_wait(60, kTopBar, "Undo", 0, "Undo is visible"),
	st_click(61, kTopBar, "Undo", "leave sdk_input restored"),
	st_probe(69, &probe_assert_component_on_scratch_entity, "sdk_input remains available", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_input), 1),
	st_wait(72, kComponentInspector, "component:zircon_component_sdk_camera", 60,
		"the sdk_camera row is visible"),
	st_click(73, kComponentInspector, "component:zircon_component_sdk_camera", "select sdk_camera"),
	st_click(79, kComponentInspector, "Delete component from list box", "delete sdk_camera"),
	st_probe(87, &probe_assert_component_on_scratch_entity, "sdk_camera was deleted", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_camera), 0),
	st_click(89, kTopBar, _kTopBarMenuEdit, "open Edit for sdk_camera undo"),
	st_wait(93, kTopBar, "Undo", 0, "Undo is visible"),
	st_click(94, kTopBar, "Undo", "restore sdk_camera"),
	st_probe(102, &probe_assert_component_on_scratch_entity, "sdk_camera was restored safely", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_camera), 1),
	st_click(104, kTopBar, _kTopBarMenuEdit, "open Edit for sdk_camera redo"),
	st_wait(108, kTopBar, "Redo", 0, "Redo is visible"),
	st_click(109, kTopBar, "Redo", "delete sdk_camera again"),
	st_probe(117, &probe_assert_component_on_scratch_entity, "sdk_camera redo deleted it", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_camera), 0),
	st_click(119, kTopBar, _kTopBarMenuEdit, "open Edit to restore sdk_camera"),
	st_wait(123, kTopBar, "Undo", 0, "Undo is visible"),
	st_click(124, kTopBar, "Undo", "leave sdk_camera restored"),
	st_probe(132, &probe_assert_component_on_scratch_entity, "sdk_camera remains available", 2,
		static_cast<KUN_KOTEK int32_t>(eZirconComponentType::kzircon_component_sdk_camera), 1),
	st_probe(140, &z34_cleanup, "remove the shared fixture before unrelated suites"),
};

#define ZIRCON_Z34_TEST_CASES                                                  \
	Z34_CASE_ENTRY("component_fields_transform", _kSteps_z34_transform),      \
	Z34_CASE_ENTRY("component_fields_geometry", _kSteps_z34_geometry),        \
	Z34_CASE_ENTRY("component_fields_camera", _kSteps_z34_camera),            \
	Z34_CASE_ENTRY("component_fields_sdk_camera", _kSteps_z34_sdk_camera),    \
	Z34_CASE_ENTRY("component_fields_input", _kSteps_z34_input),              \
	Z34_CASE_ENTRY("component_fields_sdk_input", _kSteps_z34_sdk_input),      \
	Z34_CASE_ENTRY("component_fields_bounding_sphere", _kSteps_z34_bounding_sphere), \
	Z34_CASE_ENTRY("component_fields_light", _kSteps_z34_light),              \
	Z34_CASE_ENTRY("component_fields_terrain_static", _kSteps_z34_terrain),   \
	Z34_CASE_ENTRY("component_fields_csg_primitive", _kSteps_z34_csg_primitive), \
	Z34_CASE_ENTRY("component_fields_scene_name", _kSteps_z34_scene_name),    \
	Z34_CASE_ENTRY("component_fields_actor", _kSteps_z34_actor),              \
	Z34_CASE_ENTRY("component_fields_animation", _kSteps_z34_animation),      \
	Z34_CASE_ENTRY("component_fields_frustum", _kSteps_z34_frustum),          \
	Z34_CASE_ENTRY("component_fields_terrain_cbt", _kSteps_z34_terrain_cbt),  \
	Z34_CASE_ENTRY("component_fields_terrain_gcm", _kSteps_z34_terrain_gcm),  \
	Z34_CASE_ENTRY("component_fields_ui_surface", _kSteps_z34_ui_surface),    \
	Z34_CASE_ENTRY("component_fields_ui_camera", _kSteps_z34_ui_camera),      \
	Z34_CASE_ENTRY("component_fields_csg", _kSteps_z34_csg),                \
	Z34_CASE_ENTRY("component_sdk_delete_restore", _kSteps_z34_sdk_delete_restore)
