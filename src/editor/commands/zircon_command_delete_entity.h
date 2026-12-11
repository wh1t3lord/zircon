#pragma once

#include "zircon_command_definitions.h"
#include "zircon_command_registry.h"
#include "../../ecs/zircon_factory_definitions.h"

class zircon_factory;
class zircon_editor_command_history_interface;
class zircon_world;
class zircon_session_editor_manager_interface;
struct zircon_ecs_context_t;

enum eZirconComponentType : KUN_KOTEK enum_base_t;

/// @brief \~english one captured component state of a deleted
/// entity: type + byte range inside the command's states buffer
struct zircon_delete_entity_component_state_entry
{
	KUN_KOTEK uint16_t m_component_type;
	KUN_KOTEK uint16_t m_state_offset;
	KUN_KOTEK uint16_t m_state_size;
	KUN_KOTEK uint16_t m_reserved;
};

/// @brief \~english deletes an entity; its inverse data (component
/// types + their serialized states before the deletion) is captured
/// by Execute itself, so undo/redo works from the journal without
/// any cross-command lookups. The states buffer is fixed (see
/// zircon_DEF_COMMAND_DELETE_ENTITY_STATE_BUFFER_SIZE), an overflow
/// degrades to a warning instead of an exception (the old design had
/// the same class of limit, see the old 4096 bytes json buffer)
class zircon_command_delete_entity
	: public KUN_KOTEK KUN_CORE ktkISDKRedoUndo,
	  public zircon_interface_command_delta
{
public:
	zircon_command_delete_entity(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		zircon_factory* p_factory,
		KUN_KOTEK entity_t entity_to_delete
	);

	~zircon_command_delete_entity();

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

	/// @brief \~english delta = entity id + per component
	/// [type, json state]
	bool Serialize_Delta(
		zircon_command_delta_writer& writer
	) noexcept override;
	bool Deserialize_Delta(
		zircon_command_delta_reader& reader
	) noexcept override;

private:
	/// @brief \~english captures component types and their states
	/// into m_components / m_states_buffer; called by Execute before
	/// the entity is destroyed
	void capture_component_states(
		zircon_ecs_context_t* p_ecs_context
	) noexcept;

private:
	KUN_KOTEK entity_t m_entity_created;
	KUN_KOTEK entity_t m_entity_previous_id;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	zircon_factory* m_p_factory;
	KUN_KOTEK static_vector_t<
		eZirconComponentType,
		zircon_DEF_MAXIMUM_ENTITY_COMPONENTS_COUNT>
		m_components;
	KUN_KOTEK static_vector_t<
		zircon_delete_entity_component_state_entry,
		zircon_DEF_MAXIMUM_ENTITY_COMPONENTS_COUNT>
		m_states_index;
	KUN_KOTEK uint32_t m_states_used;
	unsigned char m_states_buffer
		[zircon_DEF_COMMAND_DELETE_ENTITY_STATE_BUFFER_SIZE];
};
