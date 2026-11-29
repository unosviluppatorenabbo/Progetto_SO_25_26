# Progetto di Sistemi Operativi: simulazione di una mensa

## Relazione

Il progetto realizza in C una simulazione concorrente del funzionamento di una mensa. Il programma modella gli utenti, il personale, le stazioni di distribuzione, la cassa e i posti a tavola; la configurazione consente di variare durata e carico della simulazione senza modificare il codice.

## Organizzazione e processi

Il processo `responsabile_mensa` legge i parametri da un file di configurazione e il menu da `menu.txt`, inizializza le risorse IPC, avvia gli altri processi e coordina le giornate simulate. Per ogni giornata distribuisce gli operatori tra le stazioni, assicurandone almeno uno per stazione, e crea gli utenti in gruppi di dimensione casuale. I programmi distinti sono avviati tramite `fork` ed `execve`.

Gli operatori gestiscono le stazioni dei primi, dei secondi con contorno e del caffè/dolce. La cassa è gestita da un processo dedicato. Gli utenti scelgono le pietanze, chiedono i servizi alle stazioni, pagano dopo aver raccolto ciò che desiderano e occupano posti a tavola per un tempo proporzionale ai piatti ricevuti. Il gruppo paga e consuma insieme.

## Concorrenza e comunicazione

La sincronizzazione usa memoria condivisa e semafori System V; le richieste e le risposte tra utenti e operatori passano attraverso una coda di messaggi System V. La memoria condivisa contiene lo stato della simulazione, le code, le porzioni disponibili e i contatori statistici. I semafori proteggono l’accesso ai dati condivisi e rappresentano la capacità delle postazioni, della cassa e dei tavoli. L’avvio coordinato dei processi evita che gli utenti inizino prima che il personale sia pronto.

Le durate dei servizi sono estratte casualmente attorno ai valori medi configurati: ±50% per primi e secondi, ±80% per caffè e ±20% per la cassa. Gli operatori possono effettuare pause casuali. Le scorte di primi e secondi vengono rifornite a intervalli casuali attorno al tempo medio configurato e rispettando la capienza massima.

## Funzionalità aggiuntive

Il progetto include utenti con ticket e sconto configurabile, gruppi fino a `MAX_USERS_PER_GROUP`, e la gestione di un blocco temporaneo dei pagamenti tramite il processo `communication_disorder`. Il programma `add_users` consente di avviare utenti aggiuntivi durante la simulazione, tenendone traccia per la terminazione. Questi ultimi due eseguibili usano le risorse IPC della simulazione e sono compilati dal Makefile.

## Statistiche e terminazione

Il responsabile raccoglie il numero di utenti serviti e non serviti, i piatti distribuiti, gli avanzi, i tempi medi di attesa alle stazioni, le pause e gli incassi. Le statistiche vengono mostrate a terminale e registrate in `output.csv`, con righe per giornata e riepilogo finale. La simulazione termina al completamento delle giornate configurate, quando il carico delle code supera la soglia prevista, oppure in seguito a un segnale di interruzione. Durante la chiusura vengono fermati e attesi i processi figli, svuotata la coda di messaggi e rimosse le risorse IPC create.

## File del progetto

- `src/`: sorgenti dei processi e funzioni di supporto.
- `common.h`: strutture dati condivise, costanti e dichiarazioni comuni.
- `config.txt`: configurazione predefinita; `config timeout.conf` e `config overload.conf` sono profili alternativi.
- `menu.txt`: pietanze, contorni, tipi di caffè e dolci.
- `makefile`: regole di compilazione ed esecuzione.

## Compilazione ed esecuzione

Dalla cartella del progetto:

```sh
make
make start
```

Per usare i profili alternativi:

```sh
make timeout
make overload
```

Per compilare senza avviare la simulazione è sufficiente `make`. Le opzioni includono `-Wvla`, `-Wextra`, `-Werror`, `-Wall` e `-D_GNU_SOURCE`. Al termine, `make clean` rimuove gli eseguibili generati e `output.csv`.

## Parametri

I parametri sono impostati come coppie `NOME=valore` nei file di configurazione. Tra questi: numero di giornate, utenti e operatori; capacità di postazioni e tavoli; scorte e rifornimenti; tempi medi di servizio; prezzi; pausa, durata del blocco cassa, sconto ticket e dimensione massima dei gruppi. `N_NANO_SECS` determina la durata reale corrispondente a un minuto simulato.
