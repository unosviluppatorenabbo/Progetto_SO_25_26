#include "common.h"

static volatile sig_atomic_t stop_requested;

static void handle_stop_signal(int signal)
{
  (void)signal;
  stop_requested = 1;
}

int main(void)
{
  struct sigaction action = {.sa_handler = handle_stop_signal};
  sigemptyset(&action.sa_mask);
  if (sigaction(SIGTERM, &action, NULL) < 0 ||
      sigaction(SIGINT, &action, NULL) < 0)
  {
    perror("sigaction");
    return 1;
  }

  int sid = semget(ftok(FTOK_PATH, FTOK_SEM), NUM_SEMAFORI, 0666);
  int hid = shmget(ftok(FTOK_PATH, FTOK_SHM), sizeof(Shared), 0666);
  if (sid < 0 || hid < 0)
  {
    fprintf(stderr, "[Disorder] Simulazione non attiva o IPC non trovati.\n");
    return 1;
  }

  Shared *sh = shmat(hid, NULL, 0);
  if (sh == (void *)-1)
  {
    perror("shmat");
    return 1;
  }

  lock_shared(sid);
  if (!sh->active)
  {
    unlock_shared(sid);
    shmdt(sh);
    return 0;
  }
  sh->cassa_blocked = 1;
  int duration_seconds = sh->cfg.stop_duration;
  unlock_shared(sid);

  printf("[Disorder] Blocco pagamenti cassa attivato per %d secondi.\n",
         duration_seconds);

  struct timespec remaining = {.tv_sec = duration_seconds, .tv_nsec = 0};
  while (!stop_requested && remaining.tv_sec >= 0)
  {
    if (!simulation_is_active(sid, sh))
      break;
    if (nanosleep(&remaining, &remaining) == 0)
      break;
    if (errno != EINTR)
    {
      perror("nanosleep");
      break;
    }
  }

  lock_shared(sid);
  sh->cassa_blocked = 0;
  unlock_shared(sid);

  if (!stop_requested)
    printf("[Disorder] Guasto risolto, pagamenti in cassa ripristinati.\n");
  shmdt(sh);
  return 0;
}
