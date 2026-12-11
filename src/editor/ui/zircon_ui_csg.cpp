#include "zircon_ui_csg.h"

#include "../../ecs/zircon_factory.h"
#include "../../ecs/zircon_component_csg.h"
#include "../../ecs/zircon_component_csg_primitive.h"
#include "../../ecs/zircon_csg_brush_edit.h"
#include "../../world/zircon_world.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_editor_command_history_interface.h"
#include "../commands/zircon_command_csg_create_primitive.h"
#include "../commands/zircon_command_csg_delete_primitive.h"
#include "../commands/zircon_command_csg_edit_primitive.h"
#include "../../core/zircon_editor_ui_state_interface.h"
#include "zircon_ui_test_harness.h"

#include <cmath>

namespace
{
	const char* zircon_csg_type_name(eZirconCsgPrimitiveType type) noexcept
	{
		switch (type)
		{
		case eZirconCsgPrimitiveType::kBox:
			return "box";
		case eZirconCsgPrimitiveType::kWedge:
			return "wedge";
		case eZirconCsgPrimitiveType::kCylinder:
			return "cylinder";
		default:
			return "unknown";
		}
	}
} // namespace

zircon_editor_ui_window_csg::zircon_editor_ui_window_csg(
	zircon_session_editor_manager_interface* p_manager_session_editor,
	KUN_KOTEK KUN_CORE ktkConsole* p_console, zircon_factory* p_factory,
	zircon_ui_test_widget_registry* p_widget_registry) :
	m_is_show_window{true},
	m_selected_primitive_id{KUN_KOTEK KUN_KTK kInvalidECSEntity},
	m_p_manager_session_editor{p_manager_session_editor},
	m_p_console{p_console}, m_p_factory{p_factory}, m_p_imgui_wrapper{},
	m_p_widget_registry{p_widget_registry}, m_material_id{},
	m_is_subtractive{}
{
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		this->m_dimensions[axis] = 2.0f;
		this->m_position[axis] = 0.0f;
		this->m_rotation[axis] = 0.0f;
	}
	this->m_rotation[3] = 1.0f;

	KOTEK_ASSERT(p_manager_session_editor,
		"a valid editor session manager is required");
	KOTEK_ASSERT(p_console, "a valid console is required");
	KOTEK_ASSERT(p_factory, "a valid factory is required");
}

zircon_editor_ui_window_csg::~zircon_editor_ui_window_csg(void) {}

void zircon_editor_ui_window_csg::Initialize(void) {}

void zircon_editor_ui_window_csg::Shutdown(void) {}

zircon_session_editor_interface* zircon_editor_ui_window_csg::get_session(
	void) const noexcept
{
	if (!this->m_p_manager_session_editor)
		return nullptr;

	return this->m_p_manager_session_editor->get_session(
		this->m_p_manager_session_editor->get_current_session_id());
}

zircon_world* zircon_editor_ui_window_csg::get_world(void) const noexcept
{
	zircon_session_editor_interface* p_session = this->get_session();
	return p_session ? p_session->get_world() : nullptr;
}

zircon_component_csg* zircon_editor_ui_window_csg::get_selected_compound(
	void) const noexcept
{
	zircon_session_editor_interface* p_session = this->get_session();
	zircon_world* p_world = this->get_world();

	if (!p_session || !p_world || !p_session->get_ui_state())
		return nullptr;

	const KUN_KOTEK entity_t id = p_session->get_ui_state()->get_selected_entity();

	if (!this->m_p_factory->is_valid_entity(
			p_world->get_ecs_context(), id))
	{
		return nullptr;
	}

	return static_cast<zircon_component_csg*>(
		this->m_p_factory->get_component_by_enum(p_world->get_ecs_context(), id,
			eZirconComponentType::kzircon_component_csg));
}

zircon_component_csg_primitive*
zircon_editor_ui_window_csg::get_selected_primitive(void) const noexcept
{
	zircon_component_csg* p_compound = this->get_selected_compound();
	zircon_world* p_world = this->get_world();

	if (!p_compound || !p_world ||
		!p_compound->has_primitive_entity(this->m_selected_primitive_id))
	{
		return nullptr;
	}

	return static_cast<zircon_component_csg_primitive*>(
		this->m_p_factory->get_component_by_enum(p_world->get_ecs_context(),
			this->m_selected_primitive_id,
			eZirconComponentType::kzircon_component_csg_primitive));
}

