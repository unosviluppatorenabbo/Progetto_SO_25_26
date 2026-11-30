# Progetto di Sistemi Operativi: simulazione di una mensa

**Anno Accademico:** 2025/2026  
**Componenti del gruppo:**
- Riccardo Mercando — Matricola: `1123134`
- Paolo Francesco Zonca — Matricola: `1155844`

## Relazione

### Obiettivo

Il progetto realizza in C una simulazione concorrente del servizio di una mensa. L'obiettivo è rappresentare con processi distinti le attività svolte da utenti, operatori e cassa, coordinandole tramite i meccanismi IPC messi a disposizione da System V. La simulazione include risorse limitate (personale, porzioni, posti a sedere e capacità delle postazioni), tempi di servizio variabili, code, rifornimenti e raccolta di statistiche.

La configurazione è separata dal codice: il numero di utenti e operatori, la durata simulata, i tempi medi, la capienza delle risorse e i prezzi possono essere modificati nei file di configurazione. Il menu è invece letto da `menu.txt`.

### Organizzazione del progetto

Il sistema è suddiviso in eseguibili, ognuno con un compito preciso:

| Programma | Responsabilità |
| --- | --- |
| `responsabile_mensa` | Legge configurazione e menu, crea le risorse IPC, avvia e coordina i processi, gestisce le giornate e produce le statistiche. |
| `operatore` | Serve le richieste relative a primi, secondi e contorni, oppure caffè e dolci. Ogni processo è associato a una stazione. |
| `operatore_cassa` | Riceve le richieste di pagamento, calcola l'importo e registra l'incasso. |
| `utente` | Rappresenta un singolo cliente oppure un gruppo che attraversa le stazioni, paga e occupa i posti a tavola. |
| `add_users` | Avvia utenti aggiuntivi mentre la simulazione è in corso. |
| `communication_disorder` | Simula un blocco temporaneo dei pagamenti alla cassa. |

Le strutture e le costanti condivise tra i programmi sono dichiarate in `common.h`; `helpers.c` raccoglie le funzioni comuni per semafori, accesso alla memoria condivisa e misurazione del tempo. I programmi vengono avviati con la coppia di chiamate `fork` ed `execve`: il responsabile crea un processo figlio e lo sostituisce con l'eseguibile specifico del ruolo.

### Avvio e ciclo della simulazione

All'avvio, il responsabile apre `output.csv`, carica i parametri e il menu e inizializza memoria condivisa, semafori e coda di messaggi. Avvia quindi gli operatori e li distribuisce tra le quattro postazioni: primi, secondi con contorno, caffè/dolci e cassa. La distribuzione garantisce la presenza di almeno un operatore per stazione; gli altri vengono assegnati in base alla configurazione.

Per ogni giornata, il responsabile prepara le scorte iniziali e genera i clienti in gruppi di dimensione casuale compresa fra uno e `MAX_USERS_PER_GROUP`. L'insieme dei processi attende un segnale di avvio comune, così gli utenti non iniziano a fare richieste prima che il personale sia pronto. La durata simulata della giornata è determinata da `DAY_MINUTES`; `N_NANO_SECS` stabilisce quanti nanosecondi reali corrispondono a un minuto simulato.

Durante la giornata, il responsabile controlla periodicamente le code e aggiorna le scorte. I rifornimenti di primi e secondi avvengono a intervalli casuali attorno al valore medio configurato; la quantità aggiunta non può superare la capienza massima della relativa scorta. Alla fine della giornata vengono raccolti i dati e azzerati i contatori giornalieri, mentre i totali della simulazione restano disponibili per il riepilogo finale.

### Percorso di un utente

Ogni utente sceglie casualmente le pietanze disponibili e, quando previsto, caffè e dolce. Per ridurre l'attesa iniziale, confronta le lunghezze delle code di primi e secondi e si mette prima nella coda più breve. Le richieste alle postazioni sono inviate tramite la coda di messaggi e l'utente attende una risposta indirizzata al proprio PID.

Per primi e secondi l'operatore verifica che la pietanza richiesta sia ancora disponibile. Se è esaurita, prova a distribuire una pietanza alternativa disponibile; se non ne trova, la richiesta non viene soddisfatta. L'utente prosegue con il servizio di caffè/dolce solo se la simulazione è attiva. Se non riesce a ottenere né il primo né il secondo, viene conteggiato come non servito e termina il proprio percorso.

