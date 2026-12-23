# Da fare su StringMosaic

Aggiornato al 2026-12-23 · versione 0.18.0 · ramo `language-review`. Questo file esiste solo su questo ramo: `main` ha la 0.18.0 senza i file di lavoro.

- § 1: che cosa devi decidere tu.
- § 2: il lavoro già deciso che resta da fare.
- § 3: che cosa è stato fatto.
- § 4: che cosa abbiamo deciso di non fare, e perché.

I numeri sono misurati sulla macchina dove lavoro io (4 core) o contati sul codice con `tools/count_statements.py`. Dove vengono dal tuo computer, o sono una stima, c'è scritto.

---

## 1. Da decidere

Sono piccole cose emerse dall'ultima rilettura. Nessuna blocca la 0.18.0; per decidere basta rispondere con i codici.

| voce | in breve | raccomando |
|---|---|---|
| **M1** | nel riepilogo il pool di un pick compare come `off` | scrivere a che cosa serve |
| **M2** | con un pezzo solo la coda non compare nella spiegazione di una candidata | mostrarla |
| **M3** | un componente scritto due volte compare come `ingredient of (a)` | scrivere il nome del cross |
| **M4** | `--dump` mostra anche gli insiemi nascosti | nasconderli |
| **M5** | 18 mutazioni commentate come «STALE» in `tests/mut_sets.py` | toglierle |

**M1.** Con `[deck] {A, K, Q, J}` e `[hand] pick 2 from deck` il riepilogo scrive `deck 4 off`, la stessa parola di un insieme spento con `!`.
Succede anche a un insieme usato solo dopo `sep` o `tail`. Per i componenti di un cross dice già a che cosa servono (`ingredient of c`):
raccomando lo stesso, `pool of hand` e `sep of hand`.

**M2.** `mosaic_explain` dice come è fatta una candidata. Con `[a] {x, y}`, `[candidate] cross(a)` e `tail {"!", "?"}`, per `x!` dice `pieces: a = "x"`:
la coda manca. Con due pezzi c'è (`…; separator "-"; tail "!"`). Raccomando di mostrarla sempre.

**M3.** Con `[a] {x, y}` e `[k] cross(a, a)` il riepilogo scrive `a 2 ingredient of (a)` invece di `ingredient of k`.

**M4.** Un insieme scritto tra parentesi, come `(a union b)`, ha in memoria un posto senza nome. Il riepilogo non lo mostra; `--dump` sì, come `[<1>]`.

**M5.** Sono mutazioni di codice che non esiste più (per esempio le clausole di `[@rules]`), lasciate come promemoria. Lo script che le prova le salta.
Raccomando di toglierle: le parti di oggi hanno già le loro.

M1, M2 e M3 c'erano già nella 0.17.1.

---

## 2. Da fare

1. **Il tag `v0.18.0` su `main`.** Lo crei tu: da qui il push dei tag è rifiutato. La guida d'integrazione lo nomina già, per chi usa `FetchContent`.

       git fetch origin
       git tag v0.18.0 origin/main
       git push origin v0.18.0

2. **EF6 · Le candidate a blocchi per il programma.** Oggi il programma riceve una chiamata per candidata (8 ns) o righe di testo da rileggere (23 ns).
   Un blocco binario con le lunghezze accanto gli eviterebbe la copia e permetterebbe di calcolare gli hash a gruppi. Dal 30 al 35% in meno dal lato del
   programma (stima). Si fa quando si lavora sul programma: senza, non si può misurare.

Il programma che usa il modulo è già alla 0.18.0, con VL4 e VL5: il suo elenco è nel suo `DA_FARE.md`.

---

## 3. Fatto

### La rilettura prima di unire in `main`

Due lettori che non conoscevano il progetto hanno riletto le guide, gli esempi e i README provando ogni comando; le prove del programma, riscritte
per il linguaggio nuovo, hanno fatto il resto. Sono usciti cinque difetti della 0.18.0, tutti corretti con la loro prova e la loro mutazione:

- **Un testo lungo stampato fuori dal modulo faceva cadere il programma.** `mosaic_print_text` chiedeva la memoria al contesto in uso, e un programma
  la chiama anche quando non ce n'è nessuno. Bastava un testo di più di 256 byte. Veniva da CO2.
