
//klucze do pamieci wspoldzielonych
#define SHM_FOOD        1234
#define SHM_EGGS        1235
#define SHM_POP         1236
#define SHM_GRANARY     1237
#define SHM_QUEEN_ALIVE 1238
//pojemnosc bufora
#define MSG_BUF_SIZE    256
//zmienne statyczne
#define MAX_POPULATION  2000
#define STARTING_VOLUME 300
#define STARTING_ANTS   500

extern int num_of_tunnels;
extern int *food;
extern int *eggs;
extern int *population;
extern int *granary_volume;
extern int *is_queen_alive;

//semafory
extern int sem_food;
extern int sem_eggs;
extern int sem_population;
extern int sem_gran_vol;

void init_share_mem(int **variable, bool is_init, int key);
void remove_share_mem(int key);

void V(int semid);
void P(int semid);

void init_semaphores();

void P_food();
void V_food();

void P_eggs();
void V_eggs();

void P_population();
void V_population();

void P_sem_gran_vol();
void V_sem_gran_vol();