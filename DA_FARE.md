# Da fare su StringMosaic

Aggiornato al 2026-12-22 · versione 0.18.0 · ramo `language-review` (questo file esiste solo qui).

- § 1: la nuova revisione, che cosa devi decidere tu.
- § 2: il lavoro già deciso che resta da fare.
- § 3: che cosa è stato fatto.
- § 4: che cosa abbiamo deciso di non fare, e perché.

I numeri sono misurati su questa macchina (4 core) o contati sul codice con `tools/count_statements.py`. Dove un numero è una stima, c'è scritto.
Per decidere basta rispondere con i codici.

---

## 1. Da decidere

Ogni voce l'ho provata davvero, in una copia a parte: i risparmi sono contati sul codice modificato, non stimati. Nel ramo non c'è ancora niente di tutto questo.
Si parte da **13 055 istruzioni e 11 964 righe**.

| voce | in breve | istruzioni | raccomando |
|---|---|---|---|
| **TG1** | via `sep … at` dai `cross` e dai `permute` | −122 | sì |
| **TG2** | via `sep … at` anche dai pick, con i «segmenti» | altre −113 | no |
| **TG3** | via le etichette di `case` (`then rosso`) | −55 | sì |
| **TG4** | via la stampa interna usata solo dalle prove | −845 | sì |
| **RG1** | una parola del linguaggio è sempre quella parola | −18 | sì |
| **RG2** | in un pick, `in {…}` accetta anche elementi che il pool non ha | +2 (con VL3) | sì |
| **RG3** | `interleave`, `pad` e `units` prendono un insieme, come `insert` | non misurate | sì |
| **DF1** | un'unione con un file rifiuta un insieme usato anche altrove | +2 | sì |
| **DF2** | due avvisi sbagliati | poche (stima) | sì |
| **CO1** | gli elementi degli insiemi in blocchi grandi | −82 | sì |
| **CO2** | tutta la memoria in una lista sola | altre −228 | sì |
| **VL1** | condizioni controllate presto anche quando ci sono funzioni | 0 | sì |
| **VL2** | `matches` con una tabella già pronta | +37 | sì |
| **VL3** | un indice per gli oggetti del pool | con RG2 | sì |
| **VL4** | la scheda grafica scorre da sola l'insieme più grande | +33 | sì, con il programma |

**In tutto** le voci raccomandate portano il codice a circa **11 830 istruzioni, il 9% in meno**. Ho unito in una copia sola TG1–TG4, RG1, RG2, CO1, CO2 e VL1–VL3:
11 667 istruzioni e 10 952 righe. Le 11 830 si ottengono rimettendo TG2 e aggiungendo DF1, VL4 e la firma che ignora gli spazi (somma, non una misura). In quella copia falliscono solo le
prove di ciò che è stato tolto o cambiato apposta; su 1000 file di insiemi casuali dà le stesse candidate di oggi, tranne 11 che oggi sono errori (RG2). La ricerca non rallenta.

### Che cosa eliminerei del tutto

**TG1, TG3 e TG4.** Le altre cose che si potrebbero togliere costano poco o servono:

- **Le funzioni piccole** (`trim`, `pad`, `double`, `mirror`, `interleave`…) costano circa 10 istruzioni l'una: toglierle non semplifica niente.
- **`classes(…)`** vale 53 istruzioni e **`units("-")`** 61. Avevi deciso di tenerle (SL17), e la misura non dà un motivo per cambiare idea.

Nei tuoi file di insiemi che posso vedere (`config_sets.txt` e le sue versioni) ci sono solo liste, `cross`, `?`, `floating`, `sep` e `[@renders]`: nessuna di queste voci li tocca.
I file che hai solo sul tuo computer non li vedo.

### Togliere

