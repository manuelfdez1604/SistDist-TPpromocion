#ifndef NREINAS_PTHREADS_SOURCE_H
#define NREINAS_PTHREADS_SOURCE_H

#define MAXSIZE 24
#define MINSIZE 2

//Cantidad de reinas que coloca de manera secuencial el hilo maestro antes de repartir las tareas
#define PROFUNDIDAD_CORTE 3

//Tamaño del buffer de tareas
#define CAPACIDAD_COLA 10000

//Estructura para el envío de parámetros al módulo de pthreads
typedef struct {
    int N;
    int num_hilos;
    int id;
    int nProcs;
} par_t;

void NQueens(par_t pars, long int *TOTAL_LOCAL);

#endif