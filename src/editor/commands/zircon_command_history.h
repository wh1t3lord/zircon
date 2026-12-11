#pragma once

#include "zircon_command_definitions.h"
#include "zircon_command_journal.h"
#include "zircon_command_registry.h"

#include "../../ecs/zircon_ecs_auto_enum_components.h"

class zircon_world;
class zircon_factory;
class zircon_session_editor_manager_interface;

/// @brief \~english one node of the history tree: a journaled
/// command with branch links. Node 0 is the root sentinel (the
/// initial world state, holds no command)
struct zircon_history_tree_node
{
	KUN_KOTEK uint32_t m_parent_node_id;
	/// @brief \~english the child that redo descends into; a new
	/// action after undo creates a NEW child (branch) and replaces
	/// this pointer, the old child stays in the tree forever
	KUN_KOTEK uint32_t m_preferred_child_node_id;
	KUN_KOTEK uint32_t m_command_type;
	/// @brief \~english entity id as it was recorded when the
	/// command was first executed; translated through the history's
	/// id map on (re)application
	KUN_KOTEK uint32_t m_entity_id;
	KUN_KOTEK uint32_t m_depth;
	/// @brief \~english live pool slot or
	/// zircon_DEF_COMMAND_HISTORY_INVALID_POOL_SLOT when the command
	/// object is only present in the journal
	KUN_KOTEK uint32_t m_pool_slot;
	zircon_command_journal_locator m_locator;
	/// @brief \~english snapshot identification, all zero when the
	/// node has no snapshot
	KUN_KOTEK uint64_t m_snapshot_offset;
	KUN_KOTEK uint32_t m_snapshot_compressed_size;
	KUN_KOTEK uint32_t m_snapshot_raw_size;
};