void zircon_editor_ui_window_csg::create_compound(void) noexcept
{
	zircon_session_editor_interface* p_session = this->get_session();
	zircon_world* p_world = this->get_world();

	if (!p_session || !p_world || !this->m_p_console)
		return;

	this->m_p_console->Execute_Command(
		static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
			KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_SDK_CreateEntity));

	KUN_KOTEK entity_t newest = KUN_KOTEK KUN_KTK kInvalidECSEntity;

	for (KUN_KOTEK uint32_t raw_id = 0;
		 raw_id < p_world->get_entity_count_max_limit(); ++raw_id)
	{
		const KUN_KOTEK entity_t id{raw_id};

		if (this->m_p_factory->is_valid_entity(p_world->get_ecs_context(), id))
			newest = id;
	}

	if (ecs_is_invalid_entity(newest))
		return;

	this->m_p_console->Execute_Command(
		static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
			KUN_KOTEK KUN_CORE eConsoleCommandIndex::
				kConsoleCommand_SDK_CreateComponentForEntityByName),
		KUN_KOTEK KUN_KTK make_console_command_args(
			"zircon_component_csg",
			static_cast<KUN_KOTEK uint32_t>(newest.id)));

	p_session->get_ui_state()->set_selected_entity(newest);
	this->m_selected_primitive_id = KUN_KOTEK KUN_KTK kInvalidECSEntity;
}

void zircon_editor_ui_window_csg::create_primitive(
	eZirconCsgPrimitiveType type) noexcept
{
	zircon_component_csg* p_compound = this->get_selected_compound();
	zircon_session_editor_interface* p_session = this->get_session();

	if (!p_compound || !p_session)
		return;

	zircon_editor_command_history_interface* p_history = p_session->get_command_history();
	const KUN_KOTEK entity_t compound_id =
		p_session->get_ui_state()->get_selected_entity();

	if (!p_history)
		return;

	const double dimensions[3] = {2.0, 2.0, 2.0};
	const double position[3] = {0.0, 0.0, 0.0};
	const double rotation[4] = {0.0, 0.0, 0.0, 1.0};

	unsigned char* p_memory = p_history->allocate_memory_for_command(
		sizeof(zircon_command_csg_create_primitive),
		"zircon_command_csg_create_primitive");

	auto* p_command = new (p_memory) zircon_command_csg_create_primitive(
		this->m_p_manager_session_editor, this->m_p_factory, compound_id, type,
		dimensions, position, rotation, 0,
		static_cast<KUN_KOTEK uint16_t>(this->m_material_id));

	p_history->ExecuteCommand(p_command);
	this->m_selected_primitive_id = p_command->GetEntityID();
}

void zircon_editor_ui_window_csg::delete_selected_primitive(void) noexcept
{
	zircon_component_csg* p_compound = this->get_selected_compound();
	zircon_component_csg_primitive* p_primitive = this->get_selected_primitive();
	zircon_session_editor_interface* p_session = this->get_session();

	if (!p_compound || !p_primitive || !p_session)
		return;

	zircon_editor_command_history_interface* p_history = p_session->get_command_history();

	if (!p_history)
		return;

	unsigned char* p_memory = p_history->allocate_memory_for_command(
		sizeof(zircon_command_csg_delete_primitive),
		"zircon_command_csg_delete_primitive");

	auto* p_command = new (p_memory) zircon_command_csg_delete_primitive(
		this->m_p_manager_session_editor, this->m_p_factory,
		p_session->get_ui_state()->get_selected_entity(),
		this->m_selected_primitive_id);

	p_history->ExecuteCommand(p_command);
	this->m_selected_primitive_id = KUN_KOTEK KUN_KTK kInvalidECSEntity;
}

void zircon_editor_ui_window_csg::commit_subtractive(
	bool is_subtractive) noexcept
{
	this->m_is_subtractive = is_subtractive;
	this->commit_edit();
}

