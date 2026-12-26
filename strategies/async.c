/*
 * Async: ranks search on their own and talk only through rank 0.
 *
 * Every worker sends rank 0 one DONE message: the password number, or -1.
 * Rank 0 sends every worker one STOP message.
 */
#include "../search.h"

#define DONE 100
#define STOP 101

static long worker(void)
{
    long i = rank, found = -1;
    int stopped = 0;
    MPI_Request stop;

    /* Listen for STOP from the beginning, and check for it after every batch. */
    MPI_Irecv(NULL, 0, MPI_INT, 0, STOP, MPI_COMM_WORLD, &stop);

    while (found < 0 && i < total && !stopped) {
        found = search_batch(&i);
        if (found < 0) {
            MPI_Test(&stop, &stopped, MPI_STATUS_IGNORE);
        }
    }

    MPI_Send(&found, 1, MPI_LONG, 0, DONE, MPI_COMM_WORLD);
    MPI_Wait(&stop, MPI_STATUS_IGNORE);   /* returns at once if STOP already came */
    return found;
}

/* Rank 0 searches its own share and listens to the workers. */
static long coordinator(void)
{
    long i = 0, found = -1, answer;
    int running = size - 1;   /* workers that have not sent DONE yet */

    while (found < 0 && (i < total || running > 0)) {
        int arrived = 1;
        if (i < total) {
            found = search_batch(&i);
            MPI_Iprobe(MPI_ANY_SOURCE, DONE, MPI_COMM_WORLD, &arrived, MPI_STATUS_IGNORE);
        }
        /* With no work of our own left, this just waits for the next DONE. */
        if (found < 0 && arrived) {
            MPI_Recv(&found, 1, MPI_LONG, MPI_ANY_SOURCE, DONE, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            running--;
        }
    }

    for (int r = 1; r < size; r++) {
        MPI_Send(NULL, 0, MPI_INT, r, STOP, MPI_COMM_WORLD);
    }
    for (; running > 0; running--) {
        MPI_Recv(&answer, 1, MPI_LONG, MPI_ANY_SOURCE, DONE, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
    return found;
}

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    setup(argc, argv);

    long found;
    if (rank == 0) {
        found = coordinator();
    } else {
        found = worker();
    }

    report("async", found);
    MPI_Finalize();
    return 0;
}
