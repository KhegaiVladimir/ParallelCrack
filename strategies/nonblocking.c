/*
 * Nonblocking: like collective, but nobody waits. Ranks start MPI_Iallreduce
 * and keep searching until it completes, then start the next round.
 */
#include "../search.h"

#define WORKING -1   /* not found yet, still searching */
#define FINISHED -2  /* not found, no passwords left */

int main(int argc, char **argv)
{
    MPI_Init(&argc, &argv);
    setup(argc, argv);

    long i = rank, found = -1;
    long send = WORKING, answer = WORKING;
    int done;
    MPI_Request request;

    MPI_Iallreduce(&send, &answer, 1, MPI_LONG, MPI_MAX, MPI_COMM_WORLD, &request);

    while (1) {
        if (found < 0 && i < total) {
            found = search_batch(&i);
        }

        MPI_Test(&request, &done, MPI_STATUS_IGNORE);
        if (!done) {
            continue;
        }
        if (answer != WORKING) {
            break;      /* everyone gets the same answer, so everyone stops here */
        }

        if (found >= 0) {
            send = found;
        } else if (i < total) {
            send = WORKING;
        } else {
            send = FINISHED;
        }
        MPI_Iallreduce(&send, &answer, 1, MPI_LONG, MPI_MAX, MPI_COMM_WORLD, &request);
    }

    if (answer == FINISHED) {
        answer = -1;
    }
    report("nonblocking", answer);
    MPI_Finalize();
    return 0;
}