- **`--dump`, `--explain` e la firma del contenuto cadevano su un'unione letta a parti,** come `[w] a union b reverse` con `a` in un file: leggevano come
  elementi una lista che non ne aveva. Ora l'unione ha lo stesso segnaposto di un file. Veniva da CO1.
- **Con la traccia degli hash l'ordine di un file cambiava.** Un programma può chiedere di ricordare da quale stringa viene ogni hash
  (`MOSAIC_TRACE_HASHES`); con quella richiesta i pezzi di un file si percorrevano uno alla volta, e le candidate uscivano in un ordine diverso da
  quello della guida. Ora succede solo se il file ha davvero una funzione di hash. Veniva da EF8.
- **Il piano di memoria salvato** si riconosceva dai byte del file, la firma dal suo testo senza commenti: cambiando solo un commento la ricerca
  riprendeva, ma il piano veniva scartato con una nota. Ora leggono lo stesso testo.
- **`--help` diceva «3 = out of memory»;** il codice di uscita è 1.

In più:
- un messaggio dei pick era di 145 colonne e ora sta nelle 128;
- la prova di Unicode si salta da sola, e lo dice, con un Python che non è il 3.13 (prima falliva);
- una prova cercava la scritta `ERRORE FATALE`, che nessun programma stampa più: quel controllo non scattava mai;
- tre prove ora girano anche su un programma che usa il modulo, senza dare per scontato lo strumento.

**Tutto in inglese:** `README.it.md` non c'è più, e le parole italiane usate come dati (`casa`, `Città`, `aiuola`, `perché`, `ciao`) sono parole inglesi
che provano le stesse cose. Le 87 mutazioni che dipendevano da quelle prove sono ancora tutte trovate.

**Le guide.** Corretti i punti che non erano più veri: il testo di `pad`, che cosa va tra virgolette, dove punta un messaggio, due regole della
grammatica. Tolti i dettagli interni; i passi lunghi sono divisi. La guida per chi scrive un programma nomina ogni funzione, tipo e campo delle
intestazioni pubbliche.

