#include <mpi.h>
#include <stdio.h>

enum { WARMUP = 100, ITERATIONS = 10000 };

static void reduce_and_broadcast(const long long *input, long long *sum)
{
    MPI_Reduce(input, sum, 1, MPI_LONG_LONG_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Bcast(sum, 1, MPI_LONG_LONG_INT, 0, MPI_COMM_WORLD);
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);

    int rank, ranks;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &ranks);

    MPI_Comm shared;
    MPI_Comm_split_type(MPI_COMM_WORLD, MPI_COMM_TYPE_SHARED, rank,
                        MPI_INFO_NULL, &shared);
    int local_rank;
    MPI_Comm_rank(shared, &local_rank);
    const int node_leader = local_rank == 0;
    int nodes;
    MPI_Reduce(&node_leader, &nodes, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);
    MPI_Comm_free(&shared);

    const long long input = (long long)rank + 1;
    const long long expected = (long long)ranks * (ranks + 1LL) / 2;
    long long allreduce_sum, broadcast_sum;

    for (int i = 0; i < WARMUP; ++i) {
        MPI_Allreduce(&input, &allreduce_sum, 1, MPI_LONG_LONG_INT,
                      MPI_SUM, MPI_COMM_WORLD);
        reduce_and_broadcast(&input, &broadcast_sum);
    }

    MPI_Barrier(MPI_COMM_WORLD);
    double started = MPI_Wtime();
    for (int i = 0; i < ITERATIONS; ++i) {
        MPI_Allreduce(&input, &allreduce_sum, 1, MPI_LONG_LONG_INT,
                      MPI_SUM, MPI_COMM_WORLD);
    }
    double elapsed[2];
    elapsed[0] = MPI_Wtime() - started;

    MPI_Barrier(MPI_COMM_WORLD);
    started = MPI_Wtime();
    for (int i = 0; i < ITERATIONS; ++i) {
        reduce_and_broadcast(&input, &broadcast_sum);
    }
    elapsed[1] = MPI_Wtime() - started;

    const int incorrect = allreduce_sum != expected || broadcast_sum != expected;
    int any_incorrect;
    MPI_Allreduce(&incorrect, &any_incorrect, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);

    double max_elapsed[2];
    MPI_Reduce(elapsed, max_elapsed, 2, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    if (rank == 0 && any_incorrect) {
        fprintf(stderr, "Incorrect reduction result\n");
    }
    if (rank == 0 && !any_incorrect) {
        puts("nodes,ranks,iterations,allreduce_us,reduce_bcast_us");
        printf("%d,%d,%d,%.6f,%.6f\n", nodes, ranks, ITERATIONS,
               max_elapsed[0] * 1e6 / ITERATIONS,
               max_elapsed[1] * 1e6 / ITERATIONS);
    }

    MPI_Finalize();
    return any_incorrect;
}
