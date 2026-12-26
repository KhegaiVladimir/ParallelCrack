# ParallelCrack

The same problem solved with different MPI strategies, to see which one is faster.

The problem: find a password by its SHA-256, trying every combination of the 95 printable
characters. The program makes up the password itself. The project grew out of COMP 380
coursework.

## Strategies

Each file in [`strategies/`](strategies) is a separate program.

| Strategy | How ranks agree to stop |
|---|---|
| [`collective`](strategies/collective.c) | After every batch all ranks meet in `MPI_Allreduce`. Simple, but everyone waits for the slowest. |
| [`async`](strategies/async.c) | Ranks report to rank 0, which tells everyone to stop. Nobody waits, but rank 0 has extra work. |
| [`direct`](strategies/direct.c) | The rank that finds the password messages everyone itself. No coordinator. |

The search itself is in [`search.h`](search.h) and is the same for all of them: rank `r` of
`P` tries passwords `r, r+P, r+2P, ...`

## Build and run

```sh
module load OpenSSL/3           # Lotus only
make

mpirun -np 4 ./async 4          # try every 4-character password
mpirun -np 4 ./async 4 700      # find password number 700, then stop
make test
```

On Lotus:

```sh
sbatch scripts/lotus.sbatch                 # all strategies, 1-48 processes
sbatch scripts/lotus_mpi_latency.sbatch     # Allreduce vs. Reduce + Bcast, 1-8 nodes
```

To add a strategy, put a new `.c` file in `strategies/` and add it to the `Makefile`.

## Results

One Lotus node (AMD EPYC 7352), median of 3 runs. This run used 5-letter passwords
(a-z only, 11,881,376 candidates); the program now uses all 95 printable characters.

**Full sweep** (every candidate is checked)

| Processes | collective | speedup | async | speedup |
|---:|---:|---:|---:|---:|
| 1 | 4.675 s | 1.00× | 4.638 s | 1.00× |
| 2 | 2.447 s | 1.91× | 2.393 s | 1.94× |
| 4 | 1.223 s | 3.82× | 1.215 s | 3.82× |
| 8 | 0.631 s | 7.41× | 0.615 s | 7.54× |

**Early termination** (target in the middle, stop when found)

| Processes | collective | async |
|---:|---:|---:|
| 1 | 2.407 s | 2.401 s |
| 2 | 1.226 s | 1.185 s |
| 4 | 0.614 s | 0.585 s |
| 8 | 0.315 s | 0.306 s |

![Full-sweep scaling](results/job27836/fullsweep.svg)

**Why it looks like this**

* Scaling is close to linear because ranks split the work evenly and talk rarely.
* Async was about 2.5% faster at 8 processes in the full sweep, where collective spent
  about 0.05 s syncing. At 2 and 4 processes the runs overlap, so it is a tie.
* `direct`, more than 8 processes, and multiple nodes have not been measured yet. That is where a
  bigger difference could show up.

Measured on 2026-11-12 with commit `36f4cdb`; the code has been rewritten since, with
the same search and the same way of communicating. Raw data:
[`results/job27836`](results/job27836).
