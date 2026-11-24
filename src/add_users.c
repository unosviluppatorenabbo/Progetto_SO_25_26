#include "common.h"

int main(int argc, char **argv) {
  if (argc != 2) {
    fprintf(stderr, "Uso: %s <N_NEW_USERS>\n", argv[0]);
    return 1;
  }
  int n_new = atoi(argv[1]);
  if (n_new <= 0 || n_new > MAX_DYNAMIC_USERS) return 1;

  int sid = semget(ftok(FTOK_PATH, FTOK_SEM), NUM_SEMAFORI, 0666);
  int hid = shmget(ftok(FTOK_PATH, FTOK_SHM), sizeof(Shared), 0666);
  if (sid < 0 || hid < 0) return 1;

  Shared *sh = shmat(hid, NULL, 0);
  if (sh == (void *)-1) return 1;

  lock_shared(sid);
  if (!sh->active) {
    unlock_shared(sid);
    shmdt(sh);
    return 0;
  }
  int free_slots = 0;
  for (int i = 0; i < MAX_DYNAMIC_USERS; i++)
    if (sh->dynamic_user_pids[i] == 0)
      free_slots++;
  if (free_slots < n_new) {
    unlock_shared(sid);
    shmdt(sh);
    fprintf(stderr, "Not enough slots to track dynamic users.\n");
    return 1;
  }
  sh->dynamic_users_added += n_new;
  unlock_shared(sid);

  printf("[AddUsers] Generazione di %d nuovi utenti...\n", n_new);
  for (int i = 0; i < n_new; i++) {
    pid_t p = fork();
    if (p == 0) {
      // Passa "1" come argomento per indicare all'utente che è dinamico (salta SEM_GATE)
      char *args[] = {"./bin/utente", "1", "1", NULL};
      extern char **environ;
      execve("./bin/utente", args, environ);
      perror("execve utente");
      _exit(127);
    }
    if (p < 0) {
      perror("fork");
      break;
    }
    lock_shared(sid);
    if (sh->active) {
      for (int slot = 0; slot < MAX_DYNAMIC_USERS; slot++)
        if (sh->dynamic_user_pids[slot] == 0) {
          sh->dynamic_user_pids[slot] = p;
          p = 0;
          break;
        }
    }
    int active = sh->active;
    unlock_shared(sid);
    if (p > 0) {
      kill(p, SIGTERM);
      if (!active)
        break;
    }
  }

  shmdt(sh);
  return 0;
}
