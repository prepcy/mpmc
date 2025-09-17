CC ?= gcc
CFLAGS ?= -O3 -std=c11 -Wall -Wextra -pedantic -DNDEBUG
AR ?= ar
RANLIB ?= ranlib

PREFIX ?= ./build/
LIBNAME = libmpmc_ring.a

SRC = mpmc_ring.c
OBJ = $(SRC:.c=.o)

.PHONY: all clean install test

all: $(PREFIX)/$(LIBNAME) test

$(PREFIX)/$(LIBNAME): $(OBJ)
	@mkdir -p $(PREFIX)
	$(AR) rcs $@ $(OBJ)
	$(RANLIB) $@

%.o: %.c mpmc_ring.h
	$(CC) $(CFLAGS) -c $< -o $@

install: all
	@mkdir -p $(PREFIX)/include
	cp -f mpmc_ring.h $(PREFIX)/include/

clean:
	rm -rf $(OBJ) $(PREFIX) test_mpmc

test: all
	$(CC) $(CFLAGS) -DTEST_MAIN -o test_mpmc test_mpmc.c $(PREFIX)/$(LIBNAME) -lpthread

