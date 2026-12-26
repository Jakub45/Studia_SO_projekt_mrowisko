#pragma once
#include <sys/shm.h>
#include <sys/ipc.h>
#include <cstdio>
#include <cstdlib>
#include "../config.hpp"
#include "../ipc_names.hpp"


//klucze do pamieci wspoldzielonych
#define SHM_FOOD        1234
#define SHM_EGGS        1235
#define SHM_POP         1236
#define SHM_GRANARY     1237
#define SHM_QUEEN_ALIVE 1238
//pojemnosc bufora
#define MSG_BUF_SIZE    256
//klucze semaforow
#define SEM_FOOD        2234
#define SEM_EGGS        2235
#define SEM_POP         2236
#define SEM_GRAN_VOL    2237

#define SHM_GRANARY_ANTS 1243

#define SHM_TUN1        1239
#define SHM_TUN2        1240
#define SHM_TUN3        1241


struct Tunnel{
    bool tunnel_open = 1;
    bool open_in = 0; //1 = ruch do srodka, 0 ruch na zewnatrz
    bool tunnel_empty = 0; //0 oznacza pusty, 1 oznacza ze sa mrowki wewnatrz
    bool move_stop = 0; //okresla czy zatrzymany jest ruch w tunelu dla wchodzacych mrowek
    int ants_count = 0; //ile mrowek jest teraz w tunelu

};

extern int num_of_tunnels;

extern Tunnel* tunnel1;
extern Tunnel* tunnel2;
extern Tunnel* tunnel3;

extern int *food;
extern int *eggs;
extern int *population;
extern int *granary_volume;
extern int *is_queen_alive;
extern int *granary_ants; //mrowki w spichlerzu

Tunnel* GetTunnel(int i);  // i = 0..2

//semafory
extern int sem_food;
extern int sem_eggs;
extern int sem_population;
extern int sem_gran_vol;

template <typename T>
void init_share_mem(T **variable, bool is_init, int key) {

    int shm_id = shmget(
        ipc_key(key),
        sizeof(T),
        is_init ? IPC_CREAT | 0600 : 0600
    );

    if (shm_id == -1) {
        perror("shmget");
        exit(1);
    }

    *variable = static_cast<T*>(shmat(shm_id, nullptr, 0));

    if (*variable == reinterpret_cast<T*>(-1)) {
        perror("shmat");
        exit(1);
    }

    if (is_init) {
        **variable = T{};
    }
}
void remove_share_mem(int key);

void V(int semid);
void P(int semid);

void init_semaphores();    // tworzy semafory (main)
void attach_semaphores();  // podlacza istniejace (krolowa, tunnel)

void P_food();
void V_food();

void P_eggs();
void V_eggs();

void P_population();
void V_population();

void P_sem_gran_vol();
void V_sem_gran_vol();