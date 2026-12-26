/*
 * Collective: after every batch all ranks meet in MPI_Allreduce and decide
 * together whether to stop.
 */
#include "../search.h"

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    setup(argc, argv);

    long i = rank, found = -1;
    int working = 1;

    while (found < 0 && working) {
        long match = search_batch(&i);
        int have_work = i < total;

        MPI_Allreduce(&match, &found, 1, MPI_LONG, MPI_MAX, MPI_COMM_WORLD);
        MPI_Allreduce(&have_work, &working, 1, MPI_INT, MPI_MAX, MPI_COMM_WORLD);
    }

    report("collective", found);
    MPI_Finalize();
    return 0;
}
