
//klucze do pamieci wspoldzielonych
#define SHM_FOOD  1234
#define SHM_EGGS  1235
#define SHM_POP   1236

#define MSG_BUF_SIZE 256

void init_share_mem(int **variable, bool is_init, int key);
