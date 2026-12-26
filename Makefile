# ParallelCrack
#
# On lotus, add OpenSSL first:
#     module load OpenSSL/3

MPICC=mpicc
CFLAGS=-Wno-stringop-overflow -Wno-unused-parameter -Wno-format-overflow -Wall -Wextra -Werror -g -O3 -msse4.2 -rdynamic

# macOS: different compiler, and OpenSSL comes from Homebrew
ifeq ($(shell uname),Darwin)
SSL=$(shell brew --prefix openssl@3)
CFLAGS=-Wall -Wextra -Werror -g -O3 -I$(SSL)/include -L$(SSL)/lib
endif

all: collective async direct nonblocking

collective: strategies/collective.c search.h
	$(MPICC) $(CFLAGS) -o $@ strategies/collective.c -lcrypto

async: strategies/async.c search.h
	$(MPICC) $(CFLAGS) -o $@ strategies/async.c -lcrypto

direct: strategies/direct.c search.h
	$(MPICC) $(CFLAGS) -o $@ strategies/direct.c -lcrypto

nonblocking: strategies/nonblocking.c search.h
	$(MPICC) $(CFLAGS) -o $@ strategies/nonblocking.c -lcrypto

test: all
	bash scripts/test.sh collective async direct nonblocking

# separate benchmark: MPI_Allreduce vs. MPI_Reduce + MPI_Bcast
BUILD=build
mpi-latency: scripts/mpi_latency.c
	mkdir -p $(BUILD)
	$(MPICC) $(CFLAGS) -o $(BUILD)/mpi_latency scripts/mpi_latency.c

clean:
	rm -rf collective async direct nonblocking $(BUILD) *.dSYM

.PHONY: all test mpi-latency clean