/// @brief \~english full-retention undo/redo history (task Z6):
/// append-only zstd-compressed journal on disk + history tree with
/// branching in RAM + periodic world snapshots. Nothing is ever
/// deleted: a new action after undo creates a branch node at the
/// cursor, the old redo path stays reachable.
///
/// Undo/redo walk the tree along the preferred path. Commands of the
/// last zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE nodes live in a
/// fixed pool for instant access; older commands are reconstructed
/// from the journal (type registry + delta payload).
///
/// Entity ids: pico_ecs never recycles ids (destroyed entities are
/// queued and never flushed by zircon), so a re-executed
/// create/delete obtains a NEW id. The history keeps two flat
/// tables: "recorded id -> last observed live id" (a chain-start
/// hint updated on every (re)application) and a reincarnation chain
/// "incarnation id -> id it was recreated as" (updated by
/// update_dependent_commands whenever an entity is reincarnated).
/// translate_entity_id resolves a recorded id by following the
/// chain to the latest incarnation, so every recorded alias of a
/// logical entity stays valid no matter which alias was
/// reincarnated; journal entries stay immutable.
///
/// Snapshots (binary world states, zstd-compressed) are taken every
/// zircon_DEF_COMMAND_HISTORY_SNAPSHOT_INTERVAL applied commands and
/// accelerate restore_node; plain undo/redo never needs them because
/// command inverses are always available.
class zircon_editor_command_history
	: public zircon_editor_command_history_interface
{
public:
	zircon_editor_command_history(void);
	~zircon_editor_command_history(void);

	void initialize(
		zircon_session_editor_manager_interface* p_manager_session_editor,
		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
		const char* p_streaming_folder_name = "current"
	);
	void shutdown(void);

	void ExecuteCommand(KUN_KOTEK KUN_CORE ktkISDKRedoUndo* p_command
	) override;

	void Undo() override;
	void Redo() override;

	void set_changed(bool status) noexcept;
	bool is_changed() const noexcept;

	KUN_KOTEK KUN_CORE ktkISDKRedoUndo* get_command_at_slot(
		KUN_KOTEK uint8_t slot_index) const noexcept override;

	/// @brief \~english called by commands when the ecs backend
	/// hands them a different entity id than the recorded one
	/// (entity id recycling / re-execution); updates the id
	/// translation table and the live pool
	void update_dependent_commands(
		KUN_KOTEK entity_t id_what_will_be_deleted,
		KUN_KOTEK entity_t id_that_replaces_what_will_be_deleted
	) noexcept;

	/// @brief \~english returns a pool slot for placement-new of the
	/// next command; the oldest live command is evicted (its delta
	/// stays in the journal and can be reconstructed at any time)
	unsigned char* allocate_memory_for_command(
		KUN_KOTEK size_t size_of_class,
		const char* p_debug_type_name
	) noexcept;

	/// @brief \~english the node id the cursor points at
	KUN_KOTEK size_t get_current_index(void) const;
	KUN_KOTEK ptrdiff_t get_cursor_index(void) const;

	/// @brief \~english total amount of recorded commands (tree
	/// nodes minus the root sentinel)
	KUN_KOTEK uint64_t get_total_recorded_commands(void
	) const noexcept;

	KUN_KOTEK uint32_t get_cursor_node_id(void) const noexcept;

	/// @brief \~english the currently live entity id for a recorded
	/// one (resolves the reincarnation chain); returns the
	/// recorded id itself when the entity was never rebound
	KUN_KOTEK entity_t get_live_entity_id(
		KUN_KOTEK entity_t recorded_id
	) const noexcept;

	/// @brief \~english the highest entity id the history has ever
	/// observed (used to bound world scans by tests and snapshots)
	KUN_KOTEK uint32_t get_entity_watermark(void) const noexcept;

	/// @brief \~english restores the world to an arbitrary history
	/// node: nearest snapshot on the node's path + journal replay
	/// forward (or plain replay from the root when the path has no
	/// snapshot). Nothing is deleted from the history itself.
	bool restore_node(KUN_KOTEK uint32_t node_id) noexcept;

	/// @brief \~english returns if component was serialized for id
	/// otherwise value will be empty; scans the current path for
	/// the nearest delete-entity entry that contains the component
	bool get_serialized_component_by_entity_and_component_type_id(
		KUN_KOTEK KUN_KTK KUN_JSON value&
			constructed_value_on_stack_based_on_placement_new_memory,
		KUN_KOTEK entity_t id,
		eZirconComponentType type_id
	);

	/// @brief \~english tunables and disk statistics (tests, budget
	/// checks)
	void set_snapshot_interval(
		KUN_KOTEK uint32_t interval
	) noexcept;
	KUN_KOTEK uint32_t get_snapshot_interval(void) const noexcept;
	KUN_KOTEK uint64_t get_journal_file_size(void) noexcept;
	KUN_KOTEK uint64_t get_snapshot_file_size(void) noexcept;
	KUN_KOTEK uint64_t get_journal_raw_entry_bytes(void) const noexcept;
	KUN_KOTEK uint64_t get_total_snapshot_count(void) const noexcept;

	/// @brief \~english the absolute path of this scene's streaming
	/// folder (data_user/sdk/scenes/<name>/): the journal pair and the
	/// scene.json level-metadata sibling (task Z3 P2h) live there.
	/// Empty before initialize; the game boot's pass-set resolution
	/// reads scene.json through this path
	const char* get_streaming_folder_path(void) const noexcept;

	/// @brief \~english the command type registry (member of the
	/// history since task Z18 batch 2a — was the Meyers singleton
	/// zircon_command_registry::get_instance()); the history owns the
	/// command lifecycle: initialize() registers the built-in types
	/// and journal reconstruction resolves them through this table
	zircon_command_registry& get_command_registry(void) noexcept;

private:
	/// @brief \~english the command object for a node: live pool
	/// hit or reconstruction from the journal into the scratch slot
	KUN_KOTEK KUN_CORE ktkISDKRedoUndo* get_command_for_node(
		KUN_KOTEK uint32_t node_id
	) noexcept;

	KUN_KOTEK KUN_CORE ktkISDKRedoUndo* reconstruct_command(
		KUN_KOTEK uint32_t node_id
	) noexcept;

	/// @brief \~english destructs the scratch command when it was
	/// used for the given pointer
	void release_scratch_command(
		KUN_KOTEK KUN_CORE ktkISDKRedoUndo* p_command
	) noexcept;

	/// @brief \~english shared execute step of Redo/restore_node:
	/// translates the entity id, executes, observes id changes
	void execute_node(KUN_KOTEK uint32_t node_id) noexcept;

	KUN_KOTEK uint32_t translate_entity_id(
		KUN_KOTEK uint32_t recorded_id
	) const noexcept;

	void set_entity_translation(
		KUN_KOTEK uint32_t recorded_id, KUN_KOTEK uint32_t live_id
	) noexcept;

	/// @brief \~english records that the entity that lived as
	/// live_id was reincarnated as next_id (undo of delete-entity,
	/// redo of create-entity, snapshot restore)
	void set_entity_reincarnation(
		KUN_KOTEK uint32_t live_id, KUN_KOTEK uint32_t next_id
	) noexcept;

	/// @brief \~english records the live id of a command after
	/// (re)application into the translation table
	void observe_entity_id(
		KUN_KOTEK KUN_CORE ktkISDKRedoUndo* p_command,
		KUN_KOTEK uint32_t recorded_id
	) noexcept;

	void evict_pool_slot(KUN_KOTEK uint32_t slot_index) noexcept;

	void take_snapshot_if_needed(KUN_KOTEK uint32_t node_id) noexcept;

	zircon_world* get_current_world(void) noexcept;

	/// @brief \~english binary world state: [u32 entity_count] then
	/// per entity [u32 live_id][u32 component_count][u32 type][u32
	/// json_size][json]..., entities ordered by live id
	void capture_world_state(
		zircon_world* p_world,
		KUN_KOTEK static_vector_t<unsigned char,
			zircon_DEF_COMMAND_HISTORY_SNAPSHOT_MAX_RAW_SIZE>& output
	) noexcept;

	bool apply_world_state(
		zircon_world* p_world,
		const unsigned char* p_data,
		KUN_KOTEK uint32_t data_size
	) noexcept;

	void destroy_all_entities(zircon_world* p_world) noexcept;

private:
	bool m_is_changed;
	bool m_is_scratch_in_use;
	zircon_session_editor_manager_interface* m_p_manager_session_editor;
	KUN_KOTEK KUN_CORE ktkIFileSystem* m_p_filesystem;

	KUN_KOTEK uint32_t m_cursor_node_id;
	KUN_KOTEK uint32_t m_snapshot_interval;
	KUN_KOTEK uint32_t m_entity_watermark;
	KUN_KOTEK uint64_t m_total_snapshot_count;

	/// @brief \~english node storage, index == node id, node 0 is
	/// the root sentinel
	KUN_KOTEK static_vector_t<zircon_history_tree_node,
		zircon_DEF_COMMAND_HISTORY_MAX_NODE_COUNT>
		m_nodes;

	/// @brief \~english flat id translation table indexed by the
	/// recorded entity id: value is the last observed live id (a
	/// chain-start hint) or
	/// zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID
	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		zircon_DEF_COMMAND_HISTORY_MAX_ENTITY_ID_COUNT>
		m_entity_id_translation;

	/// @brief \~english reincarnation chain indexed by an
	/// incarnation id: value is the id the entity was recreated as
	/// (or zircon_DEF_COMMAND_HISTORY_INVALID_ENTITY_ID when the
	/// entity was never reincarnated). Values strictly increase,
	/// so chain walks always terminate at the latest incarnation
	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		zircon_DEF_COMMAND_HISTORY_MAX_ENTITY_ID_COUNT>
		m_entity_reincarnation;

	zircon_command_journal m_journal;

	/// @brief \~english command type registry, owned by the history
	/// (task Z18 batch 2a — no statics); registered in initialize(),
	/// consulted by ExecuteCommand and reconstruct_command
	zircon_command_registry m_command_registry;

	KUN_KOTEK static_cstring_t<KOTEK_DEF_MAXIMUM_OS_PATH_LENGTH>
		m_path_to_streaming_folder;

	/// @brief \~english live command pool: ring of the most recent
	/// commands with fixed slots for placement-new
	KUN_KOTEK array_t<
		KUN_KOTEK KUN_CORE ktkISDKRedoUndo*,
		zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE>
		m_pool_commands;
	KUN_KOTEK array_t<
		KUN_KOTEK uint32_t,
		zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE>
		m_pool_node_ids;
	KUN_KOTEK uint32_t m_pool_next_victim_slot;
	KUN_KOTEK uint32_t m_pending_slot;
	unsigned char m_pool_storage
		[zircon_DEF_STREAMING_COMMAND_STORAGE_SIZE]
		[zircon_DEF_COMMAND_INSTANCE_STORAGE_SIZE];

	/// @brief \~english one scratch slot for journal reconstruction
	unsigned char
		m_scratch_storage[zircon_DEF_COMMAND_INSTANCE_STORAGE_SIZE];

	/// @brief \~english reused buffer for delta (de)serialization
	unsigned char
		m_payload_scratch[zircon_DEF_MAXIMUM_COMMAND_SIZE];
};
