/*
 * The problem that every strategy solves: find a password by its SHA-256.
 * Everything here is shared, so only the communication differs between strategies.
 */
#include <mpi.h>
#include <openssl/evp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK 2000      /* passwords to try between talking to other ranks */
#define SYMBOLS 95      /* printable ASCII, from space (32) to ~ (126) */
#define MAX_LENGTH 9    /* 95^10 does not fit in a long */

static int rank, size;
static int length;               /* password length */
static long total;               /* 95 ^ length, all possible passwords */
static unsigned char target[32]; /* hash of the password we look for */
static long tried = 0;           /* passwords this rank has checked */
static double start;

/* 0 -> "    ", 1 -> "   !", 2 -> "   \"", ... (32 is the first printable character) */
static void number_to_password(long number, char *password)
{
    for (int i = length - 1; i >= 0; i--) {
        password[i] = (char)(32 + number % SYMBOLS);
        number /= SYMBOLS;
    }
    password[length] = '\0';
}

static void hash(const char *text, unsigned char *out)
{
    EVP_Digest(text, strlen(text), out, NULL, EVP_sha256(), NULL);
}

/*
 * Try the next CHECK passwords of this rank: *i, *i + size, *i + 2*size, ...
 * Returns the number of the matching password, or -1.
 */
static long search_batch(long *i)
{
    char password[MAX_LENGTH + 1];
    unsigned char result[32];

    for (int n = 0; n < CHECK && *i < total; n++) {
        long number = *i;
        *i += size;
        tried++;

        number_to_password(number, password);
        hash(password, result);
        if (memcmp(result, target, 32) == 0) {
            return number;
        }
    }
    return -1;
}

/*
 * Usage: ./strategy <length> [number]
 * With a number, look for that password. Without it, no password matches, so
 * every rank searches its whole share (use this to measure scaling).
 */
static void setup(int argc, char **argv)
{
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    long number = 0;
    if (argc > 1) {
        length = atoi(argv[1]);
    }
    if (argc > 2) {
        number = atol(argv[2]);
    }

    total = 1;
    for (int i = 0; i < length && i < MAX_LENGTH; i++) {
        total *= SYMBOLS;
    }

    if (length < 1 || length > MAX_LENGTH || number < 0 || number >= total) {
        if (rank == 0) {
            fprintf(stderr, "Usage: %s <length 1-%d> [password number]\n", argv[0], MAX_LENGTH);
        }
        MPI_Finalize();
        exit(1);
    }

    if (argc > 2) {
        char password[MAX_LENGTH + 1];
        number_to_password(number, password);
        hash(password, target);
    } else {
        hash("no match", target);
    }

    MPI_Barrier(MPI_COMM_WORLD);
    start = MPI_Wtime();
}

/* Print the result as CSV. Only rank 0 has to know what was found. */
static void report(const char *strategy, long found)
{
    double seconds = MPI_Wtime() - start, slowest;
    long all_tried;
    MPI_Reduce(&seconds, &slowest, 1, MPI_DOUBLE, MPI_MAX, 0, MPI_COMM_WORLD);
    MPI_Reduce(&tried, &all_tried, 1, MPI_LONG, MPI_SUM, 0, MPI_COMM_WORLD);

    if (rank == 0) {
        printf("strategy,nprocs,length,found,tried,wall_seconds\n");
        printf("%s,%d,%d,%ld,%ld,%.6f\n", strategy, size, length, found, all_tried, slowest);
    }
}