Dopo aver raccolto le pietanze, l'utente invia alla cassa un riepilogo di ciò che ha ricevuto. Il pagamento è calcolato in base ai piatti e alle bevande ottenuti e, per i gruppi, al numero di persone. Una parte degli utenti riceve un ticket, che applica lo sconto configurato e viene servito con priorità rispetto alle altre richieste di pagamento. Dopo la conferma del pagamento, il gruppo acquisisce un posto per ogni persona: i posti restano occupati per un tempo proporzionale al numero di elementi del pasto. Al termine vengono liberati per i clienti successivi.

Nel codice, la probabilità di ricevere un ticket è dell'80%. Un gruppo è rappresentato da un solo processo e invia una richiesta di pagamento: il campo `group_size` moltiplica l'importo individuale e il numero di utenti conteggiati come serviti. Il processo acquisisce un posto per ogni componente del gruppo e li mantiene fino alla fine del pasto. La durata a tavola è un secondo simulato per ogni voce ottenuta dal processo.

La cassa estrae prima i messaggi di tipo `CASSA_TICKET` e poi quelli normali di tipo `CASSA`. L'importo è calcolato dai prezzi configurati per primo, secondo e caffè, moltiplicati per la dimensione del gruppo; lo sconto è applicato all'importo del gruppo. Il menu contiene anche dolci, ma non esiste un parametro di prezzo separato: nel codice corrente non viene addebitato un costo specifico per il dolce.

La sequenza semplificata di una richiesta è la seguente:

```mermaid
sequenceDiagram
    participant R as Responsabile
    participant U as Utente o gruppo
    participant O as Operatore
    participant C as Cassa
    R->>U: Rilascio del gate di avvio
    U->>O: Richiesta di pietanza o bevanda
    O-->>U: Esito del servizio
    U->>C: Riepilogo del pasto e pagamento
    C-->>U: Conferma del pagamento
    U->>U: Acquisizione dei posti e permanenza a tavola
```

### Processi concorrenti e comunicazione IPC

I processi devono condividere lo stato della mensa senza corrompere i dati e senza superare la capacità delle risorse. Il progetto usa tre meccanismi IPC System V:

- **Memoria condivisa**: contiene la configurazione caricata, le scorte, le code, il personale presente nelle postazioni, gli incassi e i contatori statistici. È accessibile dai processi che partecipano alla simulazione.
- **Semafori**: proteggono gli aggiornamenti dei dati condivisi con un mutex e limitano l'accesso alle postazioni, ai posti a tavola e alla cassa. Un semaforo di avvio coordina la partenza dei processi; un semaforo dedicato consente alla cassa di attendere i pagamenti disponibili.
- **Coda di messaggi**: trasporta le richieste degli utenti agli operatori e le relative risposte. I messaggi includono il PID dell'utente, così la risposta può essere ricevuta dal processo corretto. Ogni richiesta registra anche il tempo di accodamento, necessario per calcolare l'attesa in coda.

La capacità massima dei punti di servizio è rappresentata dai semafori delle stazioni. In questo modo il numero di operatori contemporaneamente attivi in una stazione non supera i posti configurati. Analogamente, il semaforo dei tavoli impedisce di assegnare più posti dei disponibili. Il mutex è usato quando si leggono o modificano valori condivisi che devono restare coerenti, come le code e i contatori.

#### Semafori e strutture condivise

Il vettore dei semafori è definito in `common.h`. `SEM_START` segnala al responsabile che un processo figlio è pronto; `SEM_MUTEX` protegge l'accesso alla struttura condivisa; `SEM_TABLES` conta i posti a sedere liberi; `SEM_GATE` mantiene i processi regolari in attesa fino all'apertura; i quattro semafori `SEM_STATION_*` limitano il numero di operatori attivi nelle rispettive postazioni; `SEM_CASHIER_QUEUE` notifica al cassiere l'arrivo di un pagamento.

