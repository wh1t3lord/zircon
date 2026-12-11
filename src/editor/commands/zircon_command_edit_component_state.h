#pragma once

#include "zircon_command_definitions.h"
#include "zircon_command_registry.h"
#include "../../ecs/zircon_component_interface.h"

class zircon_session_editor_manager_interface;
class zircon_factory;

/// @brief \~english applies a new serialized state to an existing
/// component: a field edit as a journaled command (undo restores
/// the previous state, the journal delta carries both). Direct
/// in-place component edits are invisible to the history, so every
/// mutation must be a command, otherwise the world state stops
/// being reproducible by journal replay (redo/restore_node) —
/// see task Z6
class zircon_command_edit_component_state
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_edit_component_state(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t id,
		const char* p_component_name,
		const KUN_KOTEK KUN_KTK KUN_JSON value& state_after
	);

	zircon_command_edit_component_state(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t id,
		const char* p_component_name,
		const zircon_command_text_state& state_after
	);

	// for command history (journal reconstruction)
	zircon_command_edit_component_state(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory
	);

	~zircon_command_edit_component_state();

	void Execute(void) override;
	void Undo(void) override;
	const char* GetName() override;

	KUN_KOTEK entity_t GetEntityID(void) const noexcept override;
	void SetEntityID(KUN_KOTEK entity_t id) noexcept override;

	KUN_KOTEK enum_base_t GetCommandType() noexcept override;

	/// @brief \~english deprecated file serialization from the old
	/// streaming design, the journal uses Serialize_Delta instead
	KUN_KOTEK size_t Serialize(KUN_KOTEK KUN_CORE ktkFileHandleType file
	) noexcept override;

	/// @brief \~english delta = entity id + component name +
	/// component state before the edit + component state after
	/// the edit
	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

private:
	KUN_KOTEK entity_t m_id;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_factory* m_p_factory;
	KUN_KOTEK static_cstring_t<zircon_DEF_MAX_COMPONENT_NAME_SIZE>
		m_component_name;
	zircon_command_text_state m_state_before;
	zircon_command_text_state m_state_after;
};
