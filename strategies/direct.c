/*
 * Direct: the rank that finds the password tells everyone itself.
 * There is no coordinator.
 */
#include "../search.h"

#define FOUND 100

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    setup(argc, argv);

    long i = rank, found = -1, message, answer;
    int stopped = 0;
    MPI_Request listen;

    /* Anyone can be the finder, so listen to everyone. */
    MPI_Irecv(&message, 1, MPI_LONG, MPI_ANY_SOURCE, FOUND, MPI_COMM_WORLD, &listen);

    while (found < 0 && i < total && !stopped) {
        found = search_batch(&i);
        if (found >= 0) {
            /* Tell everyone, including myself, so that every listen completes. */
            for (int r = 0; r < size; r++) {
                MPI_Send(&found, 1, MPI_LONG, r, FOUND, MPI_COMM_WORLD);
            }
        } else {
            MPI_Test(&listen, &stopped, MPI_STATUS_IGNORE);
        }
    }

    /* Meet once at the end. If nobody found it, no message is coming: stop listening. */
    MPI_Allreduce(&found, &answer, 1, MPI_LONG, MPI_MAX, MPI_COMM_WORLD);
    if (answer < 0) {
        MPI_Cancel(&listen);
    }
    MPI_Wait(&listen, MPI_STATUS_IGNORE);

    report("direct", answer);
    MPI_Finalize();
    return 0;
}
