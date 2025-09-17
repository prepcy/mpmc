/* SPDX-License-Identifier: BSD-3-Clause */
#include "mpmc_ring.h"
#include <stdlib.h>
#include <string.h>

/* Implementation based on Dmitry Vyukov MPMC pattern with per-slot sequence. */

static size_t next_pow2(size_t x)
{
	if (x < 2)
		return 2;
	--x;
	x |= x >> 1;
	x |= x >> 2;
	x |= x >> 4;
	x |= x >> 8;
	x |= x >> 16;
#if SIZE_MAX > 0xFFFFFFFFu
	x |= x >> 32;
#endif
	return x + 1;
}

size_t mpmc_roundup_pow2(size_t x)
{
	return next_pow2(x);
}

mpmc_ring_t *mpmc_ring_create(size_t capacity)
{
	mpmc_ring_t *r;
	size_t cap = next_pow2(capacity);
	r = (mpmc_ring_t *)calloc(1, sizeof(*r));
	if (!r)
		return NULL;
	r->capacity = cap;
	r->mask = cap - 1;
	r->slots = (mpmc_ring_slot_t *)aligned_alloc(64, cap * sizeof(mpmc_ring_slot_t));
	if (!r->slots) {
		free(r);
		return NULL;
	}
	for (size_t i = 0; i < cap; i++) {
		atomic_init(&r->slots[i].sequence, i);
		r->slots[i].value = NULL;
	}
	atomic_init(&r->head, 0);
	atomic_init(&r->tail, 0);
	return r;
}

void mpmc_ring_free(mpmc_ring_t *r)
{
	if (!r) return;
	free(r->slots);
	free(r);
}

int mpmc_ring_enqueue(mpmc_ring_t *r, void *buf, uint16_t len)
{
    typedef struct pkt_desc { uint16_t len; void *buf; } pkt_desc_t;
    mpmc_ring_slot_t *slot;
    pkt_desc_t *pd = (pkt_desc_t *)malloc(sizeof(*pd));
    if (!pd) return -1;
    pd->buf = buf;
    pd->len = len;

    size_t pos = atomic_load_explicit(&r->head, memory_order_relaxed);
    for (;;) {
        slot = &r->slots[pos & r->mask];
        size_t seq = atomic_load_explicit(&slot->sequence, memory_order_acquire);
        intptr_t dif = (intptr_t)seq - (intptr_t)pos;
        if (dif == 0) {
            if (atomic_compare_exchange_weak_explicit(&r->head, &pos, pos + 1,
                            memory_order_relaxed, memory_order_relaxed))
                break;
        } else if (dif < 0) {
            free(pd);
            return -1; /* full */
        } else {
            pos = atomic_load_explicit(&r->head, memory_order_relaxed);
        }
    }
    slot->value = pd;
    atomic_store_explicit(&slot->sequence, pos + 1, memory_order_release);
    return 0;
}

int mpmc_ring_dequeue(mpmc_ring_t *r, void **out_buf, uint16_t *out_len)
{
	mpmc_ring_slot_t *slot;
	size_t pos = atomic_load_explicit(&r->tail, memory_order_relaxed);
	for (;;) {
		slot = &r->slots[pos & r->mask];
		size_t seq = atomic_load_explicit(&slot->sequence, memory_order_acquire);
		intptr_t dif = (intptr_t)seq - (intptr_t)(pos + 1);
		if (dif == 0) {
			if (atomic_compare_exchange_weak_explicit(&r->tail, &pos, pos + 1,
					memory_order_relaxed, memory_order_relaxed))
				break;
		} else if (dif < 0) {
			return -1; /* empty */
		} else {
			pos = atomic_load_explicit(&r->tail, memory_order_relaxed);
		}
	}
    typedef struct pkt_desc { uint16_t len; void *buf; } pkt_desc_t;
    pkt_desc_t *pd = (pkt_desc_t *)slot->value;
    if (!pd) {
        atomic_store_explicit(&slot->sequence, pos + r->mask + 1, memory_order_release);
        return -1;
    }
    if (out_buf) *out_buf = pd->buf;
    if (out_len) *out_len = pd->len;
    free(pd);
	atomic_store_explicit(&slot->sequence, pos + r->mask + 1, memory_order_release);
	return 0;
}

size_t mpmc_ring_enqueue_burst(mpmc_ring_t *r, void * const *bufs, const uint16_t *lens, size_t n)
{
	size_t done = 0;
	for (; done < n; ++done) {
        if (mpmc_ring_enqueue(r, bufs[done], lens ? lens[done] : 0) != 0)
			break;
	}
	return done;
}

size_t mpmc_ring_dequeue_burst(mpmc_ring_t *r, void **out_bufs, uint16_t *out_lens, size_t n)
{
	size_t done = 0;
	for (; done < n; ++done) {
        if (mpmc_ring_dequeue(r, &out_bufs[done], out_lens ? &out_lens[done] : NULL) != 0)
			break;
	}
	return done;
}

