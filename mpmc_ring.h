/* SPDX-License-Identifier: BSD-3-Clause */
#ifndef MPMC_RING_H
#define MPMC_RING_H

#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @description		: A portable bounded lock-free multi-producer multi-consumer ring queue
 * @note		: Implemented using C11 atomics, no external dependencies
 */

typedef struct mpmc_ring_slot {
	_Atomic size_t sequence;
	void *value;
} mpmc_ring_slot_t;

typedef struct mpmc_ring {
	size_t capacity;
	size_t mask;
	mpmc_ring_slot_t *slots;
	_Atomic size_t head; /* enqueue position (ticket) */
	_Atomic size_t tail; /* dequeue position (ticket) */
} mpmc_ring_t;

/**
 * @description		: Round up to next power of two (min 2)
 * @param - x		: input
 * @return		: power-of-two >=2
 */
size_t mpmc_roundup_pow2(size_t x);

/**
 * @description		: Create ring with given capacity (rounded to next power-of-two)
 * @param - capacity	: requested number of elements
 * @return		: pointer to ring or NULL on failure
 */
mpmc_ring_t *mpmc_ring_create(size_t capacity);

/**
 * @description		: Free a ring and all its memory
 * @param - r		: ring pointer (nullable)
 * @return		: void
 */
void mpmc_ring_free(mpmc_ring_t *r);

/**
 * @description		: Enqueue one packet described by buffer+length (MP-safe)
 * @param - r		: ring pointer
 * @param - buf		: pointer to packet buffer (owned by caller)
 * @param - len		: valid length in bytes
 * @return		: 0 on success, -1 if full or alloc fail
 */
int mpmc_ring_enqueue(mpmc_ring_t *r, void *buf, uint16_t len);

/**
 * @description		: Dequeue one packet and return buffer+length (MC-safe)
 * @param - r		: ring pointer
 * @param - out_buf	: output packet buffer pointer
 * @param - out_len	: output packet length
 * @return		: 0 on success, -1 if empty
 */
int mpmc_ring_dequeue(mpmc_ring_t *r, void **out_buf, uint16_t *out_len);

/**
 * @description		: Enqueue as many as possible from array
 * @param - r		: ring pointer
 * @param - values	: array of pointers
 * @param - n		: number of items to attempt
 * @return		: number enqueued (0..n)
 */
size_t mpmc_ring_enqueue_burst(mpmc_ring_t *r, void * const *bufs, const uint16_t *lens, size_t n);

/**
 * @description		: Dequeue as many as possible into array
 * @param - r		: ring pointer
 * @param - out		: array to receive pointers
 * @param - n		: max number to dequeue
 * @return		: number dequeued (0..n)
 */
size_t mpmc_ring_dequeue_burst(mpmc_ring_t *r, void **out_bufs, uint16_t *out_lens, size_t n);

#ifdef __cplusplus
}
#endif

#endif /* MPMC_RING_H */

