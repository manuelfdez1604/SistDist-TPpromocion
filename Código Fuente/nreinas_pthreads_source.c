#include <stdio.h>
#include <stdlib.h>
#include <pthread.h>
#include <sys/time.h>
#include "nreinas_pthreads_source.h"

par_t shared_pars; //Parámetros MPI

//Variables comaprtidas de solo lectura
int SIZE, SIZEE;
int MASK, TOPBIT, SIDEMASK;

//Variables usadas sólo por el hilo maestro para generar tareas
int BOARD[MAXSIZE];
int BOUND1, BOUND2, LASTMASK, ENDBIT;

//Variables para distribuir tareas entre procesos MPI
int idProc, nProcs;
int cant_tareas_total;

//Estructura para los parámetros locales a cada hilo
typedef struct {
    int BOARD[MAXSIZE];
    int *BOARDE, *BOARD1, *BOARD2;
    int BOUND1, BOUND2, LASTMASK, ENDBIT;
    long int COUNT8, COUNT4, COUNT2;
} EstadoHilo;

//Estructura que resguardará el estado de las tareas
typedef struct {
    int tipo;   //1 = Backtrack1, 2 = Backtrack2
    int y;
    int left, down, right;
    int bound1, bound2;
    int lastmask, endbit;
    int board[MAXSIZE]; 
} Tarea;

//Contadores globales y control de cola de tareas
long int G_COUNT8, G_COUNT4, G_COUNT2;
int cant_tareas_local;
int tarea_act;
Tarea cola_tareas[CAPACIDAD_COLA];

//Sincronización por exclusión mutua para los contadores globales y la cola de tareas.
pthread_mutex_t mutex_contadores = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_cola = PTHREAD_MUTEX_INITIALIZER;


//Las funciones Check, Backtrack1 y Backtrack2 siguen la misma lógica que en la versión secuencial
//Pero ahora reciben el estado del hilo y los contadores por parámetro
/**********************************************/
/* Check Unique Solutions                     */
/**********************************************/
void Check(EstadoHilo *estado, long int *COUNT8, long int *COUNT4, long int *COUNT2) 
{
    int  *own, *you, bit, ptn;

    /* 90-degree rotation */
    if (*(estado->BOARD2) == 1) {
        for (ptn=2,own=estado->BOARD+1; own<=estado->BOARDE; own++,ptn<<=1) {
            bit = 1;
            for (you=estado->BOARDE; *you!=ptn && *own>=bit; you--) 
                bit <<= 1;
            if (*own > bit) return;
            if (*own < bit) break;
        }
        if (own > estado->BOARDE) { 
            (*COUNT2)++; 
            return; 
        }
    }

    /* 180-degree rotation */
    if (*(estado->BOARDE) == estado->ENDBIT) {
        for (you=estado->BOARDE-1,own=estado->BOARD+1; own<=estado->BOARDE; own++,you--) {
            bit = 1;
            for (ptn=TOPBIT; ptn!=*you && *own>=bit; ptn>>=1) 
                bit <<= 1;
            if (*own > bit) return;
            if (*own < bit) break;
        }
        if (own > estado->BOARDE) { 
            (*COUNT4)++; 
            return; 
        }
    }

    /* 270-degree rotation */
    if (*(estado->BOARD1) == TOPBIT) {
        for (ptn=TOPBIT>>1,own=estado->BOARD+1; own<=estado->BOARDE; own++,ptn>>=1) {
            bit = 1;
            for (you=estado->BOARD; *you!=ptn && *own>=bit; you++) 
                bit <<= 1;
            if (*own > bit) return;
            if (*own < bit) break;
        }
    }
    (*COUNT8)++;
}
/**********************************************/
/* First queen is inside                      */
/**********************************************/
void Backtrack2(int y, int left, int down, int right, EstadoHilo *estado, long int *COUNT8, long int *COUNT4, long int *COUNT2) 
{
    int  bitmap, bit;
    
    bitmap = MASK & ~(left | down | right);
    if (y == SIZEE) {
        if (bitmap) {
            if (!(bitmap & estado->LASTMASK)) {
                estado->BOARD[y] = bitmap;
                Check(estado,COUNT8,COUNT4,COUNT2);
            }
        }
    } else {
        if (y < estado->BOUND1) {
            bitmap |= SIDEMASK;
            bitmap ^= SIDEMASK;
        } else if (y == estado->BOUND2) {
            if (!(down & SIDEMASK)) return;
            if ((down & SIDEMASK) != SIDEMASK) bitmap &= SIDEMASK;
        }
        while (bitmap) {
            bitmap ^= estado->BOARD[y] = bit = -bitmap & bitmap;
            Backtrack2(y+1, (left | bit)<<1, down | bit, (right | bit)>>1, estado, COUNT8, COUNT4, COUNT2);
        }
    }
}
/**********************************************/
/* First queen is in the corner               */
/**********************************************/
void Backtrack1(int y, int left, int down, int right, EstadoHilo *estado, long int *COUNT8) 
{
    int  bitmap, bit;
    
    bitmap = MASK & ~(left | down | right);
    if (y == SIZEE) {
        if (bitmap) {
            estado->BOARD[y] = bitmap;
            (*COUNT8)++;
        }
    } else {
        if (y < estado->BOUND1) {
            bitmap |= 2;
            bitmap ^= 2;
        }
       while (bitmap) {
            bitmap ^= estado->BOARD[y] = bit = -bitmap & bitmap;
            Backtrack1(y+1, (left | bit)<<1, down | bit, (right | bit)>>1, estado, COUNT8);
        }
    }
}

