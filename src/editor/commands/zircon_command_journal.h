#pragma once

#include "zircon_command_definitions.h"

/// @brief \~english header of one journaled command entry, payloads
/// (deltas) follow the header inside a compressed block. All fields
/// are stored little endian on disk (x86/x64 writer and reader).
struct zircon_command_journal_entry_header
{
	KUN_KOTEK uint32_t m_node_id;
	KUN_KOTEK uint32_t m_parent_node_id;
	KUN_KOTEK uint32_t m_command_type;
	KUN_KOTEK uint32_t m_entity_id;
	KUN_KOTEK uint32_t m_payload_size;
};

/// @brief \~english identifies one entry inside the journal file for
/// later random access: block index + byte offset inside the block's
/// raw (decompressed) blob
struct zircon_command_journal_locator
{
	KUN_KOTEK uint32_t m_block_id;
	KUN_KOTEK uint32_t m_offset_in_block;
};

/// @brief \~english append-only binary journal for the command
/// history (task Z6). Entries are accumulated in RAM and flushed as
/// zstd-compressed blocks of
/// zircon_DEF_COMMAND_HISTORY_JOURNAL_ENTRIES_PER_BLOCK entries.
/// World snapshots live in a second append-only file, also
/// zstd-compressed. Nothing is ever deleted or rewritten; closing
/// only flushes buffers.
///
/// File layout of the journal (all integers little endian):
///   [u32 magic][u32 version][u32 entries_per_block][u32 reserved]
///   then per block:
///   [u32 compressed_size][u32 raw_size][u32 entry_count]
///   [zstd frame of raw_size bytes decompressed]
/// Raw block blob is a concatenation of entries:
///   [zircon_command_journal_entry_header][payload bytes]
///
/// File layout of the snapshot file:
///   [u32 magic][u32 version][u32 reserved][u32 reserved]
///   then per snapshot:
///   [u32 node_id][u32 compressed_size][u32 raw_size][zstd frame]
///
/// @note file IO uses KUN_KOTEK cfstream_t (std fstream alias) in binary
/// mode because ktkIFileSystem has no read-by-handle API; this is the
/// same approach the previous history implementation used.
class zircon_command_journal
{
public:
	zircon_command_journal(void);
	~zircon_command_journal(void);

	zircon_command_journal(const zircon_command_journal&) = delete;
	zircon_command_journal& operator=(
		const zircon_command_journal&) = delete;

	/// @brief \~english opens (or creates) the journal and snapshot
	/// files. An existing non-empty journal is scanned (block index
	/// is rebuilt) and opened for appending; files are never
	/// truncated or deleted here.
	bool open(
		const ktk_filesystem_path& journal_file_path,
		const ktk_filesystem_path& snapshot_file_path
	) noexcept;

	/// @brief \~english flushes pending entries and closes both
	/// files; the content stays on disk (full retention)
	void close(void) noexcept;

	/// @brief \~english flushes the current block to disk even if it
	/// is not full yet (used by close and by tests)
	void flush(void) noexcept;

	bool is_open(void) const noexcept;

	/// @brief \~english appends one entry (header + payload) to the
	/// current block; the locator identifies the entry for
	/// read_entry. Payload is the command delta (see
	/// zircon_interface_command_delta).
	bool append_entry(
		const zircon_command_journal_entry_header& header,
		const unsigned char* p_payload,
		KUN_KOTEK uint32_t payload_size,
		zircon_command_journal_locator& locator_out
	) noexcept;

	/// @brief \~english reads one entry back; p_payload_buffer may be
	/// nullptr when only the header is needed
	bool read_entry(
		const zircon_command_journal_locator& locator,
		zircon_command_journal_entry_header& header_out,
		unsigned char* p_payload_buffer,
		KUN_KOTEK uint32_t payload_buffer_capacity
	) noexcept;

	/// @brief \~english amount of entries written so far (including
	/// the ones still buffered in the current block)
	KUN_KOTEK uint64_t get_total_entry_count(void) const noexcept;

	/// @brief \~english uncompressed bytes of all entries (headers +
	/// payloads), used for compression budget checks
	KUN_KOTEK uint64_t get_total_raw_entry_bytes(void) const noexcept;

	/// @brief \~english current sizes of both files on disk
	KUN_KOTEK uint64_t get_journal_file_size(void) noexcept;
	KUN_KOTEK uint64_t get_snapshot_file_size(void) noexcept;

	/// @brief \~english appends a zstd-compressed world snapshot;
	/// offset_out + compressed_size_out identify it for read_snapshot
	bool append_snapshot(
		KUN_KOTEK uint32_t node_id,
		const unsigned char* p_raw,
		KUN_KOTEK uint32_t raw_size,
		KUN_KOTEK uint64_t& offset_out,
		KUN_KOTEK uint32_t& compressed_size_out
	) noexcept;

	bool read_snapshot(
		KUN_KOTEK uint64_t offset,
		KUN_KOTEK uint32_t compressed_size,
		KUN_KOTEK uint32_t raw_size,
		unsigned char* p_raw_buffer,
		KUN_KOTEK uint32_t raw_buffer_capacity
	) noexcept;

