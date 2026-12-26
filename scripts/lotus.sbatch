#!/bin/bash
#SBATCH --job-name=parallelcrack
#SBATCH --partition=compute
#SBATCH --nodes=1
#SBATCH --ntasks=48
#SBATCH --time=01:00:00
#SBATCH --output=results/bench-%j.out

# Usage: sbatch scripts/lotus.sbatch
# Small: PROCS="1 2 4 8" REPEATS=3 sbatch -n 8 -t 10 scripts/lotus.sbatch

set -eo pipefail

STRATEGIES=${STRATEGIES:-"collective async direct nonblocking"}
PROCS=${PROCS:-"1 2 4 8 16 32 48"}
REPEATS=${REPEATS:-5}
LENGTH=${LENGTH:-4}

module load OpenSSL/3
make

echo "commit=$(git rev-parse HEAD) node=$SLURM_JOB_NODELIST"
lscpu | grep "Model name"

total=$((95 ** LENGTH))
middle=$((total / 2))

# run <csv file> <expected "found,tried"> <program arguments...>
run() {
    local csv=$1 expected=$2
    shift 2
    echo "strategy,nprocs,length,found,tried,wall_seconds" > "$csv"
    for strategy in $STRATEGIES; do
        for np in $PROCS; do
            for ((i = 0; i < REPEATS; i++)); do
                row=$(srun --mpi=pmix -n "$np" ./"$strategy" "$@" | tail -1)
                echo "$row"
                [[ "$row" == *,$expected,* ]] || { echo "WRONG RESULT"; exit 1; }
                echo "$row" >> "$csv"
            done
        done
    done
}

run "results/full_$SLURM_JOB_ID.csv" "-1,$total" "$LENGTH"
run "results/stop_$SLURM_JOB_ID.csv" "$middle,*" "$LENGTH" "$middle"
echo "All runs passed"