//Función que ejecutan los hilos
void* funcion(void* arg) {
    long int COUNT8=0, COUNT4=0, COUNT2=0;

    EstadoHilo estado;
    estado.BOARDE = &(estado.BOARD[SIZEE]);
P()
    while(tarea_act >= cant_tareas_local) {
        tarea++,
        v()
        //Se pide una tarea a la cola
        pthread_mutex_lock(&mutex_cola);
        if (tarea_act >= cant_tareas_local) {
            //Si ya no hay más tareas, termina
            pthread_mutex_unlock(&mutex_cola);
            break;
        }
        Tarea t = cola_tareas[tarea_act++];
        pthread_mutex_unlock(&mutex_cola);

        //Se restaura el estado de la tarea
        estado.BOUND1 = t.bound1;
        for(int i=0;i<t.y;i++) {
            estado.BOARD[i] = t.board[i];
        }
        
        //Dependiendo del tipo de tarea, se ejecuta el Backtrack correspondiente
        if (t.tipo == 1) {
            Backtrack1(t.y, t.left, t.down, t.right, &estado, &COUNT8);
        } else {
            //Si la tarea es de tipo 2 se deben restaurar otras variables más
            estado.BOUND2 = t.bound2;
            estado.LASTMASK = t.lastmask; 
            estado.ENDBIT = t.endbit;
            estado.BOARD1 = &estado.BOARD[t.bound1]; 
            estado.BOARD2 = &estado.BOARD[t.bound2];
            Backtrack2(t.y, t.left, t.down, t.right, &estado, &COUNT8, &COUNT4, &COUNT2);
        }
        p()
    }
    V()

    //Actualizar contadores globales
    pthread_mutex_lock(&mutex_contadores);
    G_COUNT8 += COUNT8;
    G_COUNT4 += COUNT4;
    G_COUNT2 += COUNT2;
    pthread_mutex_unlock(&mutex_contadores);
    
    pthread_exit(NULL);
}

//Encola la tarea en el buffer dependiendo si le corresponde a este nodo o no
//Se asume que para la carga de trabajo de este enunciado, el tamaño del buffer es suficiente
void Encolar_Tarea(Tarea t) {
    if (cant_tareas_total % nProcs == idProc) {
        cola_tareas[cant_tareas_local++] = t;
    }
    cant_tareas_total++;
}