**TG1 · `sep … at` nei `cross` e nei `permute`**
- **Che cos'è:** un separatore diverso in un punto preciso. `cross(a, b, c) sep {-} sep {/} at pos = 1` dà `x/y-z`.
- **Come si scrive senza:** un `cross` dentro l'altro, `cross(a, {/}, cross(b, c) sep {-})`, che dà lo stesso `x/y-z`.
- **Che cosa si guadagna:** 122 istruzioni; spariscono i «punti di unione», le righe `sep` alternative e la loro interazione con le condizioni. In più la scritta con i due
  `cross` può andare sulla scheda grafica, che oggi rifiuta `sep … at`.
- **Che cosa si perde:** con `permute` e `floating` il pezzo in quel posto cambia, quindi serve un'unione di più `cross`, uno per ogni pezzo che può stare lì.
- **Raccomando: sì.**

**TG2 · `sep … at` e i segmenti nei pick**
- **Che cos'è:** `pick 10 from carte sep {" / "} at pos in {3, 7}` divide dieci carte in gruppi da 3, 4 e 3. Le condizioni possono poi guardare un gruppo alla volta
  (`seg`, `spos`, `ascending(idx, segment)`).
- **Che cosa si perde:** qui un altro modo di scriverlo **non c'è**, perché le carte non si devono ripetere fra un gruppo e l'altro.
- **Raccomando: no.** È l'unica voce che toglie una possibilità vera. Se però non cerchi mai pezzi divisi in gruppi, sono 113 istruzioni in meno e un capitolo di guida più corto.

**TG3 · Le etichette di `case`**
- **Che cos'è:** in un `case` si può dare un nome inventato al risultato: `count(case seme when {c, q} then rosso else nero end = rosso) = 1`.
- **Il problema:** è l'unico posto in cui una parola senza virgolette non è il nome di qualcosa. Se sbagli a scrivere una colonna, diventa un'etichetta nuova e l'errore, se
  arriva, parla d'altro.
- **Come si scrive senza:** `count(seme in {c, q}) = 1`, più corto. Se i casi sono tanti, con i numeri: `then 1 else 2 end = 1`. Le tre scritture danno le stesse candidate.
- **Raccomando: sì.** 55 istruzioni in meno, e un nome sbagliato è un errore chiaro.

**TG4 · La stampa interna per le prove**
- **Che cos'è:** codice che stampa la struttura interna di un file letto (`--parse-dump`, `--parse-ast`, il corpus). Serve solo alle prove del modulo: non è nella libreria che usa il programma.
- **Due parti:** la stampa da sola vale 670 istruzioni. Altre 175 si tolgono calcolando la **firma** delle ricerche salvate dalle parole del file, invece che da una sua
  ristampa ordinata.
- **Che cosa si perde:**
  - le prove che guardano la struttura interna (`t_ast`, `t_bind` e quelle legate). Restano tutte quelle che guardano le candidate, i conteggi e gli errori. **Non ho ancora
    verificato** se queste bastano a scoprire gli stessi errori: lo controllerei prima, con le mutazioni di `tests/mut_*.py`, e se ne sfugge qualcuno aggiungerei una prova;
  - una ricerca salvata riparte da capo anche se cambi solo delle parentesi superflue o `A` in `a` in un nome. Spazi, a capo e commenti si possono ignorare con 10–20 istruzioni (stima):
    nella mia copia non c'è ancora.
- **Raccomando: sì,** dopo il controllo con le mutazioni. È di gran lunga la voce che semplifica di più.

### Regole più semplici e più generali

**RG1 · Un insieme che si chiama come una parola del linguaggio**
- **Il problema:** con `[n] {1, 2}`, nella condizione `where n = 2` la `n` è il tuo insieme o il numero dei pezzi? Oggi dipende:
  - in un `cross` vince il tuo insieme (la guida lo dice);
  - in un `pick` vince la parola, e il pool perde **tutte** le colonne: `count([pos] = 1)` dà «'pos' is not a value».
