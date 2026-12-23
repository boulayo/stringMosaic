# Da fare su StringMosaic

Aggiornato al 2026-12-23 · versione 0.18.0 · ramo `language-review` (questo file esiste solo qui).

- § 1: che cosa devi decidere tu.
- § 2: il lavoro già deciso che resta da fare.
- § 3: che cosa è stato fatto.
- § 4: che cosa abbiamo deciso di non fare, e perché.

I numeri sono misurati su questa macchina (4 core) o contati sul codice con `tools/count_statements.py`. Dove un numero è una stima, c'è scritto.
Per decidere basta rispondere con i codici.

---

## 1. Da decidere

| voce | in breve | istruzioni | raccomando |
|---|---|---|---|
| **RG5** | in `matches`, `\u65e5` è quel carattere, e una sequenza sconosciuta è un errore | +5 | sì |
| **RG6** | togliere `bytes`, la lunghezza in byte | −2 | no, tenerla |
| **VL4** | la scheda grafica scorre da sola l'insieme più grande | +40 | decidi dopo la tua misura |
| **VL5** | un lancio porta alla scheda più unità di lavoro | 0 (circa 20 righe nel programma) | decidi dopo la tua misura |

### RG5 · Le sequenze con `\` dentro `matches`

In ogni testo del linguaggio `\u65e5` è il carattere `日`, e una sequenza che non esiste, come `\q`, è un errore. Il modello di `matches` è letto da un altro pezzo di programma, che ha di suo `\d`,
`\w`, `\s` e per il resto prende la lettera così com'è, senza dire niente. Con gli elementi `{perché, u6, 日本, casa, bcasab}`:

| scritto | oggi | con la proposta |
|---|---|---|
| `matches "\u65e5"` | niente: cerca il testo `u65e5` | `日本` |
| `matches "\bcasa\b"` | `bcasab`: cerca una `b` prima e una dopo | un errore: «unknown escape» |
| `matches "\é"` | niente: legge solo il primo dei due byte di `é` | `perché` |

Il secondo caso è il più insidioso: altrove `\b` vuol dire «confine di parola», e chi lo scrive qui ottiene candidate sbagliate senza un avviso.

**La proposta:** le sequenze sono quelle di ogni testo, più `\d \w \s \D \W \S`; una lettera o una cifra che non è fra queste è un errore. **Che cosa si perde:** `\f` e `\v` (salto pagina e
tabulazione verticale) e le cifre come `\0` si scrivono con `\u000c` o senza barra. **Raccomando: sì.** L'ho provata in una copia: 5 istruzioni in più, perché riusa la lettura dei testi. Delle prove di
`matches`, `t_syntax` e `t_cond` ne cambia una sola, su `\0`.

### RG6 · `bytes` serve?

`len` conta i caratteri, `bytes` conta i byte che occupano. Per le parole senza accenti sono uguali; `é` occupa 2 byte, `♠` e `日` ne occupano 3. Con `[a] {perché, perche, così, cosi, K♠, 日本}`:

| condizione | dà |
|---|---|
| `len = 6` | `perché perche` |
| `bytes = 7` | `perché` |
| `bytes = 6` | `perche 日本` |
| `bytes != len` | `perché così K♠ 日本`: chi ha caratteri fuori dall'ASCII |

Serve quando il limite è in byte e non in caratteri: una chiave AES da 32 byte, o bcrypt, che guarda solo i primi 72 byte.

**Se ne può fare a meno?** Con le parole senza accenti sì: basta `len`. Con le altre non c'è un modo semplice di scrivere lo stesso, perché bisogna contare a parte i caratteri da 2, da 3 e da 4 byte.
Toglierla farebbe risparmiare 2 istruzioni (misurate in una copia) e non renderebbe niente più veloce. **Raccomando di tenerla.**

### VL4 e VL5 · La scheda grafica aspetta la CPU

**Come funziona oggi.** Il modulo taglia la ricerca in **unità di lavoro**. La CPU scrive degli **ordini** per la scheda («prova questi pezzi»), e il programma glieli manda a gruppi: ogni invio è
un **lancio**. Ogni lancio ha un costo fisso, quindi la scheda lavora bene quando un lancio contiene milioni di candidate. Due cose lo impediscono:

1. **un ordine vale una candidata sola,** se non ci sono pezzi `floating`, e in un lancio ce ne stanno 8192;
2. **alla fine di ogni unità il lancio parte comunque,** anche se è quasi vuoto. Le unità sono piccole in casi normali: con `cross(a, b, c)` da 70, 70 e 100 elementi sono 4900 unità da 100 candidate.

