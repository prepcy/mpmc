Standalone MPMC Ring (C11)

Build:

make -C standalone_mpmc

Installs to ./standalone_mpmc/build with:

make -C standalone_mpmc install

Linking (example):

gcc -O3 -std=c11 your_app.c -Istandalone_mpmc/build/include standalone_mpmc/build/libmpmc_ring.a -lpthread

API:
- mpmc_ring_create(size_t capacity)
- mpmc_ring_free(mpmc_ring_t *r)
- mpmc_ring_enqueue(mpmc_ring_t *r, void *value)
- mpmc_ring_dequeue(mpmc_ring_t *r, void **out)
- mpmc_ring_enqueue_burst(...)
- mpmc_ring_dequeue_burst(...)

Test:

make -C standalone_mpmc test
./standalone_mpmc/test_mpmc 65536 2 2 100000