void zircon_editor_ui_window_csg::commit_edit(void) noexcept
{
	zircon_component_csg_primitive* p_primitive = this->get_selected_primitive();
	zircon_session_editor_interface* p_session = this->get_session();

	if (!p_primitive || !p_session)
		return;

	zircon_editor_command_history_interface* p_history = p_session->get_command_history();

	if (!p_history)
		return;

	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
	zircon_component_csg_primitive edited = *p_primitive;

	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		edited.set_dimension(axis, traits_t::from_double(this->m_dimensions[axis]));
		edited.set_position_axis(axis,
			traits_t::from_double(this->m_position[axis]));
	}

	float rotation_length_squared = 0.0f;

	for (float component : this->m_rotation)
		rotation_length_squared += component * component;

	if (rotation_length_squared > 1e-8f)
	{
		const float inverse_length = 1.0f / KUN_KOTEK KUN_KTK sqrt(rotation_length_squared);

		for (KUN_KOTEK uint8_t component = 0; component < 4; ++component)
		{
			edited.set_rotation_component(component,
				traits_t::from_double(this->m_rotation[component] * inverse_length));
		}
	}
	else
	{
		edited.set_rotation(traits_t::from_double(0.0), traits_t::from_double(0.0),
			traits_t::from_double(0.0), traits_t::from_double(1.0));
	}

	edited.set_material_id(static_cast<KUN_KOTEK uint16_t>(this->m_material_id));
	edited.set_subtractive(this->m_is_subtractive);

	this->commit_component(edited);
}

void zircon_editor_ui_window_csg::commit_component(
	const zircon_component_csg_primitive& edited) noexcept
{
	zircon_session_editor_interface* p_session = this->get_session();

	if (!p_session || !p_session->get_command_history())
		return;

	zircon_command_text_state state_after;

	if (state_after.capture(
			const_cast<zircon_component_csg_primitive*>(&edited)) == false)
	{
		KOTEK_MESSAGE_ERROR(
			"[csg] edited brush state exceeded the bounded JSON schema");
		return;
	}

	unsigned char* p_memory = p_session->get_command_history()
		->allocate_memory_for_command(sizeof(zircon_command_csg_edit_primitive),
			"zircon_command_csg_edit_primitive");

	auto* p_command = new (p_memory) zircon_command_csg_edit_primitive(
		this->m_p_manager_session_editor, this->m_p_factory,
		p_session->get_ui_state()->get_selected_entity(),
		this->m_selected_primitive_id, state_after);

	p_session->get_command_history()->ExecuteCommand(p_command);
}

zircon_editor_modelling_state_t*
zircon_editor_ui_window_csg::get_modelling_state(void) const noexcept
{
	zircon_session_editor_interface* p_session = this->get_session();
	return p_session && p_session->get_ui_state()
		? &p_session->get_ui_state()->get_modelling_state()
		: nullptr;
}

void zircon_editor_ui_window_csg::create_subtractive_primitive(
	const zircon_csg_brush_t<zircon_csg_scalar_t>& brush) noexcept
{
	zircon_component_csg_primitive* p_source = this->get_selected_primitive();
	zircon_session_editor_interface* p_session = this->get_session();
	if (!p_source || !p_session || !p_session->get_command_history())
		return;

	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
	double dimensions[3];
	double position[3];
	double rotation[4];
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		dimensions[axis] = traits_t::to_double(p_source->get_dimension(axis));
		position[axis] = traits_t::to_double(p_source->get_position_axis(axis));
	}
	for (KUN_KOTEK uint8_t component = 0; component < 4; ++component)
	{
		rotation[component] =
			traits_t::to_double(p_source->get_rotation_component(component));
	}

	zircon_editor_command_history_interface* p_history =
		p_session->get_command_history();
	unsigned char* p_memory = p_history->allocate_memory_for_command(
		sizeof(zircon_command_csg_create_primitive),
		"zircon_command_csg_create_primitive");
	auto* p_command = new (p_memory) zircon_command_csg_create_primitive(
		this->m_p_manager_session_editor, this->m_p_factory,
		p_session->get_ui_state()->get_selected_entity(),
		p_source->get_primitive_type(), dimensions, position, rotation,
		static_cast<KUN_KOTEK uint8_t>(p_source->get_operation_flags() |
			zircon_DEF_CSG_OPERATION_SUBTRACTIVE),
		p_source->get_material_id(), &brush);

	p_history->ExecuteCommand(p_command);
	this->m_selected_primitive_id = p_command->GetEntityID();
	this->m_is_subtractive = true;
	if (zircon_editor_modelling_state_t* p_state = this->get_modelling_state())
	{
		p_state->m_selected_primitive_id = this->m_selected_primitive_id.id;
		p_state->m_selected_face = 0;
		p_state->m_selected_face_b = 1;
	}
}