La struttura `Config` contiene i parametri e le voci del menu. `Shared` contiene una copia della configurazione e lo stato modificato durante la simulazione: flag di attività, porzioni, conteggi delle persone in coda, operatori assegnati, incassi, statistiche giornaliere e complessive e PID degli utenti dinamici. La struttura `Message` rappresenta una richiesta; `Reply` rappresenta la risposta. Entrambe contengono il tipo del messaggio, mentre richieste e risposte riportano il PID del cliente per consentire la selezione corretta dalla coda System V.

#### Sequenza di apertura della giornata

Per garantire un avvio ordinato, il responsabile imposta la mensa come attiva e inizializza code e scorte; distribuisce poi gli operatori fra le quattro postazioni e crea i processi degli utenti. Ogni figlio segnala la propria disponibilità incrementando `SEM_START`, quindi attende su `SEM_GATE`. Il responsabile attende tante notifiche quanti sono i figli avviati e solo dopo libera il gate. In questo modo il timer della giornata parte quando personale e utenti sono pronti.

La distribuzione del personale garantisce un operatore per stazione. Ogni operatore aggiuntivo viene assegnato alla stazione che ha il rapporto più alto tra tempo medio di servizio e numero di operatori già assegnati. È un criterio euristico per dare più risorse ai servizi potenzialmente più lenti; i semafori di capacità applicano comunque il limite di operatori previsto per ciascuna stazione.

#### Scambio di una richiesta

Prima di spedire una richiesta, l'utente incrementa il contatore della coda corrispondente sotto mutex del numero di persone nel gruppo e registra un istante monotono. L'operatore seleziona dalla coda il tipo di messaggio associato alla sua stazione, sottrae dal contatore la dimensione del gruppo, simula il servizio e modifica scorte o statistiche in una sezione critica. Al termine invia una risposta indirizzata al PID del cliente. L'utente riceve solo la risposta con il proprio PID come tipo, senza interferire con gli altri clienti. Se l'invio del messaggio fallisce, il contatore viene ripristinato.

L'istante monotono viene usato per misurare intervalli, evitando che eventuali modifiche dell'orologio di sistema alterino i calcoli. La differenza tra l'istante d'inserimento e quello di prelievo è la misura dell'attesa in coda; il tempo impiegato per il servizio non è incluso. Questa durata è poi convertita in minuti simulati usando `N_NANO_SECS`.

### Tempi di servizio, pause e guasti simulati

I tempi di servizio non sono costanti: vengono estratti casualmente in un intervallo attorno alla media definita in configurazione. L'intervallo è pari a ±50% per primi e secondi, ±80% per caffè/dolci e ±20% per la cassa. Anche gli intervalli di rifornimento variano casualmente attorno alla media prevista. La durata reale di queste attese viene ridimensionata in base al rapporto tra tempo simulato e tempo reale.

Gli operatori possono effettuare un numero limitato di pause casuali. Una pausa è concessa solo se nella stessa stazione rimane almeno un altro operatore attivo; l'operatore in pausa libera temporaneamente la propria capacità e la riprende al rientro.

La pausa può essere scelta dopo un servizio con probabilità dell'8%, fino al limite individuale configurato. Il conteggio degli operatori attivi usato nelle statistiche è il numero di processi operatori che hanno iniziato a lavorare durante la giornata, non il numero presente in un singolo istante.

Il programma `communication_disorder` rappresenta un guasto che blocca temporaneamente i pagamenti. Durante il blocco, gli utenti possono continuare il proprio percorso fino alla cassa, ma il cassiere attende che il servizio venga ripristinato. La durata del blocco è specificata da `STOP_DURATION`.

### Utenti aggiunti durante l'esecuzione

`add_users` accetta il numero di nuovi utenti da avviare e crea un processo per ciascuno. Questi utenti vengono marcati come dinamici e non attendono il gate iniziale, perché la mensa è già operativa. I loro PID vengono registrati nella memoria condivisa per permettere al responsabile di includerli nella terminazione e di fermarli correttamente. Il numero massimo di processi dinamici tracciabili è definito da `MAX_DYNAMIC_USERS`.

### Statistiche prodotte

La simulazione conta gli utenti serviti e non serviti, i piatti distribuiti per categoria, gli avanzi, i tempi di attesa medi alle stazioni, le pause effettuate e gli incassi. Le attese sono misurate dal momento in cui una richiesta entra nella coda a quello in cui un operatore la preleva; quindi descrivono l'attesa in coda e non includono il tempo di servizio.