- **La regola proposta:** una parola scritta da sola è sempre quella del linguaggio; il tuo insieme si scrive tra quadre, `[n] = 2`. Vale ovunque, anche nei pick.
- **Attenzione:** `cross(n, a) where n = 2`, con un insieme `n`, cambia risultato: oggi tiene `2x`, dopo darebbe `1x` e `2x`, perché i pezzi sono due. Aggiungerei un avviso quando
  un componente si chiama così. Le parole interessate sono `n`, `pos`, `idx`, `len`, `bytes`, `seg`, `spos`, `sn`, `nseg`.
- **Raccomando: sì.** 18 istruzioni in meno, avviso escluso.

**RG2 · `in {…}` in un pick**
- **Il problema:** con `[p] {a, b, c}`, `pick 2 from p where count(in {a, e, i, o, u}) = 1` è un errore: «"e" is not an item of pool». In un `cross` la stessa domanda si può fare.
- **La proposta:** un elemento che il pool non ha semplicemente non c'è mai. L'esempio dà `ab ac ba ca`.
- **Che cosa si perde:** un errore di battitura in quella lista non è più segnalato.
- **Raccomando: sì.** È la regola degli altri posti.

**RG3 · `interleave`, `pad` e `units` con un insieme**
- **Il problema:** `insert(1, {-, +})` prova tutti e due i segni. `interleave(1, {-, +})` invece mette in mezzo il testo `{-, +}`: da `casa` esce `c{-, +}a{-, +}s{-, +}a`.
  E `interleave(1, len)` infila la parola «len».
- **La proposta:** le tre funzioni prendono un testo, una lista o un insieme, e danno un risultato per ogni elemento: `c-a-s-a` e `c+a+s+a`.
- **Raccomando: sì.** Una regola sola per tutte le funzioni. Non l'ho ancora provata: il costo è da misurare.

### Difetti trovati

Ho confrontato su circa 1250 file casuali lo stesso insieme scritto in modi diversi (con un nome, dentro `distinct`, dentro un `cross`, letto da un file, con più thread), e ho rovinato apposta
16 600 volte gli esempi delle guide cercando blocchi ed errori di memoria: nessuno. È uscito questo.

**DF1 · Un'unione con un file rifiuta un insieme usato anche altrove**

    [f] file(parole.txt)
    [g] {q}
    [u] f union g
    [c] cross(u, g)

dà «'g' is read part after part: '(g)' cannot use it». Se `f` è una lista tra graffe funziona. La correzione: in quel caso l'unione si legge in memoria. **Raccomando: sì.**

**DF2 · Due avvisi sbagliati**
- `sep {} at pos = 1` avvisa «nothing of two pieces or more is tried», ma le candidate ci sono, e sono giuste.
- `cross({x}, {}?)` avvisa che è vuoto l'insieme `c`, mentre è vuoto il pezzo `{}`.

**Raccomando: sì.**

### Il codice

**CO1 · Gli elementi in blocchi grandi**
- Oggi ogni parola di un insieme ha la sua piccola richiesta di memoria. La proposta è metterle una dietro l'altra in blocchi grandi, con una sola tabella dei doppioni.
- 82 istruzioni in meno, e insiemi grandi più veloci da costruire: tabella sotto. **Raccomando: sì.**

**CO2 · Una lista sola per la memoria**
- Oggi, alla fine, 270 istruzioni liberano a mano ogni struttura, e chi aggiunge un campo deve ricordarsi di aggiornarle. La proposta: ogni blocco entra in una lista, e alla fine si
  libera la lista, con una riga.
- Va fatta insieme a CO1: da sola rallentava gli insiemi grandi. **Raccomando: sì.**

### La velocità

Secondi oggi → con la modifica.

