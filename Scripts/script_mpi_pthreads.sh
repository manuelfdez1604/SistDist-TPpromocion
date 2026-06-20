#!/bin/bash
#SBATCH -N 2
#SBATCH --exclusive
#SBATCH --partition=Blade
#SBATCH --tasks-per-node=1
#SBATCH -o directorioSalida/output_%j.txt
#SBATCH -e directorioSalida/errors_%j.txt
#SBATCH --time=00:03:00
mpirun --bind-to none nreinas_mpi_pthreads $1 $2