**`main`** ha la stessa storia di questo ramo senza `DA_FARE.md` e senza `tools/count_statements.py`: 42 commit invece di 64.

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
| RG5 | in `matches`, le sequenze con `\` sono quelle di ogni testo; una sconosciuta è un errore (sotto) |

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

**RG5, le sequenze con `\` in `matches`.** Dopo `\` vanno un segno (`\.` è un punto), una classe (`\d`, `\w`, `\s` e i contrari `\D`, `\W`, `\S`) o le sequenze di ogni testo (`\n`, `\r`, `\t`,
`\u65e5`, `\u{65e5}`). Con gli elementi `{perché, u6, 日本, casa, bcasab}`:

| scritto | dà | prima |
|---|---|---|
| `matches "\u65e5"` | `日本` | niente: cercava il testo `u65e5` |
| `matches "\é"` | `perché` | niente: leggeva solo il primo dei due byte di `é` |
| `matches "\bcasa\b"` | un errore: «wrong escape \b» | `bcasab`: `\b` era la lettera `b` |

Il «confine di parola», che altrove si scrive `\b`, non c'è. Per trovare `casa` come parola intera si scrive `matches "(^|[^a-z])casa([^a-z]|$)"`. Nei file vecchi `convert_sets.py` toglie la barra dove
non contava niente, così le candidate restano le stesse, e lo segnala.

`convert_sets.py` riscrive da solo sia `[len]` sia le virgolette di `pad` e `interleave`: su 1458 file con queste parole gli esiti sono gli stessi che col ramo di prima.

**RG2, l'esempio.** Con `[p] {a, b, c}`, `pick 2 from p where count(in {a, e, i, o, u}) = 1` dà `ab ac ba ca`; prima era un errore, perché `e` non è nel pool. In cambio, un errore di battitura in
quella lista non è più segnalato.

**Le guide** descrivono solo il linguaggio e il programma come sono, con esempi: niente versioni, niente «prima era così». Una prova (`t_module_docs`) fallisce se in un documento ne torna
traccia. Per riscrivere un file vecchio c'è `tools/convert_sets.py`.

Il **posto nella lista** conta ancora dove l'ordine è la domanda: `ascending`, `descending`, `run`, `groups` e `idx`.

### La velocità

Secondi **sul tuo computer** con la 0.17.1 (**prima**) e con la 0.18.0 (**dopo**), stessi insiemi e stesse candidate: il numero più piccolo è il migliore. «4 volte» vuol dire
che la nuova ci mette 4 volte **meno**. Sono i 9 casi di `prova_cpu.py`.

| caso | candidate | 1 thread: prima → dopo | più veloce | 16 thread: prima → dopo | più veloce |
|---|---|---|---|---|---|
| un file di 3000 parole, poi un numero | 12 milioni | 0,168 → 0,155 s | 1,1 volte | 0,172 → 0,029 s | **5,9 volte** |
| un file di 200 000 parole, poi un numero | 12 milioni | 0,319 → 0,231 s | 1,4 volte | 0,249 → 0,052 s | **4,8 volte** |
| un numero, poi un file | 12 milioni | 0,325 → 0,167 s | 1,9 volte | 0,330 → 0,031 s | **11 volte** |
| candidate di 50 caratteri | 12 milioni | 0,415 → 0,193 s | 2,2 volte | 0,070 → 0,043 s | 1,6 volte |
| tre insiemi con separatori e code | 43 milioni | 0,700 → 0,547 s | 1,3 volte | 0,119 → 0,100 s | 1,2 volte |
| tre insiemi con condizioni | 1,8 milioni | 0,146 → 0,138 s | 1,1 volte | 0,031 → 0,032 s | uguale |
| un pick con una somma | 226 mila | 0,235 → 0,126 s | 1,9 volte | 0,187 → 0,083 s | **2,3 volte** |
| un `permute` di 10 pezzi | 3,6 milioni | 0,121 → 0,105 s | 1,2 volte | 0,127 → 0,022 s | **5,8 volte** |
| parole con due vocali tolte (`drop`) | 224 mila | 0,244 → 0,102 s | **2,4 volte** | 0,179 → 0,089 s | 2,0 volte |

**Perché con 16 thread il guadagno a volte è così grande.** Nelle righe 1, 3 e 8 il «prima» è quasi uguale con 1 e con 16 thread: il lavoro era **un'unità sola**, quindi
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

### La scheda grafica (VL4, VL5)

**Il problema.** La CPU scrive degli **ordini** per la scheda («prova questi pezzi»), e il programma glieli manda a gruppi: ogni invio è un **lancio**, e ogni lancio ha un costo fisso. La scheda
rende quando un lancio contiene milioni di candidate. Due cose lo impedivano:

1. **un ordine valeva una candidata sola,** se non c'erano pezzi `floating`, e in un lancio ce ne stanno 8192;
2. **alla fine di ogni unità di lavoro il lancio partiva comunque,** anche se era quasi vuoto, e le unità sono spesso piccole.

**VL4** toglie il primo freno. Con `cross(a, b)`, 3 elementi in `a` e 100 000 in `b`, prima servivano 300 000 ordini; ora ne bastano 147, ognuno di circa 2000 candidate: «questo elemento di `a`, e
scorri da sola questi 2000 di `b`». Un'unità di lavoro fissa già i primi pezzi; fra gli insiemi che restano liberi, la scheda scorre il più grande.

**VL5** toglie il secondo: se un'unità è piccola, il programma ne mette altre nello stesso lancio.

Secondi sulla **tua** macchina, solo schede, il migliore di due giri (fra un giro e l'altro cambiano di circa il 6%):

| ricerca | candidate | senza | con VL4 | con VL4 e VL5 | lanci della NVIDIA: senza, VL4, VL4 e VL5 |
|---|---|---|---|---|---|
| tre insiemi | 320 milioni | 20,9 s | 14,1 s | **12,3 s** | 26 475, 1124, 68 |
| due insiemi, uno grande | 225 milioni | 16,9 s | 11,4 s | **10,1 s** | 17 820, 176, 46 |
| quattro insiemi | 262 milioni | 17,1 s | 12,2 s | **11,1 s** | 21 288, 5626, 250 |
| un file, poi un numero | 200 milioni | 15,5 s | 8,9 s | 9,4 s | 15 866, 182, 183 |
| tre insiemi, unità piccole | 10 milioni | 2,2 s | 2,0 s | **1,1 s** | 6365, 6755, 12 |
| un insieme e pezzi mobili | 40 milioni | 3,4 s | 3,4 s | 3,4 s | 724, 720, 18 |

- Con un **file** VL5 non fa niente: la differenza fra 8,9 e 9,4 è il rumore della misura. Quello stesso caso con la 0.17.1 ci metteva 45,4 s.
- Con i **pezzi mobili** non cambia niente: un ordine valeva già molte candidate.
- La scheda prova le **stesse candidate** della CPU: 8 forme di insiemi su 8, da te e qui.

**Che cosa c'è già.** La parte di VL4 che sta nel modulo è nel ramo. Per avere i tempi della tabella serve anche la parte del programma (§ 2, punto 2).

Una prova nuova in `tests/api_check.c` esegue sulla CPU lo stesso codice che gira sulla scheda, e confronta le candidate con quelle del modulo: così un errore in questa parte si vede anche senza una
scheda. L'unica cosa strana che ho visto è di qui: pocl, la libreria che su questa macchina fa finta di essere una scheda, ogni tanto si ferma da sola quando i lanci sono grandi (circa 1 volta su
4). Succede in un suo thread interno, e i controlli della memoria non trovano errori nel programma; sulla tua scheda pocl non c'è.

### Il codice

Dall'inizio delle due revisioni: **da 13 642 a 11 885 istruzioni (−13%), da 12 446 a 11 102 righe.** Questa seconda parte:

| voce | che cosa | istruzioni |
|---|---|---|
| **CO1, CO2** | gli elementi degli insiemi stanno in blocchi grandi; tutta la memoria è in una lista sola, che alla fine si libera con una riga | −336 |
| **TG4** | via la stampa interna usata solo dalle prove | −852 |
| **VL1, VL2, VL3, RG2, TG3, DF1, DF2** | insieme | +18 |
| la correzione di CO2 (sotto) | | −19 |
| **RG1** | `pieces`, `len` e `bytes` riservate; la forma `[nome](p)` | −3 |
| **RG3, RG4** | insieme: una funzione sola per i segni di `change`, `insert`, `pad` e `interleave`, e tre controlli in meno nei `case` | −4 |
| le liste scritte subito nella tabella (CO1) | | −9 |
| **RG5** | `matches` legge le sequenze con la funzione degli altri testi | +4 |
| **VL4** | gli ordini per la scheda con un insieme intero (la parte del modulo) | +37 |
| la rilettura prima di unire in `main` | | -6 |

**TG4, che cosa ha cambiato.**
- Le prove guardano quello che il modulo dà (candidate, conteggi, errori), non la sua struttura interna. Che bastino l'ho controllato con le mutazioni: si guasta apposta una riga del
  modulo e si guarda se una prova se ne accorge. Al primo giro ne
  sfuggivano 7. Cinque mostravano prove mancanti, che ho aggiunto; due cadevano su controlli superflui, che ho tolto. Ora i guasti sono 307, e le prove li trovano tutti.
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
- **RG6, `bytes` resta.** `len` conta i caratteri, `bytes` i byte: `perché` ha `len` 6 e `bytes` 7. Serve quando il limite è in byte (una chiave da 32 byte, i 72 di bcrypt); toglierla farebbe
  risparmiare 2 istruzioni, e con le lettere accentate non c'è un altro modo semplice di scrivere lo stesso.
- **Restano nel linguaggio:** le funzioni piccole (`trim`, `pad`, `double`, `mirror`: circa 10 istruzioni l'una), SL8 (nomi senza distinzione fra maiuscole e minuscole), SL13 `tail`, SL14
  `directions both`, SL17 le partizioni (`classes` 53 istruzioni, `units` 61), SL18 le funzioni dei pick, SL20 la union letta a parti, SL21 `matches`, SL22 i numeri calcolati, SL23 la stima dei pick,
  SL24 `!`, SL25 `[@renders]`, SL26 `pattern`, SL27 `idx`, SL28 gli insiemi `…Ext`.