**VL4** toglie il primo freno: un ordine dice «questi pezzi fissi, e scorri da sola le parole dalla 1 alla 300 di quell'insieme».
**VL5** toglie il secondo: se un'unità è piccola, il programma ne mette altre nello stesso lancio. L'ho trovato preparando la misura di VL4.

I lanci che servono, contati qui:

| ricerca | oggi | con VL4 | con VL4 e VL5 |
|---|---|---|---|
| 70 × 10 000 elementi | 140 | 70 | 16 |
| 4 × 30 000 elementi, con due separatori | 120 | 120 | 6 |
| 70 × 70 × 100 elementi | 4900 | 4900 | 13 |

Le candidate sono le stesse in tutte le versioni: 8 forme di insiemi confrontate con la CPU.

**Quanto si guadagna davvero** lo dice solo una scheda vera, e qui non c'è: è la prova 2 del § 2, con quattro programmi che cambiano solo per questo. Un indizio c'è già: nell'ultima riga, con la CPU che
fa la parte della scheda, VL5 scende da 11,1 a 6,1 s.

**Decidi dopo la misura:** VL4 se la colonna `vl4` è nettamente più veloce di `dopo`, VL5 se `vl5` è nettamente più veloce di `vl4`. Non sono nel ramo: le modifiche sono nel pacchetto delle prove, come
patch. VL4 tocca il modulo e il programma, VL5 solo il programma.

---

## 2. Da fare

1. **Le prove sul tuo computer,** in PowerShell. Il pacchetto `prove_pc.zip` te l'ho mandato a parte: si apre in una cartella nuova, e dentro c'è `LEGGIMI.txt`.

   | comando | risponde a | durata |
   |---|---|---|
   | `python prova_gpu.py giusto` | la scheda prova le stesse candidate della CPU? | alcuni minuti (stima) |
   | `python prova_gpu.py veloce` | quanto ci mette la scheda: prima, dopo, vl4, vl5 | al più un quarto d'ora circa: si tara da sola |
   | `python prova_cpu.py` | quanto ci mette la CPU: prima e dopo | un minuto o due |
   | `python prova_cpu.py FILE.txt …` | i tuoi file di insiemi danno le stesse candidate? | dipende dai file |
   | `python stringMosaic\tests\run_tests.py --tool sm_dopo.exe` | le prove del modulo passano sul tuo processore? | alcuni minuti |

   «Prima» è il modulo 0.17.1, «dopo» la 0.18.0, «vl4» la 0.18.0 con in più VL4, «vl5» con VL4 e VL5. Il programma è lo stesso, la 9.5.1.
