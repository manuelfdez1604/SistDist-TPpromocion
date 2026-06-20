#!/bin/bash
#SBATCH -N 1
#SBATCH --exclusive
#SBATCH --partition=Blade
#SBATCH -o directorioSalida/output_%j.txt
#SBATCH -e directorioSalida/errors_%j.txt
#SBATCH --time=00:10:00
./nreinas $1