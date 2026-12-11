#pragma once

// zircon_command_csg_edit_primitive — the journaled CSG primitive
// field edit (task Z25 A2): dimensions/flags/transform before+after,
// the zircon_command_edit_component_state delta shape specialized to
// the csg primitive + the owning compound (which is marked dirty on
// execute AND undo/redo — the debounced-rebuild trigger; the typed
// edit-component command does not know the compound, so the CSG
// family carries it inside its own delta).
//
// delta = [compound entity id][primitive entity id][state before
// json][state after json]

#include "zircon_command_registry.h"

#include "../../ecs/zircon_csg_defs.h"

class zircon_session_editor_manager_interface;
class zircon_factory;
struct zircon_ecs_context_t;

class zircon_command_csg_edit_primitive
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_csg_edit_primitive(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t compound_id,
		KUN_KOTEK entity_t primitive_id,
		const KUN_KOTEK KUN_KTK KUN_JSON value& state_after
	);

	zircon_command_csg_edit_primitive(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t compound_id,
		KUN_KOTEK entity_t primitive_id,
		const zircon_command_text_state& state_after
	);

	// for command history (journal reconstruction)
	zircon_command_csg_edit_primitive(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory
	);

	~zircon_command_csg_edit_primitive();

	void Execute(void) override;
	void Undo(void) override;
	const char* GetName(void) override;

	KUN_KOTEK entity_t GetEntityID(void) const noexcept override;
	void SetEntityID(KUN_KOTEK entity_t id) noexcept override;

	KUN_KOTEK enum_base_t GetCommandType(void) noexcept override;

	/// @brief \~english deprecated file serialization from the old
	/// streaming design, the journal uses Serialize_Delta instead
	KUN_KOTEK size_t Serialize(KUN_KOTEK KUN_CORE ktkFileHandleType file
	) noexcept override;

	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

private:
	KUN_KOTEK entity_t m_compound_id;
	KUN_KOTEK entity_t m_primitive_id;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_factory* m_p_factory;
	zircon_command_text_state m_state_before;
	zircon_command_text_state m_state_after;
};
