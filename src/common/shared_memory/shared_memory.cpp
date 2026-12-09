
#include <iostream>
#include <string>
#include <cstdio>

#include <sys/ipc.h> //do pamieci wspoldzielonej
#include <sys/shm.h> //do pamieci wspoldzielonej
#include <stdlib.h> //do pamieci wspoldzielonej

#include <sys/sem.h> // semafory
#include "shared_memory.hpp"

int num_of_tunnels = 3;
int *food = nullptr;
int *eggs = nullptr;
int *population = nullptr;
int *granary_volume = nullptr;
int *is_queen_alive = nullptr;


int sem_food;
int sem_eggs;
int sem_population;
int sem_gran_vol;

void init_semaphores() {
    sem_food = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);
    sem_eggs = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);
    sem_population = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);
    sem_gran_vol = semget(IPC_PRIVATE, 1, IPC_CREAT | 0666);

    if (sem_food == -1 || sem_eggs == -1 || sem_population == -1 || sem_gran_vol == -1) {
        perror("semget");
        exit(1);
    }

    semctl(sem_food, 0, SETVAL, 1);
    semctl(sem_eggs, 0, SETVAL, 1);
    semctl(sem_population, 0, SETVAL, 1);
    semctl(sem_gran_vol, 0, SETVAL, 1);
}

void V(int semid) {
    struct sembuf op;
    op.sem_num = 0;  // numer semafora
    op.sem_op = 1;  
    op.sem_flg = 0;
    semop(semid, &op, 1);
}

void P(int semid) {
    struct sembuf op;
    op.sem_num = 0;
    op.sem_op = -1;  
    op.sem_flg = 0;
    semop(semid, &op, 1);
}

void P_food() {
    P(sem_food);
}

void V_food() {
    V(sem_food);
}

void P_eggs() {
    P(sem_eggs);
}

void V_eggs() {
    V(sem_eggs);
}

void P_population() {
    P(sem_population);
}

void V_population() {
    V(sem_population);
}

void P_sem_gran_vol() {
    P(sem_gran_vol);
}

void V_sem_gran_vol() {
    V(sem_gran_vol);
}

void init_share_mem(int **variable, bool is_init, int key) {
    int shm_id = shmget(
        key,
        sizeof(int),
        is_init ? IPC_CREAT | 0666 : 0666
    );

    if (shm_id == -1) {
        perror("shmget");
        exit(1);
    }

    *variable = (int *)shmat(shm_id, nullptr, 0);

    if (*variable == (void *)-1) {
        perror("shmat");
        exit(1);
    }
}

// Usuwa segment pamieci wspoldzielonej o podanym kluczu (po zakonczeniu symulacji).
void remove_share_mem(int key) {
    int shmid = shmget(key, sizeof(int), 0666);

    if (shmid == -1) {
        perror("shmget");
        return;
    }

    if (shmctl(shmid, IPC_RMID, nullptr) == -1) {
        perror("shmctl");
    }
}
