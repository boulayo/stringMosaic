# Da fare su StringMosaic

Aggiornato al 2026-12-22 · versione 0.18.0 · ramo `language-review` (questo file esiste solo qui).

- § 1: che cosa devi decidere tu.
- § 2: il lavoro già deciso che resta da fare.
- § 3: che cosa è stato fatto in questa revisione.
- § 4: che cosa abbiamo deciso di non fare, e perché.

I numeri sono misurati su questa macchina (4 core) o contati sul codice con `tools/count_statements.py`. Dove un numero è una stima, c'è scritto.
Per decidere basta rispondere con i codici.

---

## 1. Da decidere

**EF8 · Un `cross` con un file come ultimo pezzo**
- **In breve:** conta solo se il file è **l'ultimo** pezzo. In ogni altro posto un file costa quanto le stesse parole in memoria.
- Misurato con 9000 numeri e un file di 3000 parole da 8 lettere, 27 milioni di candidate scritte e buttate via, 1 thread:

  | scritto | il file è | con il file | con le stesse parole in memoria |
  |---|---|---|---|
  | `cross(file, a)` | primo | 13 ns per candidata | 13–14 ns |
  | `cross(a, file, b)` | in mezzo | 14 ns | 13–14 ns |
  | `cross(a, file)` | ultimo | **25 ns** | 13–14 ns |

- **Perché.** Di un file si legge una riga alla volta, e per ogni riga girano tutti gli altri pezzi:
  - file ultimo: `1000cane`, `1001cane`, `1002cane`… Fra una candidata e la successiva cambia l'**inizio**, quindi la stringa si riscrive tutta;
  - file altrove: `cane1000`, `cane1001`, `cane1002`… Cambia solo la **fine**, e il resto è già scritto.
- **La modifica possibile:** tenere 64 righe alla volta e far girare quelle per ultime: `1000cane`, `1000casa`, `1000cubo`… Risparmia circa 11 ns per
  candidata, con circa 20 istruzioni in più (stima). Le candidate sono le stesse, cambia l'ordine di `--list`.
- **Raccomando: no.** Un solo sha256 costa circa 150 ns, quindi in una ricerca con la CPU il guadagno si perde. Servirebbe solo a chi scrive elenchi enormi su
  un file, o se la scheda grafica dovesse restare in attesa delle candidate.

---

## 2. Da fare

1. **Le prove sul tuo computer,** in PowerShell. I file (due coppie di programmi già compilati e tre script) te li ho mandati a parte: vanno tutti in una
   cartella nuova.
   - `python prova_cpu.py`: la velocità sulla CPU, 9 casi, 0.17.1 contro 0.18.0;
   - `python prova_cpu.py FILE.txt …`: i tuoi file di insiemi danno le stesse candidate?
   - `python prova_gpu.py giusto`: la scheda prova le stesse candidate della CPU? (8 forme di insiemi);
   - `python prova_gpu.py veloce`: quanto ci mette la scheda, prima e dopo (3 ricerche);
   - `python tests\run_tests.py --tool …\sm_dopo.exe`, dal ramo clonato: le prove del modulo sul tuo processore.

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

**EF11:** in un `permute` tutti i pezzi si spostano, e il lavoro era un'unità sola: un thread, e una ricerca interrotta ripartiva da capo. Ora le unità si
tagliano anche sui pezzi mobili, quindi valgono i thread, la ripresa e più macchine. L'ordine di `--list` è lo stesso, tranne che con più separatori:
si alternano a ogni gruppo di candidate, come già in un `cross`.

### Il codice

- Da 13 642 a 13 053 istruzioni, da 12 446 a 11 968 righe.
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