| caso | oggi → dopo | voce |
|---|---|---|
| `cross(a, b, d) where a = 1000 uppercase only`, 3 milioni, 1 thread | 0,354 → **0,003 s** | VL1 |
| `matches "…"` su 3 milioni di candidate, 1 thread | 0,534 → **0,070 s** | VL2 |
| un pick da 20 000 parole con `count(in b) = 1` | 0,771 → **0,014 s** | VL3 |
| `range` con 3 milioni di numeri | 0,81 → 0,38 s | CO1 |
| `distinct(cross(…))`, 2 milioni | 0,70–0,82 → 0,54–0,60 s | CO1 |
| un pick di 1,1 milioni di stringhe | 0,59 → 0,42–0,51 s | CO1 |
| una lista di 1 milione di parole | 0,083 → 0,097 s | CO1: un po' più lenta |

**VL1 · Le condizioni presto anche con le funzioni.** `where a = 1000` guarda solo il pezzo `a`: senza funzioni il programma scarta subito ogni altro `a`, con una funzione qualsiasi compone tutto e
scarta alla fine. Basta togliere un controllo, perché le condizioni sui pezzi non dipendono dalle funzioni. Il guadagno dipende da quanto scarta la condizione. **Raccomando: sì, per prima.**

**VL2 · `matches` con una tabella.** Il modello (`"^[a-z]+"`) diventa una tabella pronta, e ogni carattere è una sola lettura. Con caratteri accentati o modelli enormi resta il metodo di oggi.
Verificato su 750 modelli casuali contro quelli di Python. **Raccomando: sì.**

**VL3 · Un indice per il pool.** Oggi un elemento si cerca scorrendo tutto il pool; con l'indice si trova subito. È la stessa modifica di RG2. **Raccomando: sì.**

**VL4 · La scheda grafica.** È il collo di bottiglia più grande che ho trovato.
- **Oggi,** se non ci sono pezzi `floating`, la CPU prepara un ordine di 80 byte **per ogni candidata**. Un thread ne prepara circa 75 milioni al secondo, e a 80 byte l'uno un
  collegamento da 32 GB al secondo ne porta al più 400 milioni (calcolo). Una scheda veloce può restare in attesa.
- **La proposta:** un ordine dice «questi pezzi fissi, e scorri da sola le parole dalla 1 alla 300 di quell'insieme». Con 3 milioni di candidate gli ordini scendono da 3 milioni a 10 mila,
  e la loro preparazione da 0,040 a 0,0004 s. Le candidate sono le stesse, controllate eseguendo sulla CPU il codice della scheda.
- **Quanto si guadagna davvero** qui non lo posso misurare: non c'è una GPU. Dipende dalla scheda e dall'hash.
- Serve una piccola modifica anche nel programma, che prepara gli ordini: ogni ordine ha due numeri in più. **Raccomando: sì, quando si lavora sul programma.**

**Provate e scartate:**
- le funzioni con un solo risultato scritte direttamente nella candidata: da 0,23 a 0,19 s su 3 milioni, per 13 istruzioni. Poco;
- più thread per costruire gli insiemi: la costruzione dura meno di 2 secondi, contro ricerche di ore;
- l'enumerazione normale costa già circa 13 ns per candidata su un thread, contro circa 150 ns di un sha256: lì non c'è più niente da togliere che si veda.

**In che ordine le farei:** prima VL1, DF1 e DF2; poi il linguaggio (TG1, TG3, RG1–RG3 con VL3), VL2, CO1 e CO2; per ultima TG4.

---

## 2. Da fare

1. **Le prove sul tuo computer,** in PowerShell. I file (due coppie di programmi già compilati e tre script) te li ho mandati a parte: vanno tutti in una
   cartella nuova.
   - `python prova_cpu.py`: la velocità sulla CPU, 9 casi, 0.17.1 contro 0.18.0;
   - `python prova_cpu.py FILE.txt …`: i tuoi file di insiemi danno le stesse candidate?
   - `python prova_gpu.py giusto`: la scheda prova le stesse candidate della CPU? (8 forme di insiemi);
   - `python prova_gpu.py veloce`: quanto ci mette la scheda, prima e dopo (3 ricerche);
   - `python tests\run_tests.py --tool …\sm_dopo.exe`, dal ramo clonato: le prove del modulo sul tuo processore.

   `sm_dopo.exe` è di prima di EF8: per i file come ultimo pezzo il guadagno non si vede ancora.

   La scheda si può provare già adesso: il programma 9.5.1 compila con la 0.18.0 senza modifiche. Qui una GPU non c'è, e i programmi per Windows qui si
   possono solo compilare; il modulo da solo lo prova la CI anche su Windows.
