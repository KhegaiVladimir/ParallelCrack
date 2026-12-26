#!/bin/bash
#SBATCH --job-name=nodes
#SBATCH --partition=compute
#SBATCH --nodes=16
#SBATCH --ntasks-per-node=48
#SBATCH --time=01:00:00
#SBATCH --output=results/nodes-%j.out

LENGTH=${LENGTH:-5}

module load OpenSSL/3
make

for nodes in 1 2 4 8 16; do
    if [ $nodes -gt $SLURM_JOB_NUM_NODES ]; then
        break
    fi
    np=$((nodes * 48))
    for i in 1 2 3; do
        for strategy in collective async direct nonblocking; do
            srun --mpi=pmix -N $nodes -n $np ./$strategy $LENGTH | tail -1
        done
    done
done

echo "Done"
