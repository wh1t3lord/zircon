#pragma once

// The dominant consumer is the 1024-slot chunk pool; the CSG editor pool
// needs fewer allocations. Every free range is born from one split/free,
// so live-allocations + 1 is the exact static bound.
#define zircon_DEF_RENDER_POOL_RANGE_ALLOCATOR_MAX_ALLOCATIONS 1024
#define zircon_DEF_RENDER_POOL_RANGE_ALLOCATOR_MAX_FREE_RANGES \
	(zircon_DEF_RENDER_POOL_RANGE_ALLOCATOR_MAX_ALLOCATIONS + 1)

// Bounded first-fit free-list allocator over [0, capacity). Free reinserts
// sorted and coalesces both neighbours. Defragmentation is explicit: the
// owner applies the relocations, then commits the compacted layout.
class zircon_pool_range_allocator
{
public:
	struct range_t
	{
		KUN_KOTEK uint32_t m_offset;
		KUN_KOTEK uint32_t m_count;
	};

	struct relocation_t
	{
		KUN_KOTEK uint32_t m_old_offset;
		KUN_KOTEK uint32_t m_new_offset;
		KUN_KOTEK uint32_t m_count;
	};

	zircon_pool_range_allocator(void) = default;

	void initialize(KUN_KOTEK uint32_t capacity) noexcept;
	bool allocate(KUN_KOTEK uint32_t count,
		KUN_KOTEK uint32_t& out_offset) noexcept;
	bool free(KUN_KOTEK uint32_t offset, KUN_KOTEK uint32_t count) noexcept;
	KUN_KOTEK uint32_t compute_defrag_relocations(
		relocation_t* p_out_relocations,
		KUN_KOTEK uint32_t out_relocations_capacity,
		KUN_KOTEK uint32_t& out_new_used_end) const noexcept;
	void apply_defrag_layout(KUN_KOTEK uint32_t new_used_end) noexcept;
	void clear(void) noexcept;

	KUN_KOTEK uint32_t get_capacity(void) const noexcept;
	KUN_KOTEK uint32_t get_free_total(void) const noexcept;
	KUN_KOTEK uint32_t get_free_range_count(void) const noexcept;

private:
	KUN_KOTEK uint32_t m_capacity{0};
	KUN_KOTEK static_vector_t<range_t,
		zircon_DEF_RENDER_POOL_RANGE_ALLOCATOR_MAX_FREE_RANGES>
		m_free_ranges;
};
