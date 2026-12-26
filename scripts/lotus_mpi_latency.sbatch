#!/bin/bash
#SBATCH --job-name=mpi-latency
#SBATCH --partition=compute
#SBATCH --nodes=8
#SBATCH --ntasks=32
#SBATCH --ntasks-per-node=4
#SBATCH --time=00:10:00
#SBATCH --output=mpi-latency-%j.out

set -euo pipefail
export LC_ALL=C

cd "${SLURM_SUBMIT_DIR:?Submit this script with sbatch from the repository root}"
job_id="${SLURM_JOB_ID:?This script requires a Slurm allocation}"
ranks_per_node=4
repeats=5

mkdir -p results
csv="results/mpi_latency_${job_id}.csv"
partial_csv="${csv}.partial"
build_dir=$(mktemp -d "results/.mpi_latency_${job_id}.XXXXXX")
binary="$build_dir/mpi_latency"
trap 'rm -rf -- "$build_dir"' EXIT
make BUILD="$build_dir" mpi-latency

header='nodes,ranks,iterations,allreduce_us,reduce_bcast_us'
printf 'repeat,%s\n' "$header" > "$partial_csv"

for nodes in 1 2 4 8; do
    ranks=$((nodes * ranks_per_node))
    row_pattern="^${nodes},${ranks},[1-9][0-9]*,[0-9]+\.[0-9]+,[0-9]+\.[0-9]+$"
    for ((repeat = 1; repeat <= repeats; ++repeat)); do
        printf 'Measuring %d nodes, %d ranks, repeat %d/%d\n' \
            "$nodes" "$ranks" "$repeat" "$repeats"
        output=$(srun --mpi=pmix --exact --kill-on-bad-exit=1 \
            --nodes="$nodes" --ntasks="$ranks" --ntasks-per-node="$ranks_per_node" \
            --cpus-per-task=1 --cpu-bind=cores "$binary")
        row=${output#*"$header"$'\n'}
        if [[ "$output" != "$header"$'\n'* || ! "$row" =~ $row_pattern ]]; then
            printf 'Unexpected MPI output for %d nodes and %d ranks:\n%s\n' \
                "$nodes" "$ranks" "$output" >&2
            exit 1
        fi
        printf '%d,%s\n' "$repeat" "$row" >> "$partial_csv"
    done
done

mv -- "$partial_csv" "$csv"
printf 'Results saved to %s\n' "$csv"