void zircon_editor_ui_window_csg::apply_mesh_operation(void) noexcept
{
	zircon_component_csg_primitive* p_primitive = this->get_selected_primitive();
	zircon_editor_modelling_state_t* p_state = this->get_modelling_state();

	if (!p_primitive || !p_state)
		return;

	zircon_component_csg_primitive edited = *p_primitive;

	if (edited.use_custom_brush() == false)
	{
		zircon_csg_primitive_desc_t<zircon_csg_scalar_t> desc{};
		p_primitive->fill_desc(desc);
		zircon_csg_brush_t<zircon_csg_scalar_t> base;

		if (zircon_csg_build_brush(desc, base) == false)
			return;

		edited.set_custom_brush(base);
	}

	zircon_csg_brush_t<zircon_csg_scalar_t> result;
	float distance = p_state->m_operation_distance;

	if (p_state->m_is_snap_enabled)
		distance = zircon_editor_snap_value(distance, p_state->m_grid_spacing);

	bool is_applied = false;
	const auto operation =
		static_cast<eZirconEditorMeshOperation>(p_state->m_active_operation);

	switch (operation)
	{
	case eZirconEditorMeshOperation::kClip:
	{
		float point[3] = {p_state->m_clip_point[0], p_state->m_clip_point[1],
			p_state->m_clip_point[2]};

		if (p_state->m_is_snap_enabled)
		{
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			{
				point[axis] = zircon_editor_snap_value(
					point[axis], p_state->m_grid_spacing);
			}
		}

		const double normal[3] = {p_state->m_clip_normal[0],
			p_state->m_clip_normal[1], p_state->m_clip_normal[2]};
		const double origin[3] = {point[0], point[1], point[2]};
		is_applied = zircon_csg_clip_brush(edited.get_custom_brush(), normal,
			origin, p_state->m_clip_keep_side != 0, result);
		break;
	}
	case eZirconEditorMeshOperation::kExtrude:
		is_applied = zircon_csg_extrude_brush_face(edited.get_custom_brush(),
			p_state->m_selected_face, distance, result);
		break;
	case eZirconEditorMeshOperation::kBevel:
		is_applied = zircon_csg_bevel_brush_edge(edited.get_custom_brush(),
			p_state->m_selected_edge, distance, result);
		break;
	case eZirconEditorMeshOperation::kBridge:
		is_applied = zircon_csg_bridge_faces(edited.get_custom_brush(),
			p_state->m_selected_face, p_state->m_selected_face_b, result);
		break;
	case eZirconEditorMeshOperation::kHollow:
		if (zircon_csg_make_inset_brush(
				edited.get_custom_brush(), distance, result))
		{
			this->create_subtractive_primitive(result);
		}
		else
		{
			KOTEK_MESSAGE_WARNING(
				"[csg] hollow was rejected: use a positive wall below the "
				"brush's minimum half-extent");
		}
		return;
	default:
		KOTEK_MESSAGE_WARNING(
			"[csg] delete-face/cap require the future open-mesh representation");
		return;
	}

	if (is_applied == false)
	{
		KOTEK_MESSAGE_WARNING(
			"[csg] mesh operation was rejected: check the plane, distance "
			"and sub-object selection");
		return;
	}

	edited.set_custom_brush(result);
	this->commit_component(edited);
}

void zircon_editor_ui_window_csg::track(const char* p_label) noexcept
{
	zircon_ui_test_track_widget(this->m_p_imgui_wrapper,
		this->m_p_widget_registry, zircon_ui_test_window_names::kCsg, p_label);
}

