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
| [`nonblocking`](strategies/nonblocking.c) | Like `collective`, but with `MPI_Iallreduce`: ranks keep searching while the answer is collected. |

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
sbatch scripts/nodes.sbatch                 # all strategies, 1-16 nodes
sbatch scripts/lotus_mpi_latency.sbatch     # Allreduce vs. Reduce + Bcast, 1-8 nodes
```

To add a strategy, put a new `.c` file in `strategies/` and add it to the `Makefile`.

## Results

### 1 to 16 nodes

Full sweep: every 5-character password is checked (95⁵ = 7,737,809,375), 48 processes per
node, median of 3 runs. Efficiency is relative to 48 processes of the same strategy.

| Processes | collective | async | direct | nonblocking |
|---:|---:|---:|---:|---:|
| 48 | 78.58 s | 72.38 s | 71.77 s | 72.52 s |
| 96 | 39.81 s | 35.99 s | 35.90 s | 36.03 s |
| 192 | 21.24 s | 18.18 s | 18.22 s | 18.25 s |
| 384 | 11.53 s | 9.20 s | 9.32 s | 9.22 s |
| 768 | 7.62 s | 4.99 s | 4.79 s | 4.84 s |
| Efficiency at 768 | 64% | 91% | 94% | 94% |

![Scaling from 48 to 768 processes](results/job29329/nodes.svg)

**Why it looks like this**

* `collective` falls behind as processes are added: at 768 it takes 58% longer than
  `nonblocking`. All ranks meet after every batch, about 5,000 times, and each time wait for
  the slowest one.
* `nonblocking` shares the same information but searches while the answer is collected, and
  that brings efficiency from 64% to 94%. So waiting is the main cost, not the messages.
  It also uses one reduction per round instead of two, which may explain a small part.
* `direct` and `nonblocking` are tied. `async` is about 4% slower than `direct` at 768, the
  same as in an earlier run ([`results/job29327`](results/job29327)).
* Stopping early after a password is found has not been measured on several nodes.

Measured on 2026-12-26 with commit `2f36df6`. Raw data: [`results/job29329`](results/job29329).

### Earlier run: 1 to 8 processes

One node (AMD EPYC 7352), 5-letter passwords (a-z only, 11,881,376 candidates), median of 3
runs. `direct` did not exist yet.

| Processes | Full sweep: collective | async | Stop when found: collective | async |
|---:|---:|---:|---:|---:|
| 1 | 4.675 s | 4.638 s | 2.407 s | 2.401 s |
| 2 | 2.447 s | 2.393 s | 1.226 s | 1.185 s |
| 4 | 1.223 s | 1.215 s | 0.614 s | 0.585 s |
| 8 | 0.631 s | 0.615 s | 0.315 s | 0.306 s |

With this few processes the strategies are almost tied. Measured on 2026-11-12 with commit
`36f4cdb`, before the code was rewritten. Raw data: [`results/job27836`](results/job27836).
