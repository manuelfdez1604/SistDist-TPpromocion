#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <mpi.h>
#include "nreinas_pthreads_source.h"

/* Time in seconds from some point in the past */
double dwalltime();

//Función principal de cada proceso
static void mpi_function(int N, int id, int nProcs, int num_hilos, long int *TOTAL) {
    
    //Parámetros para enviar al módulo de pthreads
    par_t pars;
    pars.N = N;
    pars.num_hilos = num_hilos;
    pars.id = id;
    pars.nProcs = nProcs;
    
    long int TOTAL_LOCAL;
    NQueens(pars,&TOTAL_LOCAL); //Llama al módulo de pthreads

    //Se suman los resultados de todos los nodos
    MPI_Reduce(&TOTAL_LOCAL,TOTAL,1,MPI_LONG,MPI_SUM,0,MPI_COMM_WORLD);
}


int main(int argc, char *argv[]) {
    int N, id, nProcs, provided, num_hilos;
	double tIni, tFin;
    long int TOTAL = 0;

    //Se inicializa MPI verificando que el soporte disponible sea el requerido
    MPI_Init_thread(&argc,&argv,MPI_THREAD_FUNNELED,&provided);
    if (provided<MPI_THREAD_FUNNELED) {
        printf("ERROR: La implementación de MPI no soporta MPI_THREAD_FUNNELED.\n");
        MPI_Finalize();
        return 1;
    }

    MPI_Comm_rank(MPI_COMM_WORLD, &id);
    MPI_Comm_size(MPI_COMM_WORLD, &nProcs);

    if ((argc<3) || ((N = atoi(argv[1])) <= 0) || ((num_hilos = atoi(argv[2])) <= 0)) {
        if(id==0) printf("\nError en los parametros. Usar: mpirun -np %s N <hilos por nodo>\n", argv[0]);
        MPI_Finalize();
        return 1;
    }

    //Se sincronizan los procesos antes de tomar el tiempo
    MPI_Barrier(MPI_COMM_WORLD);
    if (id==0) tIni=dwalltime();

	//Cada proceso invoca a la función principal
    mpi_function(N,id,nProcs,num_hilos,&TOTAL);
FI

    //El proceso 0 tiene la suma global
    if (id==0) {
        tFin = dwalltime();

		printf("Numero de procesos: %d\n", nProcs);
		printf("Numero de resultados: %lu -  Tiempo Total: %f segundos \n", TOTAL, tFin-tIni);
	}

    MPI_Finalize();
    return 0;
}

double dwalltime(void){
        double sec;
        struct timeval tv;

        gettimeofday(&tv,NULL);
        sec = tv.tv_sec + tv.tv_usec/1000000.0;
        return sec;
}