
#include <iostream>
#include <string>
#include <cstdio>

#include <sys/ipc.h> //do pamieci wspoldzielonej
#include <sys/shm.h> //do pamieci wspoldzielonej
#include <stdlib.h> //do pamieci wspoldzielonej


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