2. **Unire il ramo** e mettere il tag `v0.18.0`. I tag li crei tu: da qui il push dei tag è rifiutato.
3. **Il programma che usa il modulo,** quando prenderà la 0.18.0:
   - **i file degli insiemi** si riscrivono con `python3 tools/convert_sets.py --in-place FILE` (l'originale resta in `FILE.old`); quello che non sa
     riscrivere, o che conviene guardare, lo dice;
   - **le ricerche salvate** ripartono da capo: la firma è cambiata (`SG_MODEL` 11);
   - **le prove da aggiornare** sono quelle che aspettano `boundaries = …` (SL29), «text file not found» (BG10c), «min > max» per i numeri calcolati (SL5),
     un insieme spento con un pick (BG5), `about N` e `fewer than N` nel conteggio (BG6), `--count --quiet` (BG10e), e ogni file scritto nella lingua
     vecchia;
   - **chi calcola da sé i passi di `[@renders]`** (per esempio sulla GPU) deve accettare 0 e numeri negativi in `ROTATE`, `LEFT` e `RIGHT`, 0 in `PAD`,
     `REPEAT` e `INTERLEAVE`, e togliere anche le tabulazioni in `TRIM`;
   - **`only_set`** mostra un insieme come se fosse l'ultimo del file;
   - **per i file** conviene chiamare `mosaic_compose_unit` per ogni unità: `mosaic_compose_piece` funziona ancora, ma va una riga alla volta e non prende il
     guadagno di EF8;
   - se le prove del programma usano `--parse-dump`, `--parse-ast` o il corpus, la compilazione per le prove vuole `-DMOSAIC_TESTING` (CD2).
4. **EF6 · Le candidate a blocchi per il programma.** Oggi il programma riceve una chiamata per candidata (8 ns) o righe di testo da rileggere (23 ns).
   Un blocco binario con le lunghezze accanto gli eviterebbe la copia e permetterebbe di calcolare gli hash a gruppi. Dal 30 al 35% in meno dal lato del
   programma (stima). Si fa quando si lavora sul programma: senza, non si può misurare.

---

## 3. Fatto

### Il linguaggio (0.18.0)

La regola è una: **`[nome] SORGENTE passo passo …`**, su quante righe si vuole. Un passo è una funzione o un `where`, e prende quello che lo precede.

| voce | che cosa cambia |
|---|---|
| SL3, SL12 | prima la sorgente con le sue parti (`sep`, `tail`, `directions`), poi i passi nell'ordine in cui agiscono; gli a capo non contano |
| SL11 | le candidate sono gli elementi dell'**ultimo insieme** del file |
| SL4 | un numero solo è esatto: `remove(2)` toglie due caratteri, `remove(0, 2)` da zero a due |
| SL4b, SL4c | `extract` e `drop` prendono **tutti** i pezzi dove la condizione vale; `count(…)` dice quanti, anche con un calcolo; `all` non esiste più (sotto) |
| SL5 | i numeri fuori campo hanno il loro valore naturale, scritti o calcolati; un `min > max` scritto è un errore |
| SL6 | una colonna si confronta come in SQL: con un numero come numero, con un testo in ordine alfabetico |
| SL9 | dopo `in`, `sep`, `tail`, `from` va un insieme solo; uno composto va tra parentesi |
| SL10, SL16 | quattro piccole regole rese uguali; una `"` apre sempre un testo |
| SL15, SL29 | via `mod`, `power`, `sign`, `greatest`, `least` e `boundaries` |
| SL18 | in un pick, una condizione sui pezzi pescati e una sulla stringa si uniscono anche con `or` (dopo una funzione solo con `and`: § 4) |
| SL2, G2 | un `cross` si comporta allo stesso modo ovunque, e tiene le sue colonne anche come pool di un pick |

`extract` e `drop`, con le parole `cane` e `aiuola`:

| scritto | dà | vuol dire |
|---|---|---|
| `extract(in vowels) only` | `ae`, `aiuoa` | tutte le vocali |
| `drop(in vowels) only` | `cn`, `l` | la parola senza le vocali |
| `extract(pos <= 3 and in vowels) only` | `a`, `aiu` | tutte le vocali fra i primi tre caratteri |
| `extract(count(in vowels) = 2) only` | `ae`; `ai`, `au`, `ao`, `aa`, `iu`… | due vocali, in tutti i modi |
| `extract(count(in vowels) = len / 2) only` | `ae`; `aiu`, `aio`, `aia`, `auo`… | tante vocali quanta è metà della parola |

**Le guide** descrivono solo il linguaggio e il programma come sono, con esempi: niente versioni, niente «prima era così». Il capitolo con le differenze è
tolto, e una prova nuova (`t_module_docs`) fallisce se in un documento ne torna traccia. Per riscrivere un file vecchio c'è `tools/convert_sets.py`.

Il **posto nella lista** conta ancora dove l'ordine è la domanda: `ascending`, `descending`, `run`, `groups` e `idx`.

### La velocità

Secondi con la 0.17.1 (**prima**) e con la 0.18.0 (**dopo**), stessi insiemi e stesse candidate: il numero più piccolo è il migliore. «4,5 volte» vuol dire
che la nuova ci mette 4,5 volte **meno**. Sono i 9 casi di `prova_cpu.py`, il migliore di 9 giri; fra una misura e l'altra i rapporti si spostano anche del 20%.

| caso | candidate | 1 thread: prima → dopo | più veloce | 4 thread: prima → dopo | più veloce |
|---|---|---|---|---|---|
| un file di 3000 parole, poi un numero (EF1, EF3, EF4) | 12 milioni | 0,186 → 0,174 s | 1,1 volte | 0,187 → 0,042 s | **4,5 volte** |
| un file di 200 000 parole, poi un numero | 12 milioni | 0,222 → 0,209 s | 1,1 | 0,162 → 0,065 s | **2,5** |
| un numero, poi un file | 12 milioni | 0,319 → 0,302 s | 1,1 | 0,318 → 0,088 s | **3,6** |
| candidate di 50 caratteri (EF3) | 12 milioni | 0,466 → 0,194 s | **2,4** | 0,121 → 0,051 s | **2,4** |
| tre insiemi con separatori e code | 43 milioni | 0,801 → 0,513 s | 1,6 | 0,232 → 0,140 s | 1,7 |
| tre insiemi con condizioni | 1,8 milioni | 0,161 → 0,147 s | 1,1 | 0,049 → 0,044 s | 1,1 |
| un pick con una somma (EF5, EF7) | 226 mila | 0,191 → 0,110 s | 1,7 | 0,184 → 0,099 s | 1,9 |
| un `permute` di 10 pezzi (EF11) | 3,6 milioni | 0,157 → 0,095 s | 1,7 | 0,155 → 0,031 s | **5,1** |
| parole con due vocali tolte (`drop`) | 224 mila | 0,086 → 0,082 s | 1,1 | 0,070 → 0,065 s | 1,1 |

**Perché con 4 thread il guadagno a volte è così grande.** Nelle righe 1, 3 e 8 il «prima» è uguale con 1 e con 4 thread: il lavoro era **un'unità sola**, quindi
un thread lavorava e gli altri aspettavano. Ora si divide fra tutti. Con un file di milioni di righe era già diviso, e il guadagno è piccolo (da 0,077 a 0,070 s).
Misurati a parte, contro la versione prima delle modifiche di velocità: la lettura di 180 000 parole con quattro funzioni scende da 0,345 a 0,203 s, un file dietro un
insieme opzionale con 4 thread da 0,426 a 0,188 s. Nessun caso misurato è più lento oltre l'errore di misura.

**EF8:** un file come ultimo pezzo di un `cross` costava il doppio per candidata, perché si leggeva una riga alla volta e la stringa si riscriveva da capo. Ora se ne tengono 64 alla
volta. Secondi per 27 milioni di candidate, il migliore di 9 giri:

| scritto | 1 thread: prima → dopo | 4 thread: prima → dopo | le stesse parole in memoria (1 e 4 thread) |
|---|---|---|---|
| `cross(a, file)` | 0,691 → **0,397 s** | 0,223 → **0,112 s** | 0,380 e 0,108 s |
| `cross(a, b, file)` | 0,756 → **0,407 s** | 0,214 → **0,116 s** | |
| `cross(file, a)` | 0,369 → 0,375 s | 0,095 → 0,096 s | |

Effetti collaterali: cambia l'**ordine** di `--list` quando c'è un file (le candidate, le unità e i conteggi sono gli stessi), e ogni thread usa circa 4 KB in più. Il codice ha 2 istruzioni in più e 4
righe in meno. Il taglio in unità non cambia, quindi una ricerca riprende dalle unità finite come prima.

**EF11:** in un `permute` tutti i pezzi si spostano, e il lavoro era un'unità sola: un thread, e una ricerca interrotta ripartiva da capo. Ora le unità si
tagliano anche sui pezzi mobili, quindi valgono i thread, la ripresa e più macchine. L'ordine di `--list` è lo stesso, tranne che con più separatori:
si alternano a ogni gruppo di candidate, come già in un `cross`.

### Il codice

- Da 13 642 a 13 055 istruzioni, da 12 446 a 11 964 righe.
- **CD1:** un `cross` in memoria lo compone lo stesso codice delle candidate. **CD2:** gli strumenti delle prove sono fuori dalla libreria. **CD7:** tolti i
  resti mai usati.
- **CD8:** ogni funzione del modulo è eseguita da almeno una prova. Scrivendo queste prove è uscito un difetto vecchio, corretto (sotto).

### I difetti corretti

- **Un secondo argomento in `extract`, `drop` e `units`** (`units("-", "x")`) era ignorato in silenzio; ora è un errore.
- **La stima di `--count` su un `permute` grande** non finiva: 38 secondi con 12 pezzi, senza fine con 15. Il percorso dei pezzi mobili non guardava il segnale
  di stop. Ora 0,07 secondi, con l'errore dichiarato.
- **BG1–BG8, BG9b, BG10a–BG10e:** ognuno ha la sua prova in `tests/`.
- **`sep … at` oltre il 63° punto di unione:** nel `cross` della candidata il separatore spariva in silenzio; ora è l'errore che c'era già negli altri `cross`.
- **Un pool vuoto** ha un messaggio solo, «'…' has no elements», invece di quattro.
- **Un `cross` che non può essere generato al volo** perché un suo `where`, scritto dopo una funzione, nomina i componenti: l'errore ora dice questo, e non
  «it is off or it is a pick».
- **`tests/bench.py`:** con `--data` relativo falliva in silenzio, e misurava anche la lettura in Python.

---

## 4. Deciso di no, o lasciato com'è

CD1 ed EF10 sono conclusioni mie, dalle misure che avevi chiesto: se non ti convincono si riaprono.

- **CD1, il `cross` generato al volo dentro il compositore: no, per ora.** Avevi chiesto «perché no, se toglie 50 righe senza effetti collaterali?».
  Oggi gli effetti ci sono:
  - toglie circa 75 righe e ne aggiunge circa 40 (stima);
  - il compositore va solo in ordine, mentre il `cross` al volo sa dare l'elemento numero *k*. Senza, le stime di `--count` guarderebbero solo l'inizio
    di ogni unità, e sarebbero sbagliate in silenzio;
  - il guadagno di velocità sarebbe al più 1,3 volte (stima dalle istruzioni contate): il 60% del lavoro è fuori da quel pezzo.

  Con EF11 è caduto un quarto motivo: un `permute` nel compositore ora userebbe tutti i thread. Resta decisivo il secondo.
- **EF11, la parte lasciata fuori:** un `cross` con pochissimi elementi fissi e il resto `floating`, come `cross({x}, floating(w))`, resta un'unità sola. Quelle
  candidate le può comporre la scheda grafica, che riceve i pezzi fissi e fa da sé i mobili: tagliarli darebbe unità diverse fra CPU e GPU. Con un solo
  pezzo fisso c'è il rimedio: `permute({x}, w)` dà le stesse candidate con tutti i thread.
- **SL18, `or` dopo una funzione in un pick: resta un errore.** È l'unico caso in cui due condizioni non si possono unire con `or`.
  - Un **pick** pesca dei pezzi e li unisce in una stringa. Con `[p] {ab, c, d}`, `[h] pick 2 from p` dà `abc abd cab cd dab dc`.
  - Le condizioni di un `where` sono di due tipi: sui **pezzi** pescati (`count(in {c}) = 1`: c'è il pezzo `c`) e sulla **stringa** (`like "d%"`:
    comincia per `d`).
  - Dopo una **funzione** la stringa è un'altra: con `reverse only`, `dab` diventa `bad`. Da lì in poi il programma ha in mano il testo `bad`, e non sa più che
    veniva da `d` e `ab`.
  - Con **`and`** non è un problema: la domanda sui pezzi si fa mentre si pesca, quella sul testo dopo la funzione. Ognuna da sola può scartare.
    `reverse only` e poi `where count(in {c}) = 1 and like "d%"` dà `dc`.
  - Con **`or`** nessuna delle due può scartare da sola: un pick senza `c` si potrebbe salvare grazie al testo finale. Bisognerebbe portarsi dietro i pezzi di ogni
    stringa fino alla fine, per tutti i pick.
  - **Come si scrive lo stesso:** due pick e la loro unione:

        [p] {ab, c, d}
        [h1] pick 2 from p
          where count(in {c}) = 1
          reverse only
        [h2] pick 2 from p
          reverse only
          where like "d%"
        [h] h1 union h2

    dà `cd dc cba bac dba`: manca solo `bad`, che non ha `c` e non comincia per `d`. Se la funzione non cambia ciò che la condizione guarda, basta scrivere il `where` prima della funzione.
- **SL19, i doppioni di `text(…)`:** restano come sono, come quelli dei `cross` (SL1).
- **EF9, le funzioni su un file:** il costo è distribuito, e nessun pezzo supera il 10%. Anche togliendo tutta la tabella dei doppioni si guadagna il 3%.
  Un percorso a parte dà 1,4 volte, ma sarebbe una seconda copia delle funzioni.
- **EF10, la compilazione guidata dai dati (PGO):** da 0 a 18%, di solito dal 5 al 10%, misurata sugli stessi file dell'allenamento, cioè nel caso migliore. Vuole
  due compilazioni e un allenamento: non vale la pena. `-O3` e `-march=native` non danno niente di misurabile.
- **EF2, EF5 (il blocco unico), G1, G3, CD3, CD4, CD5, CD6:** poco guadagno per il lavoro o per il rischio.
- **SL1:** i doppioni restano come sono: toglierli sempre rallenta la ricerca.
- **Restano nel linguaggio:** SL8 (nomi senza distinzione fra maiuscole e minuscole), SL13 `tail`, SL14 `directions both`, SL17 le partizioni, SL18 le
  funzioni dei pick, SL20 la union letta a parti, SL21 `matches`, SL22 i numeri calcolati, SL23 la stima dei pick, SL24 `!`, SL25 `[@renders]`, SL26
  `pattern`, SL27 `idx`, SL28 gli insiemi `…Ext`.
