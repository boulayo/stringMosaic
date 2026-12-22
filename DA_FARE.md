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

**SL4b · `extract(in V)` al posto di `extract(count(in V) = all)`**
- `extract` e `drop` provano tutti i modi di scegliere i pezzi, e la condizione dice quali scelte tenere. Con `[w] {cane} classes(V = in vowels)`:

  | scritto | dà |
  |---|---|
  | `extract(count(in V) = all) only` | `ae`: tutte le vocali, quante che siano |
  | `extract(count(in V) = 2) only` | `ae`, ma solo per le parole con due vocali |
  | `extract(count(in V) = 1000) only` | niente: nessuna parola ha mille vocali |
  | `extract(count(in V) >= 0) only` | `ae`, `a`, `e` e il testo vuoto: anche le scelte parziali |

- Qui `all` vuol dire «quante ne ha questa parola», e un numero grande non lo può sostituire. Nelle altre funzioni sì, e da lì `all` è già sparito.
- **Proposta:** `extract(in V)` prende tutti i pezzi di `V`, `drop(in V)` li toglie tutti. `all` sparisce del tutto dal linguaggio.
- **Raccomando:** sì. Finché non decidi, `= all` resta valido in `extract` e `drop`.

**SL4c · Un numero calcolato in `extract` e `drop`**
- Avevi chiesto se con `len` si può estrarre una quantità che dipende dalla lunghezza della parola. Oggi:
  - **lettere qualsiasi: sì,** con `remove`. `[w] {cane} remove(len / 2) only` dà `ca`, `cn`, `ce`, `an`, `ae`, `ne`;
  - **lettere di una classe, in proporzione alla classe: sì,** in due passi. `… extract(count(in V) = all) only remove(len / 2) only` tiene prima le vocali e
    poi ne toglie la metà;
  - **lettere di una classe, in proporzione alla parola intera: no.** `extract(count(in V) = len / 2)` è un errore, perché lì il numero va scritto.
- **Proposta:** accettare un calcolo anche lì, come già fanno `left`, `right` e `remove`. Circa 15–20 istruzioni in più (stima).
- **Raccomando:** sì, per coerenza. Non sostituisce SL4b: `len` è la lunghezza della parola, non il numero delle sue vocali.

**EF8 · Un file come ultimo pezzo di un `cross`**
- `cross(a, file)` costa 24 ns per candidata; con le stesse parole in memoria 14 ns. Il file arriva una riga alla volta, e per ogni riga si ripete tutto
  il giro degli altri pezzi.
- **Proposta:** passare le righe al compositore a blocchi (per esempio 64). Guadagno stimato fino a 1,6 volte, con circa 20 istruzioni in più (stima).
  Cambia l'ordine di `--list`.
- **Raccomando:** sì, se usi spesso un file grande come ultimo pezzo; altrimenti no.

---

## 2. Da fare

1. **Le prove sul tuo computer:** la 0.17.1 contro la 0.18.0, con i file degli insiemi riscritti da `tools/convert_sets.py` per la nuova. Con la CPU si può
   fare subito; con la GPU serve prima il punto 3, perché la scheda la usa il programma. Qui una GPU non c'è: quella parte non è provata.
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

La regola è una: **`[nome] SORGENTE passo passo …`**, su quante righe si vuole. Un passo è una funzione o un `where`, e prende quello che lo precede. La
guida ha la tabella completa delle differenze (§ 9.4).

| voce | che cosa cambia |
|---|---|
| SL3, SL12 | prima la sorgente con le sue parti (`sep`, `tail`, `directions`), poi i passi nell'ordine in cui agiscono; gli a capo non contano |
| SL11 | le candidate sono gli elementi dell'**ultimo insieme** del file |
| SL4 | un numero solo è esatto: `remove(2)` toglie due caratteri, `remove(0, 2)` da zero a due; `all` resta solo in `extract` e `drop` |
| SL5 | i numeri fuori campo hanno il loro valore naturale, scritti o calcolati; un `min > max` scritto è un errore |
| SL6 | una colonna si confronta come in SQL: con un numero come numero, con un testo in ordine alfabetico |
| SL9 | dopo `in`, `sep`, `tail`, `from` va un insieme solo; uno composto va tra parentesi |
| SL10, SL16 | quattro piccole regole rese uguali; una `"` apre sempre un testo |
| SL15, SL29 | via `mod`, `power`, `sign`, `greatest`, `least` e `boundaries` |
| SL18 | in un pick, una condizione sugli oggetti e una sulla stringa si uniscono anche con `or`; dopo una funzione solo con `and` |
| SL2, G2 | un `cross` si comporta allo stesso modo ovunque, e tiene le sue colonne anche come pool di un pick |

Il **posto nella lista** conta ancora dove l'ordine è la domanda: `ascending`, `descending`, `run`, `groups` e `idx`.

### La velocità

Tempo prima diviso tempo dopo, sugli stessi file convertiti e con lo stesso numero di candidate. Nessun caso è più lento oltre l'errore di misura. Fra una
misura e l'altra questi rapporti si spostano anche del 20–25%: contano gli ordini di grandezza.

| caso | 1 thread | 4 thread |
|---|---|---|
| un file piccolo per un insieme (EF1, EF3, EF4) | 1,17 | 4,23 |
| un file medio | 1,18 | 2,70 |
| candidate lunghe (EF3) | 2,42 | 2,35 |
| tre insiemi in memoria con le code | 1,47 | 1,45 |
| un pick (EF5, EF7) | 1,70 | 1,76 |
| un file dietro un insieme opzionale | 1,20 | 2,34 |
| lettura di 180 000 parole con quattro funzioni | 1,58 | – |
| condizioni, `permute`, testi | da 1,02 a 1,08 | da 0,96 a 1,12 |
| un `permute` come candidata (EF11) | 1,0 | da 2,7 a 4,0 |

**EF11:** in un `permute` tutti i pezzi si spostano, e il lavoro era un'unità sola: un thread, e una ricerca interrotta ripartiva da capo. Ora le unità si
tagliano anche sui pezzi mobili, quindi valgono i thread, la ripresa e più macchine. L'ordine di `--list` è lo stesso, tranne che con più separatori:
si alternano a ogni gruppo di candidate, come già in un `cross`.

### Il codice

- Da 13 642 a 13 069 istruzioni, da 12 446 a 11 976 righe.
- **CD1:** un `cross` in memoria lo compone lo stesso codice delle candidate. **CD2:** gli strumenti delle prove sono fuori dalla libreria. **CD7:** tolti i
  resti mai usati.
- **CD8:** ogni funzione del modulo è eseguita da almeno una prova. Scrivendo queste prove è uscito un difetto vecchio, corretto (sotto).

### I difetti corretti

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
- **SL18, `or` dopo una funzione:** in un pick la condizione sugli oggetti si controlla mentre si pesca, prima della funzione; quella sulla stringa dopo. Con `and`
  ognuna si controlla al suo momento; con `or` bisognerebbe ricordare per ogni stringa da quali oggetti viene. L'errore lo dice, e il rimedio è scrivere il
  `where` prima della funzione.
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