	/// @brief \~english iterates all entries in append order and
	/// invokes callback(header, p_payload, locator) for each; used
	/// by the history to rebuild its tree after loading an existing
	/// journal
	template <typename CallbackType>
	bool read_all_entries(CallbackType&& callback) noexcept
	{
		bool result = true;

		zircon_command_journal_entry_header header;

		const KUN_KOTEK uint32_t block_count =
			static_cast<KUN_KOTEK uint32_t>(
				this->m_block_file_offsets.size()
			);

		for (KUN_KOTEK uint32_t block_id = 0;
		     block_id < block_count && result; ++block_id)
		{
			const unsigned char* p_block_data = nullptr;
			KUN_KOTEK uint32_t block_raw_size = 0;

			if (this->load_block(block_id, p_block_data, block_raw_size) ==
			    false)
			{
				return false;
			}

			zircon_command_journal_locator locator{};
			locator.m_block_id = block_id;

			KUN_KOTEK uint32_t offset = 0;
			while (offset < block_raw_size)
			{
				if (offset + sizeof(header) > block_raw_size)
				{
					KOTEK_MESSAGE_ERROR(
						"journal block {} is corrupted (truncated "
						"entry header)",
						block_id
					);
					return false;
				}

				KUN_KOTEK KUN_KTK memory::memcpy(
					&header, p_block_data + offset, sizeof(header)
				);

				if (offset + sizeof(header) + header.m_payload_size >
				    block_raw_size)
				{
					KOTEK_MESSAGE_ERROR(
						"journal block {} is corrupted (truncated "
						"entry payload)",
						block_id
					);
					return false;
				}

				const unsigned char* p_payload =
					p_block_data + offset + sizeof(header);

				locator.m_offset_in_block = offset;

				callback(header, p_payload, locator);

				offset += static_cast<KUN_KOTEK uint32_t>(
					sizeof(header) + header.m_payload_size
				);
			}
		}

		return result;
	}

	/// @brief \~english iterates all snapshot records in append
	/// order and invokes callback(node_id, offset, compressed_size,
	/// raw_size) for each; used by the history to re-attach
	/// snapshots to the rebuilt tree
	template <typename CallbackType>
	bool read_all_snapshot_headers(
		CallbackType&& callback
	) noexcept
	{
		if (this->m_is_open == false)
			return false;

		this->m_snapshot_stream.seekg(0, KUN_KOTEK KUN_KTK ios::end);
		const KUN_KOTEK uint64_t file_size =
			static_cast<KUN_KOTEK uint64_t>(
				this->m_snapshot_stream.tellg()
			);

		KUN_KOTEK uint64_t offset = _k_snapshot_header_size;

		while (offset + _k_snapshot_record_header_size <=
		       file_size)
		{
			KUN_KOTEK uint32_t record_header
				[_k_snapshot_record_header_size /
				 sizeof(KUN_KOTEK uint32_t)];

			this->m_snapshot_stream.seekg(
				static_cast<KUN_KOTEK KUN_KTK streamoff>(offset),
				KUN_KOTEK KUN_KTK ios::beg
			);
			this->m_snapshot_stream.read(
				reinterpret_cast<char*>(record_header),
				sizeof(record_header)
			);

			if (this->m_snapshot_stream.good() == false)
			{
				KOTEK_MESSAGE_ERROR(
					"failed to scan a snapshot record at "
					"offset {}",
					offset
				);
				return false;
			}

			const KUN_KOTEK uint32_t compressed_size =
				record_header[1];

			if (offset + _k_snapshot_record_header_size +
			        compressed_size >
			    file_size)
			{
				KOTEK_MESSAGE_WARNING(
					"snapshot file has a truncated tail "
					"record at offset {}, ignoring it",
					offset
				);
				break;
			}

			callback(
				record_header[0],
				offset,
				compressed_size,
				record_header[2]
			);

			offset += _k_snapshot_record_header_size +
				compressed_size;
		}

		return true;
	}

private:
	bool write_file_headers(void) noexcept;
	bool scan_existing_file(void) noexcept;
	bool flush_block(void) noexcept;

	/// @brief \~english loads (and caches) the decompressed content
	/// of a block; pp_data points into the cache and stays valid
	/// until the next load_block that evicts the slot
	bool load_block(
		KUN_KOTEK uint32_t block_id,
		const unsigned char*& pp_data,
		KUN_KOTEK uint32_t& raw_size_out
	) noexcept;

private:
	enum : KUN_KOTEK uint32_t
	{
		_k_header_size = 16,
		_k_block_header_size = 12,
		_k_snapshot_header_size = 16,
		_k_snapshot_record_header_size = 12,
		_k_block_cache_size = 2
	};

	bool m_is_open;
	KUN_KOTEK uint32_t m_entries_per_block;
	KUN_KOTEK uint32_t m_current_block_entry_count;
	KUN_KOTEK uint64_t m_total_entry_count;
	KUN_KOTEK uint64_t m_total_raw_entry_bytes;

	KUN_KOTEK cfstream_t m_journal_stream;
	KUN_KOTEK cfstream_t m_snapshot_stream;

	KUN_KOTEK static_vector_t<unsigned char,
		zircon_DEF_COMMAND_HISTORY_JOURNAL_BLOCK_CAPACITY>
		m_block_accumulator;
	KUN_KOTEK static_vector_t<unsigned char,
		zircon_DEF_COMMAND_HISTORY_COMPRESSION_SCRATCH_CAPACITY>
		m_compression_scratch;

	/// @brief \~english file offsets of all blocks, filled at open
	/// (scan) and while appending
	KUN_KOTEK static_vector_t<KUN_KOTEK uint64_t,
		zircon_DEF_COMMAND_HISTORY_MAX_BLOCK_COUNT>
		m_block_file_offsets;

	/// @brief \~english two-slot decompressed block cache (sequential
	/// undo/redo walks have almost perfect locality)
	KUN_KOTEK uint32_t m_cache_block_ids[_k_block_cache_size];
	KUN_KOTEK uint32_t m_cache_next_slot;
	KUN_KOTEK static_vector_t<unsigned char,
		zircon_DEF_COMMAND_HISTORY_JOURNAL_BLOCK_CAPACITY>
		m_cache_blocks[_k_block_cache_size];
};