void zircon_editor_ui_window_csg::Draw(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager)
{
	if (!this->m_is_show_window || !p_main_manager)
		return;

	KUN_KOTEK KUN_CORE ktkIImguiWrapper* p_wrapper = p_main_manager->Get_ImguiWrapper();

	if (!p_wrapper)
		return;

	this->m_p_imgui_wrapper = p_wrapper;
	// Source 2 places tool properties opposite its tool strip. Reapply the
	// docks on appearance to migrate old overlapping INI layouts; the user
	// can still move/resize either window during the session.
	if (ImGuiViewport* p_viewport = p_wrapper->GetMainViewport())
	{
		p_wrapper->SetNextWindowPos(
			ImVec2(p_viewport->Pos.x + p_viewport->Size.x - 428.0f,
				p_viewport->Pos.y + 64.0f),
			ImGuiCond_Appearing);
	}
	p_wrapper->SetNextWindowSize(ImVec2(420.0f, 560.0f), ImGuiCond_FirstUseEver);
	p_wrapper->SetNextWindowSizeConstraints(
		ImVec2(360.0f, 440.0f), ImVec2(900.0f, 1200.0f));

	if (!p_wrapper->Begin("CSG"))
	{
		p_wrapper->End();
		return;
	}

	zircon_editor_modelling_state_t* p_state = this->get_modelling_state();
	const bool open_operation_workspace = p_state &&
		p_state->m_is_operation_workspace_requested;

	if (open_operation_workspace)
	{
		p_wrapper->SetNextItemOpen(true, ImGuiCond_Always);
		p_state->m_is_operation_workspace_requested = false;
	}

	const bool is_workspace_tab = p_wrapper->CollapsingHeader("Workspace");
	this->track("tab:Workspace");

	if (is_workspace_tab && p_state)
	{
		p_wrapper->SeparatorText("workspace");
		const char* const projection_names[] = {
			"Perspective", "Top", "Bottom", "Front", "Back", "Left", "Right"};
		int projection = static_cast<int>(p_state->m_active_viewport);

		if (p_wrapper->Combo("Projection", &projection, projection_names, 7))
		{
			p_state->m_active_viewport = static_cast<KUN_KOTEK uint8_t>(projection);
			p_state->m_viewport_layout = static_cast<KUN_KOTEK uint8_t>(
				eZirconEditorViewportLayout::kSingle);
		}
		this->track("combo:Projection");

		p_wrapper->DragFloat("Ortho extent (m)", &p_state->m_orthographic_extent,
			0.25f, 0.25f, 4096.0f);
		this->track("drag:OrthoExtent");
		p_wrapper->Checkbox("Show backfaces", &p_state->m_is_backface_visible);
		this->track("checkbox:Backfaces");
		p_wrapper->Checkbox("Triangulation lines", &p_state->m_is_triangulation_visible);
		this->track("checkbox:Triangulation");
		p_wrapper->Checkbox("Non-planar indicators", &p_state->m_is_non_planar_visible);
		this->track("checkbox:NonPlanar");

		const auto operation = static_cast<eZirconEditorMeshOperation>(
			p_state->m_active_operation);

		if (operation != eZirconEditorMeshOperation::kNone)
		{
			p_wrapper->SeparatorText("mesh operation");

			if (operation == eZirconEditorMeshOperation::kExtrude ||
				operation == eZirconEditorMeshOperation::kBevel)
			{
				p_wrapper->DragFloat("Distance (m)", &p_state->m_operation_distance,
					0.05f, -16384.0f, 16384.0f);
				this->track("drag:OperationDistance");

				int sub_object = static_cast<int>(operation ==
						eZirconEditorMeshOperation::kExtrude
					? p_state->m_selected_face
					: p_state->m_selected_edge);

				if (p_wrapper->DragInt(operation ==
							eZirconEditorMeshOperation::kExtrude
						? "Face index"
						: "Edge index",
						&sub_object, 1.0f, 0, 65535))
				{
					if (operation == eZirconEditorMeshOperation::kExtrude)
						p_state->m_selected_face = static_cast<KUN_KOTEK uint32_t>(sub_object);
					else
						p_state->m_selected_edge = static_cast<KUN_KOTEK uint32_t>(sub_object);
				}
				this->track("drag:SubObject");
			}
			else if (operation == eZirconEditorMeshOperation::kClip)
			{
				p_wrapper->DragFloat3("Cut normal", p_state->m_clip_normal,
					0.05f, -1.0f, 1.0f);
				this->track("drag:CutNormal");
				p_wrapper->DragFloat3("Cut point", p_state->m_clip_point,
					0.05f, -16384.0f, 16384.0f);
				this->track("drag:CutPoint");

				if (p_wrapper->RadioButton("Keep +", p_state->m_clip_keep_side != 0))
					p_state->m_clip_keep_side = 1;
				this->track("radio:KeepPositive");
				p_wrapper->SameLine();
				if (p_wrapper->RadioButton("Keep -", p_state->m_clip_keep_side == 0))
					p_state->m_clip_keep_side = 0;
				this->track("radio:KeepNegative");
			}
			else if (operation == eZirconEditorMeshOperation::kBridge)
			{
				int face_a = static_cast<int>(p_state->m_selected_face);
				int face_b = static_cast<int>(p_state->m_selected_face_b);
				if (p_wrapper->DragInt("Face A", &face_a, 1.0f, 0, 65535))
					p_state->m_selected_face = static_cast<KUN_KOTEK uint32_t>(face_a);
				this->track("drag:BridgeFaceA");
				if (p_wrapper->DragInt("Face B", &face_b, 1.0f, 0, 65535))
					p_state->m_selected_face_b = static_cast<KUN_KOTEK uint32_t>(face_b);
				this->track("drag:BridgeFaceB");
			}
			else if (operation == eZirconEditorMeshOperation::kHollow)
			{
				p_wrapper->DragFloat("Wall thickness (m)",
					&p_state->m_operation_distance, 0.05f, 0.001f, 16384.0f);
				this->track("drag:OperationDistance");
				p_wrapper->TextDisabled("creates one subtractive inset brush");
			}

			const char* p_apply_label = "Apply mesh operation";
			switch (operation)
			{
			case eZirconEditorMeshOperation::kExtrude: p_apply_label = "Extrude face"; break;
			case eZirconEditorMeshOperation::kBevel: p_apply_label = "Bevel edge"; break;
			case eZirconEditorMeshOperation::kBridge: p_apply_label = "Bridge faces"; break;
			case eZirconEditorMeshOperation::kClip: p_apply_label = "Apply clip"; break;
			case eZirconEditorMeshOperation::kHollow: p_apply_label = "Make hollow"; break;
			default: break;
			}
			if (p_wrapper->Button(p_apply_label))
				this->apply_mesh_operation();
			this->track("button:ApplyMeshOperation");
			p_wrapper->SameLine();

			if (p_wrapper->Button("Cancel operation"))
			{
				p_state->m_active_operation = static_cast<KUN_KOTEK uint8_t>(
					eZirconEditorMeshOperation::kNone);
				p_state->m_is_clip_active = false;
			}
			this->track("button:CancelOperation");
		}

	}

	if (p_wrapper->Button("New compound"))
		this->create_compound();
	this->track("button:New compound");

	zircon_component_csg* p_compound = this->get_selected_compound();

	if (!p_compound)
	{
		p_wrapper->TextDisabled(
			"select an entity with zircon_component_csg, or create one");
		p_wrapper->End();
		return;
	}

	p_wrapper->SameLine();
	p_wrapper->Text("primitives: %u", p_compound->get_primitive_count());

	if (p_wrapper->Button("Add box"))
		this->create_primitive(eZirconCsgPrimitiveType::kBox);
	this->track("button:Add box");

	if (p_wrapper->Button("Add wedge"))
		this->create_primitive(eZirconCsgPrimitiveType::kWedge);
	this->track("button:Add wedge");

	if (p_wrapper->Button("Add cylinder"))
		this->create_primitive(eZirconCsgPrimitiveType::kCylinder);
	this->track("button:Add cylinder");

	p_wrapper->SeparatorText("brushes");

	{
		for (const KUN_KOTEK entity_t id : p_compound->get_primitive_entities())
		{
			auto* p_primitive = static_cast<zircon_component_csg_primitive*>(
				this->m_p_factory->get_component_by_enum(
					this->get_world()->get_ecs_context(), id,
					eZirconComponentType::kzircon_component_csg_primitive));

			if (!p_primitive)
				continue;

			KUN_KOTEK array_t<char, 96> label{};
			KUN_KOTEK KUN_KTK sprintf(label.data(), label.size(), "%s [%u]",
				zircon_csg_type_name(p_primitive->get_primitive_type()),
				static_cast<KUN_KOTEK uint32_t>(id.id));

			if (p_wrapper->Selectable(
					label.data(), id.id == this->m_selected_primitive_id.id))
			{
				using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;
				this->m_selected_primitive_id = id;

				if (p_state)
				{
					p_state->m_selected_primitive_id = id.id;
					p_state->m_selected_vertex = 0;
					p_state->m_selected_edge = 0;
					p_state->m_selected_face = 0;
					p_state->m_selected_face_b = 1;
				}

				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					this->m_dimensions[axis] = static_cast<float>(
						traits_t::to_double(p_primitive->get_dimension(axis)));
					this->m_position[axis] = static_cast<float>(
						traits_t::to_double(p_primitive->get_position_axis(axis)));
				}

				for (KUN_KOTEK uint8_t component = 0; component < 4; ++component)
				{
					this->m_rotation[component] = static_cast<float>(
						traits_t::to_double(
							p_primitive->get_rotation_component(component)));
				}

				this->m_material_id = p_primitive->get_material_id();
				this->m_is_subtractive = p_primitive->is_subtractive();
			}

			KUN_KOTEK array_t<char, 32> row_label{};
			KUN_KOTEK KUN_KTK sprintf(row_label.data(), row_label.size(), "row:%u",
				static_cast<KUN_KOTEK uint32_t>(id.id));
			this->track(row_label.data());
		}

	}

	zircon_component_csg_primitive* p_primitive = this->get_selected_primitive();

	if (!p_primitive)
	{
		p_wrapper->TextDisabled("select a brush to edit it");
		p_wrapper->End();
		return;
	}

	if (p_wrapper->Checkbox("Subtractive", &this->m_is_subtractive))
		this->commit_subtractive(this->m_is_subtractive);
	this->track("checkbox:Subtractive");

	if (p_wrapper->DragInt("Material", &this->m_material_id, 1.0, 0, 65535) &&
		p_wrapper->IsItemDeactivatedAfterEdit())
	{
		this->commit_edit();
	}
	this->track("drag:Material");

	if (p_wrapper->DragFloat3("Dimensions (m)", this->m_dimensions, 0.05f,
			0.01f, 16384.0f) &&
		p_wrapper->IsItemDeactivatedAfterEdit())
	{
		this->commit_edit();
	}
	this->track("drag:Dimensions");

	if (p_wrapper->DragFloat3("Position (m)", this->m_position, 0.05f,
			-16384.0f, 16384.0f) &&
		p_wrapper->IsItemDeactivatedAfterEdit())
	{
		this->commit_edit();
	}
	this->track("drag:Position");

	if (p_wrapper->DragFloat4("Rotation (quat)", this->m_rotation, 0.01f,
			-1.0f, 1.0f) &&
		p_wrapper->IsItemDeactivatedAfterEdit())
	{
		this->commit_edit();
	}
	this->track("drag:Rotation");

	if (p_wrapper->Button("Delete selected brush"))
		this->delete_selected_primitive();
	this->track("button:Delete selected brush");

	p_wrapper->End();
}

int zircon_editor_ui_window_csg::Get_ID(void) const
{
	return static_cast<int>(eZirconWindowIDs::kWindow_SDK_Csg);
}

void zircon_editor_ui_window_csg::Show(void)
{
	this->m_is_show_window = true;
}

void zircon_editor_ui_window_csg::Hide(void)
{
	this->m_is_show_window = false;
}

bool zircon_editor_ui_window_csg::Is_Shown(void) const
{
	return this->m_is_show_window;
}
