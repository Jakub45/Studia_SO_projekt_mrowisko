
#include <iostream>
#include <string>
#include <cstdio>

#include <sys/ipc.h> //do pamieci wspoldzielonej
#include <sys/shm.h> //do pamieci wspoldzielonej
#include <stdlib.h> //do pamieci wspoldzielonej

#include <sys/sem.h> // semafory
#include <cerrno>
#include "shared_memory.hpp"

Tunnel* tunnel1 = nullptr;
Tunnel* tunnel2 = nullptr;
Tunnel* tunnel3 = nullptr;

int num_of_tunnels = 3;
int *food = nullptr;
int *eggs = nullptr;
int *population = nullptr;
int *granary_volume = nullptr;
int *is_queen_alive = nullptr;
int *granary_ants = nullptr;

Tunnel* GetTunnel(int i) {
    if (i == 0) return tunnel1;
    if (i == 1) return tunnel2;
    return tunnel3;
}


int sem_food;
int sem_eggs;
int sem_population;
int sem_gran_vol;

void init_semaphores() {
    sem_food = semget(ipc_key(SEM_FOOD), 1, IPC_CREAT | 0600);
    sem_eggs = semget(ipc_key(SEM_EGGS), 1, IPC_CREAT | 0600);
    sem_population = semget(ipc_key(SEM_POP), 1, IPC_CREAT | 0600);
    sem_gran_vol = semget(ipc_key(SEM_GRAN_VOL), 1, IPC_CREAT | 0600);

    if (sem_food == -1 || sem_eggs == -1 || sem_population == -1 || sem_gran_vol == -1) {
        perror("semget");
        exit(1);
    }

    if (semctl(sem_food, 0, SETVAL, 1) == -1) {

        perror("semctl");

        exit(1);

    }
    if (semctl(sem_eggs, 0, SETVAL, 1) == -1) {
        perror("semctl");
        exit(1);
    }
    if (semctl(sem_population, 0, SETVAL, 1) == -1) {
        perror("semctl");
        exit(1);
    }
    if (semctl(sem_gran_vol, 0, SETVAL, 1) == -1) {
        perror("semctl");
        exit(1);
    }
}

void attach_semaphores() {
    sem_food = semget(ipc_key(SEM_FOOD), 1, 0600);
    sem_eggs = semget(ipc_key(SEM_EGGS), 1, 0600);
    sem_population = semget(ipc_key(SEM_POP), 1, 0600);
    sem_gran_vol = semget(ipc_key(SEM_GRAN_VOL), 1, 0600);

    if (sem_food == -1 || sem_eggs == -1 || sem_population == -1 || sem_gran_vol == -1) {
        perror("semget");
        exit(1);
    }
}

void V(int semid) {
    struct sembuf op;
    op.sem_num = 0;  // numer semafora
    op.sem_op = 1;  
    op.sem_flg = SEM_UNDO;
    while (semop(semid, &op, 1) == -1) {
        if (errno != EINTR) {
            perror("semop");
            exit(1);
        }
    }
}

void P(int semid) {
    struct sembuf op;
    op.sem_num = 0;
    op.sem_op = -1;  
    op.sem_flg = SEM_UNDO;
    while (semop(semid, &op, 1) == -1) {
        if (errno != EINTR) {
            perror("semop");
            exit(1);
        }
    }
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


// Usuwa segment pamieci wspoldzielonej o podanym kluczu (po zakonczeniu symulacji).
void remove_share_mem(int key) {
    int shmid = shmget(ipc_key(key), sizeof(int), 0600);

    if (shmid == -1) {
        perror("shmget");
        return;
    }

    if (shmctl(shmid, IPC_RMID, nullptr) == -1) {
        perror("shmctl");
    }
}