2. **Unire il ramo** e mettere il tag `v0.18.0`. I tag li crei tu: da qui il push dei tag è rifiutato.
3. **Il programma che usa il modulo,** quando prenderà la 0.18.0:
   - **i file degli insiemi** si riscrivono con `python3 tools/convert_sets.py --in-place FILE` (l'originale resta in `FILE.old`); quello che non sa
     riscrivere, o che conviene guardare, lo dice;
   - **le ricerche salvate** ripartono da capo: la firma è cambiata (`SG_MODEL` 12);
   - **le prove da aggiornare** sono quelle che aspettano `boundaries = …` (SL29), «text file not found» (BG10c), «min > max» per i numeri calcolati (SL5),
     un insieme spento con un pick (BG5), `about N` e `fewer than N` nel conteggio (BG6), `--count --quiet` (BG10e), e ogni file scritto nella lingua
     vecchia;
   - **chi calcola da sé i passi di `[@renders]`** (per esempio sulla scheda) deve accettare 0 e numeri negativi in `ROTATE`, `LEFT` e `RIGHT`, 0 in `PAD`,
     `REPEAT` e `INTERLEAVE`, e togliere anche le tabulazioni in `TRIM`;
   - **`n` nelle condizioni** è `pieces` (RG1), anche nei messaggi di `sep … at`; un componente di nome `len` o `bytes` è `[len]` o `[bytes]`;
   - **il testo di `pad` e `interleave`** va tra virgolette (RG3), anche in `[@renders]`;
   - **`only_set`** mostra un insieme come se fosse l'ultimo del file;
   - **per i file** conviene chiamare `mosaic_compose_unit` per ogni unità: `mosaic_compose_piece` funziona ancora, ma va una riga alla volta;
   - **`--parse-dump`, `--parse-ast` e il corpus** non esistono più (TG4): vanno tolte le prove che li usano, e `-DMOSAIC_TESTING` dalla compilazione.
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
| TG3 | il risultato di un `case` è un numero o un testo **tra virgolette** (sotto) |
| RG1 | il numero dei pezzi si scrive `pieces` invece di `n`; `pieces`, `len` e `bytes` sono parole riservate (sotto) |
| RG2 | in un pick, `in {…}` accetta anche elementi che il pool non ha: semplicemente non ci sono mai |
| RG3 | `interleave` e `pad` prendono un testo tra virgolette o un insieme, come `insert` (sotto) |
| RG4 | una condizione vale 1 o 0 anche dentro un `case` (sotto) |

`extract` e `drop`, con le parole `cane` e `aiuola`:

| scritto | dà | vuol dire |
|---|---|---|
| `extract(in vowels) only` | `ae`, `aiuoa` | tutte le vocali |
| `drop(in vowels) only` | `cn`, `l` | la parola senza le vocali |
| `extract(pos <= 3 and in vowels) only` | `a`, `aiu` | tutte le vocali fra i primi tre caratteri |
| `extract(count(in vowels) = 2) only` | `ae`; `ai`, `au`, `ao`, `aa`, `iu`… | due vocali, in tutti i modi |
| `extract(count(in vowels) = len / 2) only` | `ae`; `aiu`, `aio`, `aia`, `auo`… | tante vocali quanta è metà della parola |

**TG3, i testi di un `case`.** Il testo si scrive tra virgolette, anche nel confronto:

    [seme] {c, q, p, f}
    [num] {1, 2}
    [k] pick 2 from cross(seme, num)
      where count(case seme when {c, q} then "rosso" else "nero" end = "rosso") = 1

Una parola senza virgolette è sempre il nome di qualcosa, quindi `then rosso` è un errore chiaro: «'rosso' is not a column, a set or an object of the pool».

**RG1, `pieces`.** È quanti pezzi ci sono: i componenti presenti in un `cross` (`where pieces = 2`), gli oggetti di un pick, i pezzi di una parola (`extract(pos = pieces)` è l'ultimo).
Scritta da sola è sempre quel numero; un tuo insieme con quel nome si scrive `[pieces]`. `n` torna un nome qualsiasi:

    [n] {1, 2}
    [a] {x, y}
    [k] pick 2 from cross(n, a) where count(n = 1) = 2

dà `1x1y 1y1x`; prima non dava niente, perché `n` era il numero dei pezzi. Se `n` resta al posto di `pieces`, l'errore è «'n' is not a value». `convert_sets.py` la riscrive da solo: su 747 file con `n`
in una condizione gli esiti sono gli stessi di prima. In più, il pool di un pick tiene le sue colonne anche se un componente si chiama `pos`, `idx` o `seg` (`[pos] = 1`); prima le perdeva tutte.

**RG1, `len` e `bytes`.** Scritte da sole sono sempre la lunghezza; un tuo insieme con quel nome si scrive tra parentesi quadre. Con `[len] {1, 22}` e `[a] {x, y}`:

| scritto | dà |
|---|---|
| `cross(len, a) where len = 2` | `1x 1y`; prima niente, perché `len` era l'insieme |
| `cross(len, a) where [len] = 22` | `22x 22y` |
| `pick 2 from cross(len, a) where count(p, q, [len](p) = [len](q)) = 1` | `1x1y 1y1x 22x22y 22y22x`: due oggetti con lo stesso `len` |

La forma `[nome](p)` dell'ultima riga è nuova e vale per ogni nome, anche con uno spazio (`[il mio seme](p)`). Resta una regola sola: dove una parola ha un significato, vince la parola; le parentesi
quadre indicano sempre una cosa tua.

**RG3, `interleave` e `pad`.** Con la parola `casa` e `[s] {-, +}`:

| scritto | dà | prima |
|---|---|---|
| `interleave(1, "-") only` | `c-a-s-a` | lo stesso |
| `interleave(1, {-, +}) only`, o `interleave(1, s) only` | `c-a-s-a c+a+s+a` | `c{-, +}a{-, +}s{-, +}a`, o `csasssa` |
| `pad(6, {-, +}) only` | `casa-- casa++` | un errore |
| `pad(6, "0") only` | `casa00` | lo stesso |
| `pad(6, 0)` | un errore: un testo va tra virgolette | `casa00` |

**RG4, l'esempio.** Con `[w] {a, bcd, ab}`, `w where case when len > 1 then like "a%" else 1 end = 1` dà `a ab`; prima era un errore, e si aggirava con `(like "a%") + 0`.

`convert_sets.py` riscrive da solo sia `[len]` sia le virgolette di `pad` e `interleave`: su 1458 file con queste parole gli esiti sono gli stessi che col ramo di prima.

**RG2, l'esempio.** Con `[p] {a, b, c}`, `pick 2 from p where count(in {a, e, i, o, u}) = 1` dà `ab ac ba ca`; prima era un errore, perché `e` non è nel pool. In cambio, un errore di battitura in
quella lista non è più segnalato.

**Le guide** descrivono solo il linguaggio e il programma come sono, con esempi: niente versioni, niente «prima era così». Una prova (`t_module_docs`) fallisce se in un documento ne torna
traccia. Per riscrivere un file vecchio c'è `tools/convert_sets.py`.

Il **posto nella lista** conta ancora dove l'ordine è la domanda: `ascending`, `descending`, `run`, `groups` e `idx`.

### La velocità

Secondi con la 0.17.1 (**prima**) e con la 0.18.0 (**dopo**), stessi insiemi e stesse candidate: il numero più piccolo è il migliore. «4 volte» vuol dire
che la nuova ci mette 4 volte **meno**. Sono i 9 casi di `prova_cpu.py`; fra una misura e l'altra i rapporti si spostano anche del 20%.

| caso | candidate | 1 thread: prima → dopo | più veloce | 4 thread: prima → dopo | più veloce |
|---|---|---|---|---|---|
| un file di 3000 parole, poi un numero | 12 milioni | 0,276 → 0,221 s | 1,3 volte | 0,262 → 0,067 s | **3,9 volte** |
| un file di 200 000 parole, poi un numero | 12 milioni | 0,305 → 0,255 s | 1,2 volte | 0,211 → 0,085 s | **2,5 volte** |
| un numero, poi un file | 12 milioni | 0,399 → 0,219 s | 1,8 volte | 0,388 → 0,064 s | **6,0 volte** |
| candidate di 50 caratteri | 12 milioni | 0,473 → 0,267 s | 1,8 volte | 0,129 → 0,074 s | 1,8 volte |
| tre insiemi con separatori e code | 43 milioni | 1,117 → 0,717 s | 1,6 volte | 0,277 → 0,177 s | 1,6 volte |
| tre insiemi con condizioni | 1,8 milioni | 0,204 → 0,183 s | 1,1 volte | 0,058 → 0,051 s | 1,1 volte |
| un pick con una somma | 226 mila | 0,273 → 0,158 s | 1,7 volte | 0,230 → 0,099 s | **2,3 volte** |
| un `permute` di 10 pezzi | 3,6 milioni | 0,174 → 0,143 s | 1,2 volte | 0,167 → 0,045 s | **3,7 volte** |
| parole con due vocali tolte (`drop`) | 224 mila | 0,126 → 0,093 s | 1,4 volte | 0,095 → 0,070 s | 1,4 volte |

**Perché con 4 thread il guadagno a volte è così grande.** Nelle righe 1, 3 e 8 il «prima» è quasi uguale con 1 e con 4 thread: il lavoro era **un'unità sola**, quindi
un thread lavorava e gli altri aspettavano. Ora si divide fra tutti.

**Le voci di questa revisione,** ognuna con il caso che la mostra meglio:

| caso | prima → dopo | voce |
|---|---|---|
| `cross(a, b, d) where a = 1000 uppercase only`, 3 milioni, 1 thread | 0,354 → **0,003 s** | VL1 |
| `matches "…"` su 3 milioni di candidate, 1 thread | 0,534 → **0,070 s** | VL2 |
| un pick da 20 000 parole con `count(in b) = 1` | 0,771 → **0,014 s** | VL3 |
| `range` con 3 milioni di numeri | 0,93 → 0,48 s | CO1 |
| `distinct(cross(…))`, 2 milioni | 0,69 → 0,51 s | CO1 |
| un pick di 1,1 milioni di stringhe | 0,59 → 0,42–0,51 s | CO1 |
| una lista di 1 milione di parole scritta nel file | 0,304 → 0,270 s | CO1 |

- **VL1:** `where a = 1000` guarda solo il pezzo `a`. Ora gli altri `a` si scartano subito anche quando dopo c'è una funzione. Quanto si guadagna dipende da quanto scarta la condizione.
- **VL2:** il modello di `matches` diventa una tabella pronta, e ogni carattere è una sola lettura. Con caratteri accentati o modelli enormi resta il metodo di prima.
- **VL3:** un elemento del pool si trova con un indice, invece di scorrerlo tutto.
- **CO1 e le liste lunghe:** nella prima versione la lista qui sopra ci metteva di più, 0,368 s, perché ogni parola era copiata due volte: in un pezzo di memoria suo, poi nella tabella
  dell'insieme. Ora il lettore la scrive subito nella tabella. La memoria è 182 MB (179 prima di CO1); per il `distinct` 164 (172 prima).

**EF8:** un file come ultimo pezzo di un `cross` costava il doppio per candidata, perché si leggeva una riga alla volta e la stringa si riscriveva da capo. Ora se ne tengono 64 alla
volta: `cross(a, file)` con 27 milioni di candidate scende da 0,691 a 0,397 s con un thread, e da 0,223 a 0,112 s con quattro; le stesse parole in memoria ci mettono 0,380 e 0,108 s.

**EF11:** in un `permute` tutti i pezzi si spostano, e il lavoro era un'unità sola: un thread, e una ricerca interrotta ripartiva da capo. Ora le unità si
tagliano anche sui pezzi mobili, quindi valgono i thread, la ripresa e più macchine.

### Il codice

Dall'inizio delle due revisioni: **da 13 642 a 11 850 istruzioni (−13%), da 12 446 a 11 078 righe.** Questa seconda parte:

| voce | che cosa | istruzioni |
|---|---|---|
| **CO1, CO2** | gli elementi degli insiemi stanno in blocchi grandi; tutta la memoria è in una lista sola, che alla fine si libera con una riga | −336 |
| **TG4** | via la stampa interna usata solo dalle prove | −852 |
| **VL1, VL2, VL3, RG2, TG3, DF1, DF2** | insieme | +18 |
| la correzione di CO2 (sotto) | | −19 |
| **RG1** | `pieces`, `len` e `bytes` riservate; la forma `[nome](p)` | −3 |
| **RG3, RG4** | insieme: una funzione sola per i segni di `change`, `insert`, `pad` e `interleave`, e tre controlli in meno nei `case` | −4 |
| le liste scritte subito nella tabella (CO1) | | −9 |

**TG4, che cosa ha cambiato.**
- Le prove guardano quello che il modulo dà (candidate, conteggi, errori), non la sua struttura interna. Che bastino l'ho controllato con le mutazioni: si guasta apposta una riga del
  modulo e si guarda se una prova se ne accorge. Al primo giro ne
  sfuggivano 7. Cinque mostravano prove mancanti, che ho aggiunto; due cadevano su controlli superflui, che ho tolto. Ora i guasti sono 296, e le prove li trovano tutti.
- La **firma** di una ricerca salvata si calcola dal testo del file. Non contano i commenti, le righe vuote, gli a capo e gli spazi in fondo alle righe. Contano invece gli spazi in più **dentro** una
  riga, le parentesi superflue e le maiuscole: se li cambi, la ricerca riparte da capo. Gli spazi interni contano perché a volte cambiano il significato: `in {a-b}` è un elemento, `in {a - b}` un
  altro.

**La correzione di CO2.** Con la memoria in una lista sola, due thread che chiedono memoria insieme si aspettano a vicenda. Preparando le prove per il tuo computer ho visto che
`drop(count(in vowels) = 2)`, che la chiedeva sette volte per parola, con 4 thread era passato da 0,060 a 0,265 s. Ora le funzioni che girano su ogni parola non ne chiedono più, e nella stessa misura il
tempo è 0,048 s. Una prova nuova (`tests/alloc_check.c`) conta le richieste con 1000 e con 4000 parole, e fallisce se crescono con le parole.

**Nella prima parte:** un `cross` in memoria lo compone lo stesso codice delle candidate (CD1), tolti i resti mai usati (CD7), ogni funzione del modulo è eseguita da almeno una prova (CD8).

### I difetti corretti

- **DF1:** un'unione con un file rifiutava un insieme usato anche altrove («'g' is read part after part»). Ora l'unione si legge in memoria. Con `[f] file(parole.txt)`, `[g] {q}`, `[u] f union g`,
  `[c] cross(u, g)` funziona come quando `f` è una lista.
- **DF2:** due avvisi sbagliati: `sep {} at pos = 1` diceva che non si provava niente, ma le candidate c'erano; `cross({x}, {}?)` diceva vuoto l'insieme `c` e non il pezzo `{}`.
- **Un secondo argomento in `extract`, `drop` e `units`** (`units("-", "x")`) era ignorato in silenzio; ora è un errore.
- **La stima di `--count` su un `permute` grande** non finiva: 38 secondi con 12 pezzi, senza fine con 15. Ora 0,07 secondi, con l'errore dichiarato.
- **BG1–BG8, BG9b, BG10a–BG10e:** ognuno ha la sua prova in `tests/`.
- **`sep … at` oltre il 63° punto di unione:** nel `cross` della candidata il separatore spariva in silenzio; ora è l'errore che c'era già negli altri `cross`.
- **Un pool vuoto** ha un messaggio solo, «'…' has no elements», invece di quattro.
- **Un `cross` che non può essere generato al volo** perché un suo `where`, scritto dopo una funzione, nomina i componenti: l'errore ora dice questo.

---

## 4. Deciso di no, o lasciato com'è

- **TG1, TG2 · `sep … at` resta ovunque,** nei `cross`, nei `permute` e nei pick, con i segmenti (`seg`, `spos`, `ascending(idx, segment)`).
- **CD1, il `cross` generato al volo dentro il compositore: no, per ora.** Il compositore va solo in ordine, mentre il `cross` al volo sa dare l'elemento numero *k*. Senza, le stime di `--count`
  guarderebbero solo l'inizio di ogni unità, e sarebbero sbagliate in silenzio. Toglierebbe circa 75 righe e ne aggiungerebbe circa 40 (stima). È una conclusione mia: se non ti convince si riapre.
- **EF11, la parte lasciata fuori:** un `cross` con pochissimi elementi fissi e il resto `floating`, come `cross({x}, floating(w))`, resta un'unità sola. Quelle
  candidate le può comporre la scheda grafica, che riceve i pezzi fissi e fa da sé i mobili: tagliarli darebbe unità diverse fra CPU e GPU. Con un solo
  pezzo fisso c'è il rimedio: `permute({x}, w)` dà le stesse candidate con tutti i thread.
- **SL18, `or` dopo una funzione in un pick: resta un errore.** È l'unico caso in cui due condizioni non si possono unire con `or`.
  - Un **pick** pesca dei pezzi e li unisce in una stringa. Con `[p] {ab, c, d}`, `[h] pick 2 from p` dà `abc abd cab cd dab dc`.
  - Le condizioni di un `where` sono di due tipi: sui **pezzi** pescati (`count(in {c}) = 1`: c'è il pezzo `c`) e sulla **stringa** (`like "d%"`:
    comincia per `d`).
  - Dopo una **funzione** la stringa è un'altra: con `reverse only`, `dab` diventa `bad`. Da lì in poi il programma ha in mano il testo `bad`, e non sa più che
    veniva da `d` e `ab`.
  - Con **`and`** non è un problema: ognuna delle due domande può scartare da sola, nel momento in cui si può fare.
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
- **SL1, SL19, i doppioni** dei `cross` e di `text(…)` restano: toglierli sempre rallenta la ricerca. Chi li vuole togliere scrive `distinct(…)`.
- **EF9, le funzioni su un file:** il costo è distribuito, e nessun pezzo supera il 10%. Un percorso a parte dà 1,4 volte, ma sarebbe una seconda copia delle funzioni.
- **EF10, la compilazione guidata dai dati (PGO):** di solito dal 5 al 10%, misurata nel caso migliore. Vuole due compilazioni e un allenamento: non vale la pena. `-O3` e `-march=native` non
  danno niente di misurabile.
- **Le funzioni con un solo risultato scritte direttamente nella candidata:** da 0,23 a 0,19 s su 3 milioni di candidate, per 13 istruzioni in più. Poco.
- **Più thread per costruire gli insiemi:** la costruzione dura meno di 2 secondi, contro ricerche di ore.
- **EF2, EF5 (il blocco unico), G1, G3, CD3, CD4, CD5, CD6:** poco guadagno per il lavoro o per il rischio.
- **Restano nel linguaggio:** le funzioni piccole (`trim`, `pad`, `double`, `mirror`: circa 10 istruzioni l'una), SL8 (nomi senza distinzione fra maiuscole e minuscole), SL13 `tail`, SL14
  `directions both`, SL17 le partizioni (`classes` 53 istruzioni, `units` 61), SL18 le funzioni dei pick, SL20 la union letta a parti, SL21 `matches`, SL22 i numeri calcolati, SL23 la stima dei pick,
  SL24 `!`, SL25 `[@renders]`, SL26 `pattern`, SL27 `idx`, SL28 gli insiemi `…Ext`.