Le statistiche vengono stampate nel terminale al termine delle giornate e alla fine dell'esecuzione. `output.csv` contiene i record giornalieri, i totali e le medie, con il motivo di terminazione riportato nei record finali. Il file viene creato da zero a ogni avvio della simulazione.

Il CSV ha l'intestazione `record_type,day,termination_cause,metric,value`: ogni metrica occupa una riga. `DAY` indica le misure della giornata, `DAY_END` separa i gruppi giornalieri e `TOTAL` raccoglie i valori complessivi e le medie. Le attese sono espresse in minuti simulati; quando non esistono richieste per una stazione, la media risulta zero. Gli avanzi sono le porzioni rimaste nelle scorte di primi e secondi al termine della giornata; non esiste una scorta di caffè o dolci.

### Terminazione e pulizia

La simulazione termina dopo il numero di giornate configurato, quando il totale delle code supera `OVERLOAD_THRESHOLD`, oppure quando viene ricevuto `SIGINT` o `SIGTERM`. Durante la chiusura il responsabile segnala ai processi che il servizio non è più attivo, sblocca le attese sui semafori, invia la terminazione ai processi figli e ne attende la conclusione. Svuota poi gli eventuali messaggi residui e rimuove la memoria condivisa, i semafori e la coda creati per l'esecuzione.

Il controllo di sovraccarico avviene alla fine della giornata e confronta la somma delle quattro code con la soglia: ogni coda conta le persone in attesa, quindi un gruppo contribuisce con la propria dimensione; l'arresto scatta quando la somma è strettamente maggiore di `OVERLOAD_THRESHOLD`. In caso di segnale, la giornata interrotta viene inclusa nel riepilogo. Prima della pulizia il responsabile azzera il flag `active`; così i figli possono riconoscere la richiesta di chiusura. Gli incrementi temporanei dei semafori aiutano a liberare eventuali processi bloccati su risorse, dopo di che i figli vengono terminati e attesi.

### Struttura dei file

```text
Progetto_SO_25_26/
├── common.h
├── config.txt
├── config overload.conf
├── config timeout.conf
├── makefile
├── menu.txt
├── README.md
└── src/
    ├── add_users.c
    ├── communication_disorder.c
    ├── helpers.c
    ├── operatore.c
    ├── operatore_cassa.c
    ├── responsabile_mensa.c
    └── utente.c
```

`bin/` viene creato dal Makefile per contenere gli eseguibili compilati; `output.csv` viene generato durante l'esecuzione.

### Compilazione ed esecuzione

È necessario un compilatore C compatibile con C11 e un sistema che supporti le primitive IPC System V. Dalla cartella del progetto:

```sh
make
make start
```

`make` compila gli eseguibili senza avviare la simulazione. Il Makefile abilita `-Wall`, `-Wextra`, `-Werror` e `-Wvla`; eventuali warning vengono quindi trattati come errori.

Sono disponibili anche due profili alternativi, se i rispettivi file sono presenti nella cartella:

```sh
make timeout
make overload
```

Per rimuovere gli eseguibili e il CSV generato:

```sh
make clean
```

### Esecuzione dei moduli esterni a runtime

Mentre la simulazione è in corso, è possibile invocare da un secondo terminale i due eseguibili indipendenti per simulare eventi dinamici:

```sh
./bin/communication_disorder
./bin/add_users 5
```

Il primo comando attiva immediatamente il blocco temporaneo dei pagamenti alla cassa per `STOP_DURATION` minuti simulati; il secondo avvia `5` nuovi processi utente (fino al limite tracciabile `MAX_DYNAMIC_USERS`) che entrano direttamente nel flusso della giornata corrente.

### Configurazione

I parametri si scrivono come coppie `NOME=valore` in `config.txt` o in un profilo alternativo. Le unità di servizio e di prezzo sono indicate nel commento iniziale del file. I principali parametri sono:

| Parametro | Significato |
| --- | --- |
| `SIM_DURATION` | Numero massimo di giornate simulate. |
| `NOF_USERS`, `NOF_WORKERS` | Numero di utenti e operatori previsti. |
| `NOF_WK_SEATS_*`, `NOF_TABLE_SEATS` | Capacità delle postazioni e numero di posti a tavola. |
| `MAX_PORZIONI_*`, `AVG_REFILL_*`, `AVG_REFILL_TIME` | Capienza delle scorte, quantità aggiunta e intervallo medio di rifornimento. |
| `AVG_SRVC_*` | Tempi medi di servizio per le varie stazioni. |
| `NOF_PAUSE` | Limite di pause per gli operatori. |
| `OVERLOAD_THRESHOLD` | Soglia di carico delle code che può terminare la simulazione. |
| `DAY_MINUTES`, `N_NANO_SECS` | Durata logica della giornata e scala temporale reale della simulazione. |
| `PRICE_*` | Prezzi delle categorie conteggiate alla cassa. |
| `STOP_DURATION` | Durata del blocco temporaneo dei pagamenti. |
| `TICKET_DISCOUNT` | Percentuale di sconto applicata ai pagamenti con ticket. |
| `MAX_USERS_PER_GROUP` | Dimensione massima dei gruppi creati all'inizio di ogni giornata. |

Le pietanze e le opzioni di menu sono definite in `menu.txt`. Prima dell'esecuzione è opportuno mantenere coerenti il numero di elementi indicato nel menu e la configurazione associata.

#### Controlli e formato del menu

Il responsabile verifica che durata e numero di utenti siano positivi, che siano configurati almeno quattro operatori, che il numero complessivo di utenti e operatori rientri nel limite massimo previsto (`512` processi figli) e che durata logica, scala temporale, capacità delle stazioni e posti a tavola siano maggiori di zero. Il caricamento del menu richiede almeno due primi, due secondi, quattro bevande e un dolce. Se i controlli falliscono, il programma mostra un errore e non avvia i processi.

Ogni riga utile in `menu.txt` inizia con un codice: `0` per un primo, `1` per un secondo e contorno, `2` per una bevanda e `3` per un dolce. Per un secondo, pietanza e contorno sono separati da `|`. I nomi sono copiati in array di dimensione fissa: il numero di voci e la lunghezza dei nomi sono quindi limitati dalle costanti e dalle dimensioni definite in `common.h`.

`AVG_SRVC_PRIMI`, `AVG_SRVC_MAIN_COURSE`, `AVG_SRVC_COFFEE` e `AVG_SRVC_CASSA` esprimono i tempi medi in secondi; i prezzi sono numeri senza una valuta imposta dal programma. `AVG_REFILL_PRIMI` e `AVG_REFILL_SECONDI` indicano la quantità aggiunta per piatto a ogni rifornimento, mentre `AVG_REFILL_TIME` indica l'intervallo medio tra due rifornimenti. All'inizio di ogni giornata il livello di ciascuna voce di primo e secondo è impostato alla quantità di rifornimento configurata; nei rifornimenti successivi il livello viene incrementato, senza superare `MAX_PORZIONI_*`.

### Ipotesi e limiti del modello

La simulazione è un modello didattico: le scelte del menu, i ticket e i tempi sono casuali, mentre la scala temporale comprime il tempo reale. Ogni secondo e il relativo contorno sono trattati come un'unica scelta e un'unica porzione; non ci sono scorte indipendenti per i contorni. Il pagamento prevede prezzi per primo, secondo e caffè, ma non un prezzo autonomo per il dolce. Il numero massimo di processi tracciati e le dimensioni delle strutture sono limitati da costanti del programma.

### Verifica e test effettuati

Il sistema è stato validato verificando:
- **Compilazione rigorosa**: assenza totale di warning con i flag `-Wall -Wextra -Werror -Wvla`.
- **Pulizia delle risorse IPC**: controllo tramite il comando di sistema `ipcs` al termine di esecuzioni normali (`timeout`), per sovraccarico (`overload`) e in seguito a interruzione manuale (`SIGINT`), confermando la rimozione completa di memoria condivisa, semafori e code di messaggi.
- **Scenari dinamici**: invocazione concorrente di `communication_disorder` e `add_users` durante giornate attive, verificando la corretta ripresa dei pagamenti e l'inclusione dei nuovi utenti nelle statistiche e nel file `output.csv`.
