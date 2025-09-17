/* SPDX-License-Identifier: BSD-3-Clause */
#include "mpmc_ring.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <time.h>
/* 库内已封装描述符，这里仅传递 buf+len */

typedef struct {
	mpmc_ring_t *r;
	uint64_t msgs;
	uint64_t *cnt_slot; /* per-producer count slot */
} prod_arg_t;

typedef struct {
    mpmc_ring_t *r;
    uint64_t *cnt_slot; /* per-consumer count slot */
} cons_arg_t;

static volatile int g_stop = 0;

static void *producer(void *arg)
{
	prod_arg_t *p = (prod_arg_t *)arg;
	uint64_t local = 0;
    for (uint64_t i = 0; i < p->msgs; ) {
        /* 生成一个64..1500字节的负载，仅做演示 */
        uint16_t len = 64 + (rand() % (1500 - 64 + 1));
        uint8_t *data = (uint8_t *)malloc(len);
        if (!data) continue;
        /* 此处只填充少量字节做校验，不进行完整拷贝 */
        if (len >= 2) { data[0] = 0xAB; data[1] = 0xCD; }

        if (mpmc_ring_enqueue(p->r, data, len) == 0) { ++i; ++local; }
        else { free(data); }
	}
	if (p->cnt_slot) *p->cnt_slot = local;
	return NULL;
}

static void *consumer(void *arg)
{
    cons_arg_t *c = (cons_arg_t *)arg;
    void *v;
    uint64_t local = 0;
    unsigned int idle = 0;
    const unsigned int idle_limit = 100000;
    while (1) {
        uint16_t len = 0;
        void *buf = NULL;
        if (mpmc_ring_dequeue(c->r, &buf, &len) == 0) {
            uint8_t *data = (uint8_t *)buf;
            if (data && len >= 64 && len <= 1500) {
                ++local;
            }
            free(buf);
            idle = 0;
        } else {
            if (g_stop) {
                if (++idle > idle_limit) break;
            } else {
                usleep(0);
            }
        }
    }
    if (c->cnt_slot) *c->cnt_slot = local;
    return NULL;
}

int main(int argc, char **argv)
{
	if (argc < 5) {
		fprintf(stderr, "usage: %s ring_size producers consumers msgs_per_producer\n", argv[0]);
		return 1;
	}
	size_t ring_sz = (size_t)strtoull(argv[1], NULL, 10);
	int P = atoi(argv[2]);
	int C = atoi(argv[3]);
	uint64_t msgs = strtoull(argv[4], NULL, 10);

	mpmc_ring_t *r = mpmc_ring_create(ring_sz);
	if (!r) { perror("mpmc_ring_create"); return 1; }

    pthread_t *pt = calloc(P, sizeof(*pt));
    pthread_t *ct = calloc(C, sizeof(*ct));
    prod_arg_t *pargs = calloc(P, sizeof(*pargs));
    cons_arg_t *cargs = calloc(C, sizeof(*cargs));
    uint64_t *prod_cnt = calloc(P, sizeof(*prod_cnt));
    uint64_t *cons_cnt = calloc(C, sizeof(*cons_cnt));

    srand((unsigned)time(NULL));

	for (int i = 0; i < C; ++i) {
		cargs[i].r = r;
		cargs[i].cnt_slot = &cons_cnt[i];
		pthread_create(&ct[i], NULL, consumer, &cargs[i]);
	}
	for (int i = 0; i < P; ++i) {
		pargs[i].r = r;
		pargs[i].msgs = msgs;
		pargs[i].cnt_slot = &prod_cnt[i];
		pthread_create(&pt[i], NULL, producer, &pargs[i]);
	}
	for (int i = 0; i < P; ++i) pthread_join(pt[i], NULL);

    /* signal consumers to stop after draining */
    g_stop = 1;
    for (int i = 0; i < C; ++i) pthread_join(ct[i], NULL);
    uint64_t got_total = 0;
	for (int i = 0; i < C; ++i) {
        uint64_t v = cons_cnt[i];
		got_total += v;
		printf("consumer[%d]=%llu\n", i, (unsigned long long)v);
	}
	uint64_t sent_total = 0;
	for (int i = 0; i < P; ++i) {
		sent_total += prod_cnt[i];
		printf("producer[%d]=%llu\n", i, (unsigned long long)prod_cnt[i]);
	}
	printf("consumed_total=%llu expected=%llu sent_total=%llu\n",
		(unsigned long long)got_total,
		(unsigned long long)(msgs * (uint64_t)P),
		(unsigned long long)sent_total);
	return 0;
}