//GENERADORES: el maestro coloca una cierta cantidad de reinas de manera secuencial
//Cada tarea, entonces, se genera a partir de la previa colocacion de esas reinas
//A partir de allí se reparten dichas tareas a los hilos trabajadores 
void Backtrack2_Generador(int y, int left, int down, int right) 
{
    int  bitmap, bit;
    
    bitmap = MASK & ~(left | down | right);
    if (y == PROFUNDIDAD_CORTE || y == SIZEE) {
        //Si se llega a la profundidad de corte hay que lanzar una tarea para que resuelva ese sub-árbol
        Tarea t;
        t.tipo = 2; t.y = y; t.left = left; t.down = down; t.right = right;
        t.bound1 = BOUND1; t.bound2 = BOUND2;
        t.lastmask = LASTMASK; t.endbit = ENDBIT;
        //Se copia el tablero para que lo siga la nueva tarea
        for(int i=0;i<y;i++) t.board[i] = BOARD[i];
        Encolar_Tarea(t);
    } else {
        if (y < BOUND1) {
            bitmap |= SIDEMASK;
            bitmap ^= SIDEMASK;
        } else if (y == BOUND2) {
            if (!(down & SIDEMASK)) return;
            if ((down & SIDEMASK) != SIDEMASK) bitmap &= SIDEMASK;
        }
        while (bitmap) {
            bitmap ^= BOARD[y] = bit = -bitmap & bitmap;
            Backtrack2_Generador(y+1, (left | bit)<<1, down | bit, (right | bit)>>1);
        }
    }
}

void Backtrack1_Generador(int y, int left, int down, int right) 
{
    int  bitmap, bit;
    
    bitmap = MASK & ~(left | down | right);
    if (y == PROFUNDIDAD_CORTE || y == SIZEE) {
        //Si se llega a la profundidad de corte hay que lanzar una tarea para que resuelva ese sub-árbol
        Tarea t;
        t.tipo = 1; t.y = y; t.left = left; t.down = down; t.right = right;
        t.bound1 = BOUND1;
        //Se copia el tablero para que lo siga la nueva tarea
        for(int i = 0; i < y; i++) t.board[i] = BOARD[i];
        Encolar_Tarea(t);
    } else {
        if (y < BOUND1) {
            bitmap |= 2;
            bitmap ^= 2;
        }
        while (bitmap) {
            bitmap ^= BOARD[y] = bit = -bitmap & bitmap;
            Backtrack1_Generador(y+1, (left | bit)<<1, down | bit, (right | bit)>>1);
        }
    }
}

/**********************************************/
/* FUNCION PRINCIPAL N-QUEENS                 */
/**********************************************/
void NQueens(par_t pars, long int *TOTAL_LOCAL) {
    int bit;

    SIZE=pars.N;
    idProc = pars.id;
    nProcs = pars.nProcs;

    //Variables globales
    G_COUNT8 = G_COUNT4 = G_COUNT2 = 0;
    SIZEE  = SIZE - 1;
    TOPBIT = 1 << SIZEE;
    MASK   = (1 << SIZE) - 1;
    SIDEMASK = TOPBIT | 1;
    cant_tareas_total = 0;
    cant_tareas_local = 0;
    tarea_act = 0;

    //Generación de tareas
    BOARD[0] = 1;
    for (BOUND1=2; BOUND1<SIZEE; BOUND1++) {
        BOARD[1] = bit = 1 << BOUND1;
        Backtrack1_Generador(2, (2 | bit)<<1, 1 | bit, bit>>1);
    }

    LASTMASK = TOPBIT | 1;
    ENDBIT = TOPBIT >> 1;
    for (BOUND1=1,BOUND2=SIZE-2; BOUND1<BOUND2; BOUND1++,BOUND2--) {
        BOARD[0] = bit = 1 << BOUND1;
        Backtrack2_Generador(1, bit<<1, bit, bit>>1);
        LASTMASK |= LASTMASK>>1 | LASTMASK<<1;
        ENDBIT >>= 1;
    }

    //Creación de hilos
    pthread_t hilos[pars.num_hilos];
    for (int i=0;i<pars.num_hilos;i++) {
        pthread_create(&hilos[i],NULL,&funcion,NULL);
    }

    //Se espera a que todos los hilos terminen
    for (int i=0;i<pars.num_hilos;i++) {
        pthread_join(hilos[i],NULL);
    }

    //Calcula el resultado final para este nodo y se exporta hacia la función MPI
    *TOTAL_LOCAL = G_COUNT8 * 8 + G_COUNT4 * 4 + G_COUNT2 * 2;
}
