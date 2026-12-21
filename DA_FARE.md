# Revisione del linguaggio di StringMosaic: che cosa decidere e che cosa cambiare

Aggiornato al 2026-12-21 · StringMosaic 0.17.1 con le correzioni di questo ramo · ramo `language-review`.

Questo file esiste solo su questo ramo. Raccoglie quello che la revisione ha trovato e le proposte per semplificare il linguaggio e il codice:
- § 1: i bug;
- § 2: il linguaggio, cioè che cosa togliere, unificare o rendere più generale;
- § 3: la velocità;
- § 4: il codice che si può ridurre senza toccare il linguaggio;
- § 5: un ordine di lavoro.

**Come è scritta ogni voce.**
- **Che cos'è:** il pezzo del linguaggio o del codice.
- **Oggi:** come funziona, con un esempio. Gli esempi sono eseguiti con lo strumento del ramo: le dichiarazioni sono scritte una dopo l'altra, e
  `a | b` sono le righe che lo strumento scrive.
- **Il problema** e **la proposta**.
- **Che cosa si perde** e **il codice:** quanto se ne toglie, in istruzioni. Le righe del modulo sono lunghe e dense (12 846 righe, 16 204
  istruzioni), quindi conto le istruzioni: le basi sono contate, i risparmi sono stime.
- **Raccomando.**

Per decidere basta rispondere con i codici. Ogni cambio del linguaggio porta con sé tre cose:
- la guida, il tour e le prove aggiornati;
- un nuovo modello della firma (`SG_MODEL`), per cui una ripresa salvata riparte da capo invece di riprendere con regole diverse;
- un modo di riscrivere da soli i file già scritti.

**Le decisioni.**
- 2026-12-18: BG1–BG8, con BG4 come raccomandato.
- 2026-12-19:
  - BG9a, BG9c, BG9d lasciati come sono;
  - BG10c: una cartella, o un file che non è di testo, dà l'errore del file di testo non trovato;
  - BG10d: un insieme opzionale vuoto dà un avviso, che sia `{}` o un file vuoto;
  - SL8: i nomi restano senza distinzione fra maiuscole e minuscole, come in SQL;
  - SL9: dopo `in` l'insieme va sempre tra parentesi;
  - SL19: `text(…)` resta;
  - SL21 e SL25: `matches` e `[@renders]` restano;
  - SL4: sì, purché non porti incoerenze (l'analisi è nella voce).
- 2026-12-20:
  - BG9b, BG10a (come PHP 8), BG10b (solo «'a' contains itself»), BG10c (un messaggio solo), BG10e: come proposto, e fatti;
  - SL1: sì, se non rallenta e semplifica. La misura dice che rallenta la ricerca (vedi la voce): non si fa così.
  - SL2: come raccomandato;
  - SL13: `tail` resta;
  - SL15: come proposto, ma restano `sqrt`, `first`, `last`: vanno via `mod`, `power`, `sign`, `greatest`, `least`;
  - SL29: come proposto.
- 2026-12-21:
  - CD2: sì;
  - fatti SL15, SL29 e CD2;
  - SL2: le differenze 2, 3 e 4 vanno fatte con CD1 (le ragioni sono nella voce). Aspetta la decisione su CD1, che ora è spiegata meglio in § 4.
  - CD1: prima la misura. È fatta, ed è nella voce: il compositore non è mai più lento in modo apprezzabile.
  - CD1 con SL2 dentro: fatto solo in parte. Che cosa è cambiato e perché il codice non è sceso è nella voce CD1.

---

## 1. I bug

### Corretti

Corretti il 2026-12-18. Ognuno ha una prova in `tests/t_robust.py`, che fallisce con la 0.17.1.
- **BG1:** un pezzo della candidata citato dalle sue righe (`sep s`, `tail s`, `in s`) spariva; ora resta un pezzo.
- **BG2:** `distinct()` senza l'insieme faceva cadere il programma; ora è un errore chiaro.
- **BG3:** la stima di `--count` poteva dire «about 9» dove l'esatto era 729. Ora, dopo una stima grossolana, se le condizioni tagliano parti intere,
  il modulo prova il conto esatto. Dove non riesce, dice che l'errore non si può misurare.
- **BG4:** la concatenazione vuota c'è sempre, anche in un `cross` usato da un altro insieme.
- **BG5:** un insieme spento con `!` è come se le sue righe non ci fossero.
- **BG6:** i numeri oltre 2^64 sono scritti `1e25`, senza cifre false; su stdout `candidates: about N` indica una stima.
- **BG7:** un byte NUL in un file non tronca più la riga in silenzio.
- **BG8:** `\u{…}` funziona anche senza virgolette.
- **`lowercase` di `İ`:** ora dà `i`.

Sul corpus di 7805 file cambiano 51 file, tutti per queste correzioni.

### BG9 e BG10: fatti il 2026-12-20

BG9a, BG9c e BG9d restano come sono. Gli altri, con una prova ciascuno in `tests/t_robust.py` o `tests/t_alt_stream.py`:
- **BG9b:** i segnaposto del formato di `dates` non distinguono maiuscole e minuscole (`dd/mm` = `DD/MM`). Un solo lettore dei segnaposto per il
  controllo e per la scrittura, invece di due.
- **BG10a:** dove serve un numero, un testo che scrive un intero è quel numero (`len = "2"` è `len = 2`). Confrontato con un numero, un testo che non
  lo è rende il confronto falso, come una colonna che non è un numero. In un calcolo, o dove va una condizione, l'errore dice che è un testo, non più
  «syntax error».
- **BG10b:** un solo messaggio, «'a' contains itself», per un insieme che usa sé stesso, anche attraverso altri. Copre anche un caso che prima non
  dava nessun messaggio: due insiemi che si citano a vicenda in una condizione (`[a] {x} where in b`, `[b] {y} where in a`) davano una candidata vuota.
- **BG10c:** un file di dati mancante, una cartella, un file UTF-16 o con un byte NUL danno lo stesso messaggio, «text file not found», per
  `file(…)` e `text(…)`. Il controllo è uno solo (`text_fopen`). Il file degli insiemi tiene i suoi messaggi.
- **BG10d:** un file vuoto è un insieme senza elementi, come `{}`: un avviso, non un errore. Anche `[a]? {}` ora ha il suo avviso («it is as if the
  set were not there»).
- **BG10e:** con `--quiet` lo strumento scrive solo i risultati, gli errori e gli avvisi: niente riepilogo e niente note, anche con `--count`.
- **Un insieme spento citato** in una condizione di un altro insieme dà l'errore nel punto in cui è citato, prima di qualunque avviso. Le condizioni
  della candidata possono leggerlo come lista, come prima.

---

## 2. Il linguaggio

Il linguaggio è cresciuto aggiungendo casi, e oggi ha due problemi. Il primo: lo stesso testo può avere due significati secondo il punto in cui sta
(§ 2.2). Il secondo: ci sono parole e pezzi interi che fanno cose che si scrivono già in un altro modo (§ 2.3, § 2.4). Le proposte vanno verso:
- meno parole;
- una regola dove oggi ce ne sono due;
- comportamenti che vengono da sé da un codice semplice, invece di errori o eccezioni.

### 2.1 Le parole del linguaggio (SL7)

**Oggi.** Il linguaggio aveva 108 parole (100 dopo SL15 e SL29, che la tabella conta già), più 12 nomi di insiemi predefiniti (`vowels`,
`consonants`, `letters`, `digits`, `symbols`, `spaces` e le loro versioni `…Ext`).

| gruppo | quante | le parole |
|---|---:|---|
| logica e condizioni, come in SQL | 16 | `and or not in like matches case when then else end where distinct union true false` |
| sorgenti e composizione | 18 | `range dates file text cross permute floating pick from with replacement sep at tail directions both renders raw` |
| funzioni sulle stringhe | 28 | `uppercase lowercase capitalize swapcase deaccent trim reverse rotate leet md5 sha1 sha256 sha512 interleave pad remove swap change insert replace repeat mirror double substring left right only all` |
| partizioni | 4 | `classes units extract drop` |
| misure nelle condizioni | 9 | `len bytes idx n pos seg spos sn nseg` |
| funzioni dei pick | 18 | `count sum min max groups values run disjoint first last adjacent ascending descending pattern per circular segment strict` |
| funzioni numeriche | 2 | `abs sqrt` |
| argomenti di `text(…)` | 5 | `max_words views flow flow_accents exact` |

**Le proposte per ridurle**, che sono le voci di § 2.3 e § 2.4 viste dal lato delle parole:

| | che cosa | parole in meno | si perde |
|---|---|---:|---|
| **fatte** | cinque funzioni che sono un'altra scrittura (SL15): `mod power sign greatest least` | 5 | niente |
| | `boundaries any words` (SL29): i confini di parola li dà già `max_words` | 3 | niente |
| **raccomandate** | le partizioni (SL17): `classes units extract drop` | 4 | le modifiche che dipendono dal posto |
| | `disjoint` (SL18) | 1 | la scrittura corta per tre o più condizioni |
| **solo se non le usi** | i segmenti dei pick: `seg spos sn nseg segment` | 5 | le condizioni dentro i gruppi di un pick tagliato da `sep … at` |
| | le viste di `text`: `views flow flow_accents exact` | 4 | il testo in minuscolo senza punteggiatura (si prepara prima il file) |
| | `pattern` (SL26), `directions both` (SL14), `mirror double interleave` | 6 | poco |

Con le voci fatte le parole sono scese da 108 a 100; con le raccomandate scendono a 95, con la terza fascia fino a 80. I 12 nomi predefiniti
scendono a 6 se vanno via i `…Ext` (SL28).
`tail` resta (SL13), e restano `groups`, `values`, `run`, `circular`: le loro forme lunghe sono troppo lunghe (SL18).

**Raccomando:** le prime due fasce; la terza voce per voce, secondo che cosa usi.

### 2.2 Dove lo stesso testo ha due significati

#### SL1 · I doppioni: quando due stringhe uguali contano una volta sola

- **Che cos'è.** «Fondere» vuol dire tenere una sola copia di due stringhe uguali. Una candidata fusa si prova una volta, una non fusa due.
- **Oggi.** Dipende da dove sta l'insieme, cioè dalla memoria libera e dalla grandezza dei file:
  ```
  [a] {ab, AB} lowercase
  ```
  - in memoria dà `ab | AB`: `ab` e `lowercase` di `AB` sono uguali, e si fondono;
  - generato al volo, quando la memoria non basta, dà `ab | AB | ab`.

  La stessa doppia regola c'è in altri tre posti:
  - **una lista:** `{a, b, a}` come insieme ha 2 elementi (`a | b`); come pool di un pick ha 3 oggetti (`pick 2` dà `aa | ab | ba`);
  - **un `cross`:** con `[a] {x, xx}`, `[c] cross(a, a)` come candidata dà `xxx` due volte, come insieme usato da un altro una volta sola;
  - **un file:** se è letto in memoria le righe uguali contano una volta, se è letto come flusso tutte.
- **Il problema.**
  - **Il risultato dipende dalla macchina:** lo stesso file dà un numero diverso di candidate su due PC, o sullo stesso PC con più o meno memoria libera.
  - **Le regole da conoscere sono quattro.**
  - **La fusione costa:** in memoria serve una tabella dei doppioni, 52 byte per elemento, costruita su un core solo (EF2).
- **La proposta.**
  - **Una regola sola:** non si fonde mai fra elementi diversi. Si fondono solo le varianti di uno stesso elemento: `lowercase` di `ab` è `ab`, e non
    dà un secondo `ab`.
  - **Chi vuole ogni stringa una volta lo scrive:** `distinct` diventa un passo come le funzioni (`{ab, AB} lowercase distinct`). Il passo funziona
    solo in memoria.
  - **Con la regola nuova gli esempi danno:**
    - `{ab, AB} lowercase` dà `ab | AB | ab` sempre;
    - `{a, b, a}` dà `a | b | a` anche come insieme;
    - il `cross` dà `xxx` due volte sempre.
- **Che cosa si perde.** La fusione automatica fra elementi diversi. Alcune candidate si provano due volte: costa tempo, non toglie niente. La quota è
  di solito piccola (0,04% su un `cross` di 3 × 200 parole), ed è grande solo con liste che si ripetono, come `{Anna, anna} lowercase`: lì si scrive
  `distinct`.
- **Il codice.** La tabella dei doppioni resta solo per `distinct`. Un insieme usato come pezzo non ha più motivo di essere costruito in memoria prima
  di cominciare (EF2).
- **Raccomando:** sì.
- **Misura (2026-12-20): rallenta.** Con 4000 nomi scritti in modi diversi (`anna12`, `Anna12`, `ANNA12`) e `lowercase uppercase capitalize`, oggi
  in memoria le candidate sono 2931; senza fusione fra elementi diversi sono 6684, cioè 2,3 volte i tentativi. La generazione diventa più veloce, ma
  in una ricerca il costo sta nel provare ogni candidata. Con questa condizione SL1 così non si fa.
- **Un'alternativa per il problema vero**, cioè che il risultato dipende dalla memoria libera: tenere la fusione in memoria come oggi, ma decidere
  «in memoria o al volo» con un limite fisso invece dell'80% della memoria libera. Per esempio 4 GB, salvo `--ram-budget`. Così lo stesso file dà le
  stesse candidate su ogni macchina, con le impostazioni predefinite. Non rallenta e non tocca il linguaggio; da decidere.
- **Che cosa penso sia meglio: lasciare SL1 com'è.**
  - **La fusione conviene:** in memoria costa poco, e risparmia tentativi, che in una ricerca sono la parte cara.
  - **Il risultato che dipende dalla memoria tocca solo due casi, e tutti e due hanno già la loro soluzione:**
    - **più macchine che si dividono il lavoro:** si dà a tutte lo stesso `--ram-budget`, come dice la guida;
    - **una ripresa:** il piano della memoria è salvato, e la ripresa fa le stesse scelte.
  - **Il limite fisso** risolverebbe solo il caso di chi confronta i conteggi su due PC, e su un PC con poca memoria libera potrebbe finirla. Non ne
    vale la pena.

#### SL2 · Un `cross` si comporta allo stesso modo ovunque (deciso)

- **Che cos'è.** Un `cross` può avere due ruoli:
  - **è la candidata**, se nessun altro insieme lo usa: i suoi componenti diventano i pezzi delle candidate, e il modulo compone ogni candidata senza
    mai costruire l'insieme;
  - **è un insieme**, se un altro insieme lo usa (per esempio `[d] cross(c, {.com})`): il modulo ne costruisce le stringhe.

  La guida dice che è «lo stesso insieme ovunque».
- **Oggi.** Restano cinque differenze; BG1 e BG4 ne hanno già tolte due.
  1. **I doppioni** (SL1): `cross(a, a)` con `{x, xx}` dà `xxx` due volte come candidata, una come insieme.
  2. **La colonna di un componente `floating`:** con `[c] cross(a, floating(b))` e la riga `where b = "y"`, come candidata dà `yx | xy`; come insieme è
     un errore, «'b' is floating: it cannot be a column».
  3. **Una condizione sulla colonna e sul testo intero, con funzioni:** con `[c] cross(a, b) uppercase` e la riga `where a = "x" or len > 3`, come
     candidata dà `x1 | X1`; come insieme è un errore, «with functions in the header, a condition that names the column 'a' cannot also talk about the
     whole text».
  4. **Le parole `sep` e `tail`:** solo nelle condizioni della candidata sono il separatore e la coda (SL13).
  5. **Il motore che lo monta:** `cross(a, b, a?)` è composto pezzo per pezzo come candidata, `cross(a, b, a?, a?)` è costruito in memoria come
     insieme. Lo stesso testo può avere velocità e memoria molto diverse.
- **Il problema.** Chi sposta un `cross` da candidata a insieme (per esempio per aggiungere `.com` dopo) si aspetta lo stesso comportamento, e invece
  trova errori o risultati diversi.
- **La proposta.** Un comportamento solo, scritto in una tabella della guida:
  - per le differenze 2, 3 e 4 si prende quello della candidata, che è il più permissivo;
  - per la 1 vale SL1;
  - per la 5 un motore solo (CD1).
- **Il codice.** È la premessa di CD1, che toglie da 350 a 450 istruzioni.
- **Raccomando:** sì.
- **2026-12-21: va fatta con CD1.** Le differenze 2, 3 e 4 chiedono che un `cross` usato da un altro insieme sappia, per ogni elemento, da quale
  componente viene ogni pezzo, anche dopo le funzioni e con i componenti `floating`. Il compositore della candidata lo sa già; il motore degli
  insiemi no. Insegnarlo al motore degli insiemi vuol dire scrivere codice che CD1 poi toglie. L'ho provato per la più semplice, la 4: ammettere
  `sep` nelle condizioni di un insieme non basta, perché il motore degli insiemi dà un risultato sbagliato. Con `[c] cross(a, b)`, `sep {"", "-"}`
  e `where sep = "-" or a = "x"`, mancano `y-1` e `y-2`.

#### SL3 · Quando vale la riga `where`

- **Che cos'è.** Sotto la dichiarazione di un insieme si possono scrivere righe `where CONDIZIONE`.
- **Oggi.** Sotto un insieme o un `cross` la riga vale **dopo** le funzioni dell'intestazione; sotto un pick vale **prima**:
  ```
  [p] {ab, ac}
  [w] p uppercase          # con la riga:  where like "A%"   →  AB | AC
  [w] pick 1 from p uppercase   # con la stessa riga  →  niente
  ```
  Nel secondo caso la riga guarda `ab` e `ac`, prima di `uppercase`, e nessuno dei due comincia con `A`.
- **Perché raccomando sì.**
  - **Una regola sola da ricordare:** «le righe sotto un'intestazione guardano quello che l'intestazione ha prodotto».
  - **Le condizioni sugli oggetti non cambiano:** quelle con `count`, `sum` e le altre funzioni dei pick riguardano gli oggetti, e restano dove
    sono. Si sposta solo la parte che guarda la stringa intera (`len`, `like`, `matches` senza `count`).
  - **Il «prima» si scrive già:** con `where(…)` nell'intestazione, prima della funzione (`pick 1 from p where(like "a%") uppercase`).
- **Che cosa si perde.** Niente. Cambiano in silenzio i file che hanno un pick con funzioni e una riga sul testo: lo strumento di conversione li riscrive.
- **La tua domanda: «se volessi la funzione dopo il pick, lo posso fare con le parentesi?».** Sì, e non servono nemmeno le parentesi. Il punto in cui
  scrivi `where(…)` nell'intestazione decide se la condizione guarda la stringa prima o dopo la funzione (verificato, con `[p] {ab, ac, bc}`):
  - `[w] pick 1 from p where(like "a%") uppercase`: prima filtra, poi la funzione: `ab | ac | AB | AC`;
  - `[w] pick 1 from p uppercase where(like "A%")`: prima la funzione, poi filtra: `AB | AC`;
  - con le parentesi è lo stesso: `[w] (pick 1 from p where like "a%") uppercase` dà `ab | ac | AB | AC`.

  Le condizioni sugli oggetti (`count`, `sum`…) guardano sempre gli oggetti scelti, qualunque funzione venga dopo. SL3 cambia solo la riga `where`
  scritta sotto il pick: oggi guarda la stringa prima delle funzioni, con SL3 dopo, come sotto ogni altro insieme.
- **E `(pick 1 from p) uppercase`?** (la tua domanda del 2026-12-21; verificato con `[p] {ab, ac, bc}`)
  - **da sola** dà `ab | ac | bc | AB | AC | BC`: i pick, poi `uppercase` aggiunge le maiuscole;
  - **con la riga `where like "a%"`** dà `ab | ac`: tra parentesi `w` non è più un pick ma un insieme come gli altri, e la riga vale **dopo** le
    funzioni. Senza parentesi la stessa riga dà `ab | ac | AB | AC`, perché vale prima. Lo stesso testo cambia significato solo per le parentesi: è
    l'incoerenza che SL3 toglie;
  - **con `sep {-}` sotto** è un errore di sintassi: le righe del pick (`sep`) non si possono più scrivere, perché `w` non è un pick;
  - **con `where count(in {ab}) = 1`** dà `abac | abbc | acab | bcab`. Qui `count` non conta più gli oggetti scelti ma i pezzi del testo, cioè le
    volte in cui `ab` compare nella stringa. È un'altra trappola dello stesso tipo: con le parentesi, `count` cambia significato.
- **Il codice.** Da 100 a 150 istruzioni in meno, perché oggi i due momenti sono due percorsi diversi.
- **Raccomando:** sì.

#### SL4 · Un numero solo nelle funzioni (deciso: sì, purché non porti incoerenze)

- **Oggi.** Un numero solo vuol dire due cose diverse:
  - **un massimo** per le sette funzioni che fanno modifiche: `remove(2)` toglie da 0 a 2 caratteri (lo stesso `swap`, `change`, `insert`, `leet`,
    `swapcase`, `replace`);
  - **una misura esatta** per le altre: `substring(2)` dà le sottostringhe di esattamente 2 caratteri (lo stesso `left`, `right`, `repeat`, `rotate`,
    `pick 2`).
- **La proposta.** Un numero solo è sempre esatto, e un intervallo si scrive `(min, max)`. La stringa di partenza resta, come sempre, finché non scrivi
  `only`. Così `remove(2)` dà la parola e le parole con esattamente 2 caratteri tolti.
- **Ho cercato le incoerenze.** Ne restano due, e le correggerei nello stesso passo:
  1. **Le funzioni scritte senza numero.** Oggi:
     - `leet` dà tutte le combinazioni: ogni lettera sostituita oppure no;
     - `swapcase` dà una sola variante, con tutte le lettere cambiate;
     - `replace({…})` dà una sola variante, con tutte le occorrenze sostituite.

     Per essere coerenti, senza numero vuol dire «tutto in una volta» anche per `leet` (`sale` → `54l3`). Le combinazioni si scrivono
     `leet(0, all)`, come per `replace(0, all, …)`.
  2. **`all`.** Oggi `remove(all)` vuol dire «quanti se ne vuole». Con la regola nuova `all` è solo il massimo di un intervallo: `remove(0, all)`.
- **Il prezzo.** Un file vecchio con `remove(2)` darebbe meno candidate **senza nessun errore**. Lo strumento di conversione deve riscrivere ogni
  numero solo delle sette funzioni come `(0, K)`, e `leet` senza numero come `leet(0, all)`. È una riscrittura meccanica.
- **Il codice.** Cadono le eccezioni per funzione: `insert` al più 8 e senza `all`, i tre campi di `swap`. Circa 80 istruzioni.
- **La parola `all`** (la tua domanda del 2026-12-20).
  - **Dove compare.** Solo come massimo dei conteggi: delle sette funzioni di modifica e di `substring`, più `rotate(all)` (tutte le rotazioni) e
    `count(in C) = all` dentro `extract`/`drop`. Non è usata altrove.
  - **Se ne può fare a meno.** Il codice tratta già `all` come «un massimo enorme», che ogni funzione taglia al suo limite naturale: la lunghezza
    della parola, il numero delle lettere da cambiare, le occorrenze. Quindi `remove(0, 1000)` fa esattamente quello che fa oggi `remove(0, all)`, e
    lo stesso vale per `substring(1, 1000)` e per `rotate(1, 1000)`.
  - **Il codice.** Spariscono una parola e tre rami di lettura; non serve niente di nuovo.
  - **Inefficienze:** nessuna, purché ogni funzione tagli l'intervallo prima di cominciare. Va controllato solo `rotate(1, 1000)`, che deve fermarsi
    alla lunghezza meno uno: le rotazioni oltre sono le stesse. `insert` resta a 8 al più, perché non ha un limite naturale (si può inserire senza
    fine).
  - **Raccomando:** togliere `all` insieme a SL4.
- **Raccomando:** sì, con le due correzioni e la conversione.

#### SL5 · I numeri fuori campo

- **Che cos'è.** Un numero di una funzione si può scrivere (`left(2)`) o calcolare sull'elemento (`left(len - 2)`).
- **Oggi.** Quando il numero esce da quello che la funzione accetta, i risultati possibili sono quattro, secondo come è scritto e quale funzione è:
  - **scritto:** `left(0)` è un errore, «the length must be >= 1»;
  - **calcolato a 0:** dà il testo vuoto (`[a] {ab, abc} left(len - 2) only` dà `"" | a`);
  - **calcolato fuori campo per `rotate`, `pad`, `interleave`:** la stringa resta com'è, anche con `only` (`[a] {a, abcd} rotate(len / 2) only` dà
    `a | cdab`);
  - **calcolato sotto 1 per un numero di modifiche:** la stringa resta (`[a] {ab, abcd} remove(len - 3) only` dà `ab` e le parole di `abcd`);
  - **calcolato sotto 1 per `substring`:** non dà niente, e con `only` l'elemento sparisce (`[a] {ab, abcd} substring(len - 3) only` dà
    `a | b | c | d`).

  In più un numero scritto oltre 10^12 è un errore, un calcolo con soli numeri oltre 10^15 è un errore, e un calcolo sull'elemento oltre 10^15 si ferma
  a 10^15.
- **Il problema.** Ci sono quattro risultati e tre limiti da ricordare, e ognuno è un ramo del codice.
- **La proposta**, nello spirito che preferisci: ogni funzione ha un valore naturale per ogni numero, lo stesso se il numero è scritto o calcolato.
  - `left(0)`, `right(0)`, `substring(0)` e `repeat(0)` danno il testo vuoto;
  - `repeat(1)` dà la parola;
  - `rotate(0)` e `rotate(n)` con n multiplo della lunghezza danno la parola;
  - un numero di modifiche 0 dà la parola;
  - `pad` corto lascia la parola;
  - un numero negativo vale come 0.

  Nessun errore e nessun caso speciale; `only` fa quello che fa sempre. Un solo limite numerico, 10^15, oltre il quale il calcolo si ferma. La
  divisione per zero resta com'è, per tua decisione su BG9d.
- **Che cosa si perde.** L'errore su `left(0)` scritto a mano, che serviva solo a segnalare un probabile sbaglio.
- **Il codice.** Spariscono i controlli di campo e i rami dei quattro casi (`fx_resolve` e i controlli dell'intestazione): alcune decine di istruzioni.
- **Raccomando:** sì.

#### SL6 · Una colonna di numeri in un pick

- **Che cos'è.** In un pick da un `cross` (`pick 1 from cross(value, suit)`) ogni oggetto ha le sue colonne, cioè `value` e `suit`.
- **Oggi.** Una colonna confrontata con un numero è letta in due modi, secondo il posto. Con `[v] {10, 9, 11, 2}` e `[s] {x}`:
  - **sotto un `cross`**, `where v >= 10` dà `10x | 11x`: confronta i numeri;
  - **dentro un pick**, `count(v >= 10) = 1` dà `10x | 9x | 11x | 2x`: segue l'**ordine dell'insieme**, e «>= 10» vuol dire «10 o un valore scritto
    dopo», cioè tutti e quattro;
  - **dentro un pick**, `sum(v) = 3` dà `11x`: `sum` somma i **posti** nell'insieme, e 11 è il terzo.
- **Il problema.** Lo stesso testo ha due significati. Il caso di `sum` è insidioso: su un mazzo con valori numerici `sum(value) <= 21` somma i posti
  delle carte, non i loro valori, e nessuno lo dice.
- **La proposta.** Una regola sola, ovunque:
  - **con un numero, o in un calcolo** (`sum`, `+`), una colonna è il suo numero, come sotto un `cross`; un valore che non è un numero rende il
    confronto falso e nella somma vale 0;
  - **con un testo tra virgolette** segue l'ordine dell'insieme: `value >= "J"` vuol dire «J o una carta scritta dopo».
- **Che cosa si perde.** Niente. Cambia il significato di `value >= 10` nei pick: oggi è «10 o una carta più alta», domani «un numero da 10 in su»
  (per J, Q, K, A è falso). Lo strumento di conversione riscrive i confronti dei pick con un numero come confronti con un testo (`value >= "10"`), così i
  file vecchi danno le stesse candidate.
- **Raccomando:** sì.

#### SL7 · Le parole

È la tabella di § 2.1.

#### SL8 · Maiuscole e minuscole nei nomi (deciso: resta com'è)

I nomi e le parole non distinguono maiuscole e minuscole, come in SQL; gli elementi sì.

#### SL9 · Dove finisce un insieme dopo `in` (deciso: sempre tra parentesi)

- **Oggi.** Dopo `in` l'insieme si prende anche quello che segue: `where in a where len > 1 or len = 1` è letto `in (a where(len > 1 or len = 1))`. La
  guida stessa lo chiama «la trappola».
- **Decisione.** Dopo `in` l'insieme va tra parentesi: `in (a union b)`, `in (a uppercase)`.
- **Una domanda.** L'ambiguità c'è solo quando l'insieme è fatto di più parole. Un nome solo o una lista tra graffe sono già chiusi: `in vowels`,
  `in {a, e}`.
  - Se le parentesi servono **sempre**, quelle forme diventano `in (vowels)` e `in ({a, e})`, e si riscrivono centinaia di esempi.
  - **Raccomando:** parentesi obbligatorie quando l'insieme non è un nome solo o una lista.
- **Collegate, stessa idea:**
  - nell'intestazione solo `where(…)` con le parentesi; la forma senza parentesi resta alle righe sotto;
  - niente trattino nei nomi senza parentesi quadre: `[bad-words]`. Oggi `in a-b` è l'insieme `a-b`, mentre `in a - b` è una sottrazione.

  **Raccomando:** sì a tutte e due.

#### SL10 · Quattro piccole regole da uniformare

1. **`range` e `dates`.** `range` si può scrivere in una lista (`{range(1, 3), x}`), `dates` no (è un errore di sintassi). `range` ha un tetto di 10^6
   elementi in una lista e di 5·10^7 nell'intestazione. Proposta: `dates` anche in una lista, e un tetto solo.
2. **`trim`.** Toglie solo lo spazio, mentre l'insieme `spaces` è spazio e tab. Proposta: `trim` toglie quello che sta in `spaces`.
3. **`count(*)`.** Esiste solo con `per`: `where count(*) = 2` è un errore. Proposta: `count(*)` è il numero degli oggetti, ovunque, come `n`.
4. **`n` in un'alternativa.** `where n = 2 and len > 2` è lecito, `where n = 2 or len = 1` è un errore, «a condition on n can name nothing else».
   Proposta: `n` è un numero come gli altri, in ogni condizione.

Ho tolto due voci dell'elenco di prima:
- `sep {}` contro `tail {}`: tutti e due sono la conseguenza naturale di un prodotto con un insieme vuoto, e `tail` va via con SL13;
- `pick 2 from a union b`: si risolve con le parentesi.

**Raccomando:** sì a tutte e quattro.

### 2.3 Due scritture per la stessa cosa

#### SL11 · La candidata: scritta o implicita

- **Oggi.** Le candidate si possono dire in due modi:
  - **implicito:** gli insiemi che nessuno usa si concatenano nell'ordine del file. `[name] {anna}` e `[year] ? {1990}` danno `anna | anna1990`, e il
    `?` sulla dichiarazione rende opzionale il pezzo;
  - **scritto:** un `cross` che nessuno usa, `[candidate] cross(name, year?)`, con le sue righe `sep`, `where` e le altre.
- **Il problema.** Il modo implicito porta con sé quattro regole che servono solo a lui:
  - il `?` sulla dichiarazione;
  - «un ingrediente non può essere opzionale»;
  - «per usare una lista come ingrediente e come pezzo scrivi una copia»;
  - l'ordine delle dichiarazioni, che conta solo lì.
- **La proposta**, senza errori nuovi: le candidate sono gli elementi dell'**ultimo insieme del file**. Di solito è il `cross` della candidata, come
  nel tuo file. Gli altri insiemi sono ingredienti, oppure non usati, e allora c'è una nota. Il `?` resta solo dove c'è già nel `cross`.
- **Che cosa si perde.** I file brevi senza la riga del `cross`: si aggiunge `[candidate] cross(name, year?)`.
- **Il codice.** Circa 60 istruzioni e quattro regole in meno.
- **Raccomando:** sì.

#### SL12 · L'ordine dell'intestazione

- **Oggi.** La sorgente può stare ovunque fra le funzioni: `[w] lowercase uppercase {ab}` è uguale a `[w] {ab} lowercase uppercase`.
- **La proposta.** Prima la sorgente, poi le funzioni, nell'ordine in cui si applicano. Si legge da sinistra a destra come si calcola.
- **Che cosa si perde.** Niente. Il guadagno è anche nel lettore: una parola dopo la sorgente è sempre una funzione.
- **Raccomando:** sì.

#### SL13 · `tail` (deciso: resta)

`tail {!}` mette un testo dopo l'ultimo componente. Si potrebbe scrivere con un componente in più, ma resta: è una riga comoda.

#### SL14 · `directions both`

- **Oggi.** Prova anche l'ordine inverso dei componenti. Si potrebbe scrivere `cross(a, b) union cross(b, a)`, ma una union è costruita in memoria e
  per una candidata grande non va bene. Ha due casi particolari:
  - con un solo componente fisso l'inverso non si prova;
  - due casi rari danno apposta la stessa candidata due volte.
- **Raccomando:** tenerla, a meno che tu non la usi mai (2 parole e 35 istruzioni).

#### SL15 · Funzioni che sono un'altra scrittura (fatto il 2026-12-21)

Vanno via cinque funzioni, tutte verificate:

| funzione | si scrive già |
|---|---|
| `mod(x, y)` | `x % y` |
| `power(x, y)` | `x ^ y` |
| `greatest(x, y)`, `least(x, y)` | `case when x > y then x else y end` |
| `sign(x)` | `case when x > 0 then 1 when x < 0 then -1 else 0 end` |

Restano `abs`, `sqrt`, `first`, `last` e `adjacent`. Codice: circa 25 istruzioni e cinque parole in meno.

**Fatto.** Le cinque parole sono nomi sconosciuti (`unknown name 'mod'`). `%` e `^` restano operatori. La guida dice come si scrive il più
grande di due numeri, e le prove casuali dei pick scrivono queste funzioni nelle loro forme lunghe.

#### SL16 · Una virgoletta attaccata a una lettera

- **Oggi.** Una `"` subito dopo una lettera o una cifra non apre un testo: `{5"}` è il testo `5"`.
- **La proposta.** Una `"` apre sempre un testo, e il carattere si scrive `\"`. È un'eccezione in meno nel lessico.
- **Raccomando:** sì. È piccola: la terrei solo se scrivi spesso misure in pollici.

#### SL29 · I confini di parola di `text(…)` (fatto il 2026-12-21)

- **Oggi.** `boundaries = words` prende solo le sottostringhe che cominciano e finiscono a un confine di parola; `max_words = K` aggiunge «al più K
  parole» e implica `boundaries = words`; `boundaries = any` è il valore predefinito.
- **La proposta.** I confini di parola si chiedono con `max_words`, che accetta anche `all`. Via `boundaries`, `any`, `words`.
- **Raccomando:** sì.
- **Fatto.** `text(f.txt, max = 12, max_words = all)` è il vecchio `boundaries = words`; senza `max_words` si prendono tutte le sottostringhe. Le
  strutture costruite sono identiche a prima. Se SL4 toglie `all`, qui si scriverà un numero grande.

### 2.4 Pezzi interi: tenere, ridurre o togliere

#### SL17 · Le partizioni: `classes`, `units`, `extract`, `drop`

- **Che cosa sono.**
  - `classes(V = in vowels, …)` divide i caratteri di una parola in classi;
  - `extract(count(in V) = 2)` tiene 2 caratteri di quella classe e butta gli altri; `drop(…)` fa il contrario;
  - `units("-")` fa sì che i pezzi siano le parti separate da un testo invece dei caratteri.

  Esempio: `[s] classes(V = in vowels) drop(count(in V) = 1) only {palace}` dà `palac | palce | place`.
- **Si scrivono già in un altro modo**, nei casi comuni (verificati):
  - togliere una vocale: `{palace} replace(1, 1, {a => "", e => "", i => "", o => "", u => ""}) only` dà `palac | palce | place`;
  - toglierle tutte: `replace({a => "", …}) only` dà `plc`;
  - una finestra con certi conteggi: `substring(1, all) only where(count(in range(a, d)) = 2 and count(in range(e, i)) = 3)` funziona senza classi.
- **Che cosa si perde.**
  - le modifiche che dipendono dal posto: «senza vocali, tranne la prima lettera» (la ricetta § 10.6 della guida);
  - i pezzi separati da un testo, `units("-")`;
  - le classi «accanto a un'altra», `pos - 1 in B`.

  G1 (§ 2.6) le ridarebbe in forma generale.
- **Il codice.** Da 400 a 450 istruzioni in meno, quattro parole, due eccezioni (oggi `classes` vale per tutto l'insieme ovunque sia scritta, e
  `extract`/`drop` funzionano solo dopo `classes`), 230 righe della guida.
- **Raccomando:** sì.

#### SL18 · Le funzioni dei pick fatte per le mani di carte

- **Che cosa sono:** `groups`, `values`, `run`, `disjoint` e l'opzione `circular`. Rispondono a domande tipiche delle carte, come «due coppie» o
  «una scala».
- **Correggo quello che avevo scritto.** Avevo scritto che si scrivono già con le funzioni generali. È vero solo in parte: per `groups` e `values` la
  scrittura lunga esiste, ma va fatta valore per valore, e con un mazzo vero diventa enorme.
- **Le scritture lunghe**, verificate con mani di 5 carte da `A K Q` in quattro semi (per `run` e `disjoint`, `A K Q J 10` in due semi). Gli ultimi due
  numeri di ogni riga sono le mani con la funzione e con la scrittura lunga:

| oggi | la scrittura lunga | mani |
|---|---|---|
| `groups(value, 2) >= 1` (almeno una coppia) | `count(x, y, value(x) = value(y)) >= 1` | 220 = 220 |
| `groups(value, 2) >= 2` (due coppie, anche un poker) | `count(value = "A") >= 4 or count(value = "K") >= 4 or count(value = "Q") >= 4 or (count(value = "A") >= 2 and count(value = "K") >= 2) or (count(value = "A") >= 2 and count(value = "Q") >= 2) or (count(value = "K") >= 2 and count(value = "Q") >= 2)` | 600 = 600 |
| `values(value, 3) >= 1` (un tris) | `count(value = "A") >= 3 or count(value = "K") >= 3 or count(value = "Q") >= 3` | 360 = 360 |
| `values(value, 2) >= 2` (due coppie di valori diversi) | `(count(value = "A") >= 2 and count(value = "K") >= 2) or (count(value = "A") >= 2 and count(value = "Q") >= 2) or (count(value = "K") >= 2 and count(value = "Q") >= 2)` | 576 = 576 |
| `run(value, 3)` (tre valori consecutivi) | un `or` di tutte le finestre di tre valori: `(count(value = "A") >= 1 and count(value = "K") >= 1 and count(value = "Q") >= 1) or (count(value = "K") >= 1 and …) or …` | 178 = 178 |
| `run(value, 3, circular)` | come sopra, più le finestre che girano (`J 10 A`, `10 A K`) | 222 = 222 |
| `disjoint(P, Q)` | `count(P) >= 1 and count(Q) >= 1 and count(P or Q) >= 2` | 3 = 3 |
| `disjoint(P, Q, R)` | sette conteggi: ogni condizione `>= 1`, ogni coppia `or` `>= 2`, tutte e tre `>= 3` (il teorema di Hall) | 188 = 188 |

- **Attenzione alle scorciatoie sbagliate.** «Due coppie» non è `count(x, y, value(x) = value(y)) >= 2`: quella conta anche un tris, che fa tre
  coppie di carte. Dà 792 mani invece di 600.
- **Quanto diventano lunghe con un mazzo vero** (13 valori):
  - «un tris» sono 13 termini;
  - «due coppie di valori diversi» 78;
  - una scala di 5 sono 9 finestre da 5 termini (13 con `circular`).

  Il modulo le valuta anche più lentamente, perché non può tagliare le mani a metà come fa con `groups`, `values` e `run`.
- **Raccomando:**
  - tenere `groups`, `values`, `run` e `circular`: dicono in una parola quello che altrimenti chiede decine di termini;
  - togliere solo `disjoint`, a meno che tu non lo usi con tre o più condizioni.
- **Due eccezioni da togliere comunque:**
  - le colonne esistono solo se il `cross` è scritto dentro il pick (G2);
  - una condizione sul pick e una sul testo intero stanno nella stessa riga solo unite da `and`.

#### SL19 · `text(…)` (deciso: resta)

- **Che cos'è.** `text(FILE, max = N)` dà tutte le sottostringhe **diverse** di un testo, fino a N caratteri.
- **Oggi.** Per dare ogni sottostringa una volta il modulo costruisce un indice ordinato del testo, circa 5 byte per carattere per ogni vista: un testo
  da 1 GB chiede circa 5 GB. Se l'indice non entra in memoria passa da solo a un secondo modo: legge il testo in ordine, senza indice, e la stessa
  sottostringa esce tante volte quante compare. Con il testo `abab abab`, `max = 3`, `min = 2` dà 4 candidate col primo modo e 13 col secondo.
- **Correggo quello che avevo scritto.** Avevo scritto che togliere il secondo modo non faceva perdere niente: è sbagliato. Si perderebbero i testi il
  cui indice non entra in memoria, cioè i testi più grandi di circa un quinto della RAM.
- **Il problema vero** è un altro: il modo lo sceglie la memoria libera, quindi lo stesso file dà candidate diverse su macchine diverse (come SL1).
- **La proposta.** I due modi restano, ma lo sceglie il file:
  - **senza nulla:** ogni sottostringa una volta, con l'indice; se l'indice non entra in memoria è un errore che dice come chiedere l'altro modo;
  - **con `distinct = false`:** il testo in ordine, senza indice, di qualunque grandezza, con le ripetizioni.

  Due parole che esistono già, nessuna nuova.
- **Raccomando:** sì.

#### SL20 · La union letta parte dopo parte

- **Che cos'è.** Una union di file grandi, per esempio `[w] file(a.txt) union file(b.txt)` come pezzo della candidata, si legge un file dopo l'altro
  come flusso: è un posto della candidata con le parole di tutti e due i file.
- **Oggi.** Ha regole sue: al più 8 livelli e 64 parti, niente `idx`, niente `distinct`. Costa da 250 a 350 istruzioni.
- **La proposta.** Una union è sempre in memoria; i file grandi si uniscono prima in un file solo (`cat a.txt b.txt > ab.txt`).
- **Raccomando:** toglierla solo se non la usi.

#### SL21 · `matches` (deciso: resta)

#### SL22 · I numeri calcolati sull'elemento

`left(len / 2)`, `pad(len + 2, 0)`. **Raccomando:** tenerli, con la regola unica di SL5.

#### SL23 · La stima del conteggio dei pick

- **Che cos'è.** Quando un pick dà troppe stringhe per contarle, il modulo le stima a campione (451 istruzioni). La stima serve a tre cose: la
  percentuale, il tempo che manca e la scelta fra memoria e generazione al volo. Non cambia le candidate.
- **L'alternativa.** Contare esatto fino a un tetto di lavoro, oltre dire «più di N», e misurare l'avanzamento sulle unità di lavoro. Da 250 a 350
  istruzioni in meno.
- **Raccomando:** tenerla per ora: l'errore che dichiara è appena stato tarato.

#### SL24 · Il segno `!`

Spegne un insieme senza cancellarlo; BG5 l'ha corretto. **Raccomando:** tenerlo.

#### SL25 · `[@renders]` (deciso: resta)

#### SL26 · `pattern(…)`

- **Che cos'è.** Descrive la forma della sequenza degli oggetti di un pick, come un'espressione regolare: `pattern(B+ R*)` vuol dire «uno o più B, poi
  solo R» (202 istruzioni).
- **Si scrive già**, per le forme semplici, con le coppie: `count(pos = 1 and in {B}) >= 1 and count(x, y, pos(y) = pos(x) + 1 and x = "R" and y = "B")
  = 0` (verificato). Le forme con ripetizioni contate (`{2}`, `{1,2}`) invece non si scrivono altrimenti.
- **Raccomando:** toglierla solo se non la usi.

#### SL27 · `idx` sugli insiemi

- **Che cos'è.** `where(idx = 1)` guarda il posto dell'elemento nella sua lista. Vale solo in un `where` scritto prima delle funzioni, e non su file,
  testi e union lette a parti. Lo stesso si ottiene scrivendo due insiemi.
- **La proposta.** Via `idx` dagli insiemi; resta nei pick, dove è il posto dell'oggetto nel pool.
- **Raccomando:** sì.

#### SL28 · Gli insiemi predefiniti `…Ext`

- **Che cosa sono.** `vowelsExt`, `consonantsExt`, `lettersExt`, `digitsExt`, `symbolsExt`, `spacesExt` sono le versioni per tutte le scritture del mondo
  (`à`, `ж`, `日`…). Usano tabelle Unicode da 48 KB, che servono anche a `text`.
- **Raccomando:** toglierli solo se non li usi. Le lettere accentate che servono si scrivono in una lista.

### 2.5 In breve: che cosa togliere del tutto

| | che cosa | istruzioni in meno | si perde |
|---|---|---:|---|
| **fatto** | cinque funzioni che sono un'altra scrittura (SL15), `boundaries` (SL29) | 40 | niente |
| **toglierei** | le partizioni (SL17) | 400…450 | le modifiche che dipendono dal posto, `units` |
| | `disjoint` (SL18), `idx` sugli insiemi (SL27) | 40 | la scrittura corta di `disjoint` con tre o più condizioni |
| **solo se non li usi** | la union letta parte dopo parte (SL20) | 250…350 | più file grandi in un posto, senza unirli prima |
| | `pattern` (SL26) | 200 | le forme con ripetizioni contate |
| | gli insiemi `…Ext` (SL28), `directions both` (SL14) | 100 | poco |
| **non toglierei** | `groups`, `values`, `run` (SL18), `tail` (SL13, deciso) | — | le forme lunghe sono troppo lunghe; `tail` è comoda |
| | `leet`, `mirror`, `double`, `trim`, `pad`, `interleave`, `rotate`, `repeat`, `permute` | da 4 a 13 l'una | — |
| | `dates`, `case`, `matches`, `floating`, `sep … at`, gli hash, `[@renders]`, `text` | — | sono generali, o li usi |

Le prime due fasce valgono da 480 a 530 istruzioni e 13 parole; con la terza si arriva a circa 1 100 istruzioni.

### 2.6 Verso funzioni più generali

Sono idee da valutare dopo le decisioni sopra; nessuna è stimata nel codice.

**G1 · Le funzioni di modifica con una condizione sui caratteri**
- **Oggi.** `remove`, `change`, `insert`, `swapcase` scelgono le posizioni fra tutte. Per scegliere «solo le vocali» o «non la prima lettera» servono
  le partizioni (SL17).
- **La proposta.** Un argomento in più, una condizione sul carattere, con le parole che esistono già (`in`, `pos`, `n`):
  - `remove(1, in vowels)`: tolta una vocale;
  - `remove(0, all, in vowels and pos > 1) only`: la parola senza vocali tranne la prima lettera, la ricetta § 10.6 oggi fatta con `classes` e `drop`;
  - `change(1, {0}, pos > 1)`: un carattere cambiato in `0`, mai il primo;
  - `swapcase(1, pos = 1)`: la prima lettera cambiata di caso.
- **Perché.** Una regola sola, «quali caratteri», al posto di quattro funzioni e due eccezioni. Le funzioni di modifica scorrono già le posizioni, e la
  condizione si valuta con lo stesso codice di `count(P)`.
- **Raccomando:** sì, insieme a SL17. Si toglie un meccanismo speciale e se ne generalizza uno che c'è già.

**G2 · Un `cross` con un nome tiene le sue colonne anche come pool**
- **Oggi.** Con `[deck] cross(value, suit)`, `pick 2 from deck` vede solo le stringhe (`Ah`, `Kd`…), e `count(value = "K")` è un errore. Le colonne ci
  sono solo se il `cross` è scritto dentro il pick: `pick 2 from cross(value, suit)`.
- **La proposta.** Le colonne di un `cross` sono sue ovunque: `pick 2 from deck` le ha.
- **Raccomando:** sì. Toglie un'eccezione, e il mazzo si dichiara una volta e si usa in più pick.

**G3 · `distinct` come passo**
- È la parte «chi la vuole la scrive» di SL1: `{…} lowercase distinct` toglie i doppioni a quel punto della catena.
- Con SL19 la stessa parola sceglie il modo di `text` (`distinct = false`).

---

## 3. La velocità

**Il contesto.** Il modulo divide il lavoro in **unità**: pezzi di candidate che i thread prendono uno alla volta. Ogni thread compone le sue
candidate e le consegna a blocchi. In memoria il ciclo principale costa 7,7 ns per candidata, e a 4 thread scala 4 volte (550 milioni di candidate al
secondo). È fatto bene e non va toccato. Le leve sotto sono i punti in cui il lavoro **non** arriva a quel ciclo, o ci arriva su un core solo.

Le misure sono state fatte su 4 core virtuali condivisi: i rapporti valgono, i tempi assoluti vanno rifatti su un PC vero.

**EF1 · Un file piccolo letto come flusso usa un core solo**
- **Che cos'è.** Un file letto come flusso (§ 2.4 della guida) è diviso in unità di almeno 1 MB. Un file più piccolo è un'unità sola, e un'unità la fa
  un thread solo.
- **Misura.** Un dizionario di 3000 parole (21 KB) per 4000 numeri, 12 milioni di candidate: 0,36 s con 1 thread e 0,33 s con 4. Le stesse candidate
  da due liste in memoria: 0,20 s e 0,055 s. Con l'unità minima portata a 1 KB: 3,7 volte più veloce a 4 thread, con le stesse candidate.
- **Proposta.** Tagliare le unità secondo le candidate che daranno, non secondo i byte del file.
- **Costo.** Una riga, più la firma del piano salvato (una ripresa con il piano vecchio riparte da capo). Non tocca il linguaggio.
- **Raccomando:** sì, subito. È la forma più comune, un dizionario piccolo per un insieme grande.

**EF2 · Un `cross` costruito in memoria prima di cominciare**
- **Che cos'è.** Un `cross` che entra in memoria è costruito tutto, su un core solo, prima di produrre la prima candidata. Serve a fondere i doppioni
  (SL1), e tiene 52 byte per elemento.
- **Misura.** `cross(a, b, c)` di 3 × 200 parole: 0,68 s di costruzione e 384 MB, per togliere lo 0,04% di doppioni. Generato al volo è 2,6 volte più
  veloce già a 2 thread, e il guadagno cresce con i core.
- **Proposta.** Con SL1 un `cross` che è solo un pezzo si genera sempre al volo.
- **Raccomando:** sì, dopo SL1.

**EF3 · La scrittura delle candidate, un byte alla volta**
- **Che cos'è.** Per scrivere una candidata (`--out`, `--list`) il modulo guarda ogni byte, per mettere gli escape ai caratteri di controllo. È il 65%
  delle istruzioni di `--out`.
- **Misura.** Due correzioni provate, a uscita identica: un controllo di 8 byte alla volta con una copia unica, −23% su `--out`; la scrittura senza il
  lucchetto di stdio, −44% su `--list`.
- **Raccomando:** sì, subito.

**EF4 · La lettura di un file come flusso**
- **Che cos'è.** Un file letto come flusso è letto un byte alla volta, e dopo ogni riga il modulo chiede al sistema la posizione nel file.
- **Misura.** 76 ns per riga, contro 7,7 ns per una candidata in memoria. La lettura è circa il 30%.
- **Proposta.** Leggere a blocchi e cercare la fine riga con `memchr`, contando la posizione invece di chiederla. Stima: da 2 a 3 volte sui file grandi.
- **Raccomando:** sì.

**EF5 · Una `malloc` per stringa**
- **Che cos'è.** Ogni elemento di un insieme in memoria è allocato a parte.
- **Misura.** Alla fine liberarli costa 1,3 s su un pick da 12 milioni di stringhe, il 20% del tempo a 4 thread. Una stringa di 10–14 byte ne occupa 78.
- **Proposta.** Gli elementi di un insieme in un blocco unico, con le lunghezze accanto: metà della memoria e la liberazione in un colpo.
- **Costo.** Grande: tocca ogni lettore.
- **Raccomando:** dopo le altre.

**EF6 · Le candidate a blocchi per il programma che usa il modulo**
- **Che cos'è.** Oggi un programma riceve le candidate in due modi:
  - una chiamata per candidata: 7,7 ns;
  - blocchi di righe di testo con gli escape, che deve rileggere: 17 ns.
- **Proposta.** Un terzo modo: un blocco binario con le candidate una dopo l'altra e le loro lunghezze, senza escape. Così il programma non le ricopia
  e le può calcolare a gruppi con le istruzioni vettoriali (per esempio gli hash).
- **Stima.** Dal 30 al 35% in meno dal lato del programma.
- **Raccomando:** sì. È un'aggiunta all'interfaccia: non cambia niente per chi usa la chiamata.

**EF7 · La stima dei pick, anche quando non serve**
- **Misura.** Per un pick di 193 386 stringhe, che sta di sicuro in memoria, la stima costa 0,66 s su 1,12 s.
- **Proposta.** Saltarla quando il numero massimo senza regole entra già in memoria: le stringhe si contano esatte mentre si raccolgono.
- **Raccomando:** sì, subito.

**EF8 · Un file letto come flusso come ultimo pezzo**
- **Che cos'è.** In `cross(parola?, file)` ogni candidata riscrive tutta la parte prima del file.
- **Misura.** 25 ns per candidata, contro 7,7.
- **Proposta.** Scrivere una volta la parte fissa e cambiare solo il resto. Stima: circa 2 volte su questa forma, che è comune.
- **Raccomando:** sì.

**EF9 · Le funzioni su un file letto come flusso**
- **Misura.** Ogni riga passa da tutta la macchina delle varianti (tabella dei doppioni compresa): circa 1000 istruzioni per un `capitalize`.
- **Proposta.** Un percorso diretto per le catene che danno una o due varianti per riga. Stima: da 1,3 a 2 volte.
- **Raccomando:** dopo SL1, che lo rende più semplice.

**EF10 · Le opzioni del compilatore**
- **Misura.** `-O3` e l'ottimizzazione guidata dal profilo (PGO) danno da 0 al 23% secondo il carico. `-march=native` e LTO non danno niente.
- **Proposta.** Un `make pgo` facoltativo che usa le misure di `tests/bench.py` come allenamento.
- **Raccomando:** sì, facoltativo.

**In `tests/bench.py`** ci sono due difetti:
- con `--data` relativo i casi con i file falliscono in silenzio;
- misura anche la lettura dell'uscita in Python: `product_list` risulta 2,0 s contro 0,76 s veri.

---

## 4. Meno codice senza toccare il linguaggio

Ogni voce dice che cosa comporta (il lavoro, i rischi, che cosa cambia per chi scrive i file) e che cosa si perde. Nessuna cambia come si scrive
un file.

**CD1 · Un solo motore per il `cross`**
- **Che cos'è.** Il motore è il codice che, da `cross(a, b, c)`, produce le stringhe «un elemento di `a`, poi uno di `b`, poi uno di `c`», con i
  separatori, le code e le condizioni.
- **Oggi.** I motori sono quattro, più la regola che sceglie fra i primi tre:

  | motore | quando lavora | istruzioni |
  |---|---|---:|
  | il compositore | il `cross` è la candidata | 456 |
  | l'insieme in memoria | un altro insieme usa il `cross`, e il `cross` entra in memoria | 162 |
  | l'insieme al volo | come sopra, ma il `cross` non entra in memoria | 74 |
  | la decodifica per la GPU | le candidate si provano sulla scheda video | 204 |
  | la regola che sceglie fra i primi tre | sempre, quando il file è letto | 140 |

  Il compositore è il più completo:
  - scarta un prefisso appena una condizione è già falsa;
  - sa da quale insieme viene ogni pezzo, quindi conosce le colonne, `sep`, `tail` e i componenti `floating`;
  - divide il lavoro fra i core e riprende da un punto salvato.

  I due motori degli insiemi sono nati prima e fanno meno.
- **Il problema.**
  - Le differenze 2, 3 e 4 di SL2 vengono da qui: lo stesso `cross` dà un risultato come candidata e un errore come insieme.
  - Una correzione va fatta in più posti: BG1 e BG4 erano proprio questo.
  - La velocità dipende dal motore scelto: un `cross` di 3 × 200 parole usato da un altro insieme costa 0,68 s e 384 MB su un core solo, prima della
    prima candidata (EF2).
- **La proposta.** Resta un motore solo, il compositore, che sa fare due cose:
  - percorrere tutte le combinazioni: per le candidate, come oggi, e per riempire un insieme in memoria;
  - dare la combinazione numero k: per un insieme al volo e per la GPU (le stesse tabelle per tutti e due).

  La regola che sceglie si riduce a una domanda: il `cross` è la candidata, o un insieme che un altro usa?
- **Che cosa comporta.**
  - **SL2 si risolve da sé.** Le colonne di un componente `floating`, le condizioni che mescolano una colonna e il testo intero, `sep` e `tail`
    valgono ovunque come nella candidata. Farlo prima, nel motore vecchio, vuol dire scrivere codice che CD1 poi toglie. L'ho provato per `sep`:
    ammettere la parola nelle condizioni di un insieme non basta, perché il motore vecchio dà un risultato sbagliato. Con `[c] cross(a, b)`,
    `sep {"", "-"}` e `where sep = "-" or a = "x"`, mancano `y-1` e `y-2`.
  - **EF2 viene con lo stesso lavoro:** un `cross` che è solo un pezzo si genera al volo, su tutti i core.
  - **Un nuovo `SG_MODEL`:** una ricerca salvata con la versione di prima riparte da capo.
  - **L'ordine può cambiare:** l'ordine degli elementi di un `cross` usato da un altro insieme, e con lui l'ordine delle candidate che lo usano. Gli
    elementi restano gli stessi.
  - **È il lavoro più grande e più rischioso dell'elenco,** perché tocca il cuore del modulo. Si verifica in tre modi:
    - il corpus di 7805 file, con le stesse candidate prima e dopo (ordine a parte);
    - le prove casuali;
    - le misure di velocità prima e dopo, sui file grandi.
- **Che cosa si perde.**
  - Nessuna funzione del linguaggio.
  - I doppioni restano come decidi per SL1: un insieme in memoria continua a fondere le stringhe uguali, perché è una proprietà dell'insieme, non
    del motore.
  - Dove serve l'insieme intero (il pool di un pick, `in c`), l'insieme resta in memoria: cambia solo chi lo costruisce.
- **La misura (2026-12-21).** Le stesse stringhe prodotte in due modi:
  - dal compositore, con il `cross` come candidata;
  - dal motore degli insiemi, con il `cross` usato da un altro insieme (`[z] cross(w)`, oppure `[d] cross(w, {.com})`).

  Le stringhe sono le stesse nelle due forme: l'ho verificato con un'impronta che non dipende dall'ordine. Le candidate vanno su `/dev/null`, e
  il tempo è il migliore di 2 prove (di 4 per le ultime due righe), su questa macchina con 4 core.

  | caso | stringhe | compositore, 1 / 4 core | motore degli insiemi, 1 / 4 core | memoria |
  |---|---:|---|---|---|
  | `cross(a, b, c)`, 3 × 200 parole | 8 000 000 | 0,17 / 0,19 s | 1,17 / 0,98 s | 14 / 387 MB |
  | con un componente opzionale e uno `floating` | 24 080 000 | 0,64 / 0,61 s | 3,48 / 2,97 s | 14 / 1 350 MB |
  | con tre separatori | 24 000 000 | 0,56 / 0,55 s | 4,18 / 3,40 s | 14 / 1 379 MB |
  | seguito da `.com` | 8 000 000 | 0,37 / 0,36 s | 1,38 / 0,96 s | 14 / 387 MB |
  | generato al volo (32 MB di memoria) | 8 000 000 | 0,25 / 0,20 s | 0,85 / 0,23 s | 14 / 14 MB |
  | con condizioni su una colonna e sul testo intero | 114 743 | 0,02 s | 0,02 s | 14 / 14 MB |
  | un `cross` di 30 × 30 seguito da un file di 20 000 righe | 18 000 000 | 0,65 / 0,69 s | 0,62 / 0,61 s | 14 / 14 MB |
  | lo stesso, con il file per primo | 18 000 000 | 0,34 / 0,34 s | 0,40 / 0,37 s | 14 / 14 MB |

  Che cosa dice:
  - il compositore non è mai più lento in modo apprezzabile. Nelle ultime due righe le forme si equivalgono: una volta vince l'una, una volta
    l'altra, di non più del 15%;
  - quando un `cross` grande è usato da un altro insieme, oggi costa da 3 a 7 volte il tempo e da 25 a 100 volte la memoria. È quello che CD1,
    insieme a EF2, toglie;
  - il rischio che temevo, un `cross` piccolo che con il compositore diventa più lento, non si vede.

  Restano da misurare la GPU, sulla tua macchina, e i file veri. Quando si fa CD1, queste forme vanno in `tests/bench.py` per il confronto prima e
  dopo.
- **Il codice.** Da 350 a 450 istruzioni in meno.
- **Raccomando:** sì. La misura toglie il rischio sulla velocità. Lo farei da solo, come passo suo, con le differenze 2, 3 e 4 di SL2 dentro.
- **2026-12-21: fatto in parte. Il codice non è sceso, e la stima sopra era sbagliata.**
  - **Che cosa è cambiato.**
    - Un `cross` costruito in memoria (usato da un altro insieme) lo compone il compositore della candidata, con il piano di quel `cross`. Il percorso in
      memoria del motore degli insiemi è tolto, con il suo taglio dei prefissi.
    - SL2: le differenze 2, 3 e 4 sono sparite. Una colonna `floating`, `sep` e `tail` valgono come nella candidata. Una riga `where` che legge una
      colonna e il testo dopo le funzioni è controllata dopo le funzioni, con i pezzi a disposizione. Un `cross` così si costruisce sempre in memoria:
      generato al volo le sue funzioni si applicherebbero più tardi.
    - Le colonne delle condizioni hanno numeri che non si spostano: `sep` è 0, `tail` è 1, l'insieme *s* è 2 + *s*. Questo ha corretto un bug che c'era
      già. Una lista `{p, q}` dentro un `cross` diventa un insieme nascosto mentre i `cross` si costruiscono, e i numeri delle colonne della
      candidata, fissati prima, finivano su un'altra colonna. Esempio: con `[c] cross(w, b)`, dove `w` contiene un `cross(a, {p, q})`, la riga
      `where sep = "-" or b = "1"` perdeva tutte le candidate `…-2`.
    - Nella candidata, limiti di lunghezza che nessuna stringa rispetta (`len >= 5 and len <= 3`, `len <= 0`) non danno più un errore: danno
      nessuna candidata, come sotto un `cross`. Lo ha trovato la prova nuova `tests/fuzz_cross.py`.
    - Con `sep … at`, quando tutte le giunture prendono il separatore di `at`, `sep` è `""`. Prima era il primo separatore delle righe `sep`, che
      nella stringa non c'era: con `sep {"-", "+"}` e `sep {/} at n = 2`, `x/1` passava `where sep = "-"` ma niente passava `where sep = "+"`. Lo ha
      trovato `tests/fuzz_cross.py` (al volo `sep` era già `""`).
    - `SG_MODEL` 10: una ricerca salvata con la versione di prima riparte da capo.
  - **Che cosa non è cambiato, e perché il codice non è sceso.** Dei cinque pezzi della tabella sopra ne ho sostituito uno solo, il più piccolo.
    - L'insieme in memoria era l'unico vero doppione del compositore: circa 65 righe con il suo taglio dei prefissi.
    - Per farlo comporre al compositore ne sono servite circa altrettante: lo scambio del piano, le colonne stabili, una copia nascosta per un
      insieme che è obbligatorio in un pezzo e opzionale in un altro, le condizioni miste di SL2. Saldo: 169 righe aggiunte, 137 tolte.
    - L'insieme al volo resta. Dà l'elemento numero k, e il compositore non sa farlo: percorre le combinazioni in ordine. Per toglierlo bisognerebbe
      che il compositore lavorasse con più piani insieme (oggi legge il piano dal contesto) e che un insieme al volo leggesse le unità di un secondo
      compositore. Tocca il ciclo più caldo del modulo per un risparmio stimato di 50–80 righe: non lo raccomando.
    - La decodifica per la GPU resta. Non è un motore dei `cross`: decodifica la candidata sulla scheda video. Averla messa nella tabella è stato un
      errore.
    - La regola che sceglie resta: decide ancora se il `cross` della candidata diventa i suoi pezzi o un insieme (per i doppioni).
  - **EF2 non è fatto.** Sulla GPU un pezzo generato al volo lo produce la CPU, elemento per elemento; un `cross` in memoria invece lo decodifica la
    scheda. Per alcune forme la GPU andrebbe molto più piano: va misurato sulla tua macchina prima di decidere.
  - **Verifiche.**
    - `make test`, la batteria completa e i sanitizer (AddressSanitizer e UBSan) passano.
    - Il corpus di 7805 file confrontato con la versione di prima: cambiano 6 file, tutti per i punti sopra (3 per SL2, errori che diventano
      risultati; 2 per i limiti di lunghezza; 1 per `sep … at`).
    - `tests/fuzz_cross.py`, nuova, nella batteria completa: `cross` casuali composti in tre modi (candidata, insieme, insieme al volo), 3000 casi su
      3000 uguali con due semi diversi.
  - **Velocità (CPU, `tests/bench.py`).** Un `cross` costruito in memoria è un po' più veloce (8 milioni di stringhe: da 1,17 a 1,00 s). Gli altri
    casi sono uguali: le differenze del 10–25% che il primo giro segnava sono sparite ripetendo le misure in modo alternato (per esempio `chain`,
    minimo 0,228 s contro 0,229 s su 15 prove). Il primo giro ha trovato un rallentamento vero, `cond_cross` (da 0,007 a 0,138 s): la tabella
    dell'insieme era riservata per tutte le combinazioni prima delle condizioni. Corretto, ora 0,008 s.
  - **Il programma che usa il modulo.** Con questo ramo compila senza avvisi. Quando ci porterai il modulo, alcune sue prove andranno aggiornate,
    perché aspettano il comportamento vecchio:
    - i file di prova con `boundaries = …` (SL29);
    - il messaggio «text file not found» (BG10c);
    - «min > max» che non è più un errore;
    - l'insieme spento con un pick (BG5);
    - il conteggio scritto come `about N` / `fewer than N` (BG6) e `--count --quiet` (BG10e), che il programma scrive per conto suo.

**CD2 · Gli strumenti delle prove fuori dalla libreria (fatto il 2026-12-21)**
- **Che cos'era.** `mosaic_pdump.h` (779 istruzioni) serve solo alle prove:
  - stampa le strutture interne (`--parse-dump`, `--parse-ast`);
  - raccoglie il corpus.

  Stava dentro la libreria che ogni programma include.
- **Che cosa è cambiato.**
  - Si compila solo con `MOSAIC_TESTING`. Lo strumento `stringmosaic` lo ha: Makefile e CMake lo compilano con una sua copia del modulo.
  - La libreria non lo ha, e il suo codice è più piccolo del 5,5% (31 KB).
  - Con `make -j` le due compilazioni vanno in parallelo, quindi il tempo non cambia.
- **Per il programma che usa il modulo,** quando lo aggiorni: se le sue prove usano `--parse-dump`, `--parse-ast` o il corpus attraverso il modulo,
  la sua compilazione per le prove aggiunge `-DMOSAIC_TESTING`. Il programma normale non cambia.
- **Che cosa si perde.** Niente.

**CD3 · I passi delle funzioni**
- **Che cos'è.** Le funzioni scritte dopo un insieme (`[a] {abc} uppercase left(2)`) sono una catena di passi. L'espansione li applica uno dopo
  l'altro a ogni elemento.
- **Oggi.**
  - Ogni passo è una struttura con i campi di tutte le funzioni (`remove`, `swap`, `change`, `case`, `substring`, `repeat`, `insert`, `rotate`…,
    circa 25 campi), e ne usa uno o due.
  - L'espansione, a ogni passo, guarda tutti i campi in un ordine fisso. Per le funzioni che danno una stringa sola passa anche per un secondo
    percorso, quello di `[@renders]`.
- **La proposta.** Ogni passo dice quale funzione è (un codice) e porta solo i suoi argomenti; l'espansione sceglie con uno `switch`.
- **Che cosa comporta.**
  - Riscrivere la parte dei passi in tre file: l'intestazione, i passi e l'espansione.
  - Le uscite restano identiche, e si verifica sul corpus: stessi elementi, nello stesso ordine.
  - Una funzione nuova si aggiunge in un posto invece che in tre.
- **Che cosa si perde.** Niente. La velocità si misura prima e dopo.
- **Il codice.** Da 100 a 150 istruzioni in meno.
- **Raccomando:** sì, dopo le voci del linguaggio che toccano le funzioni (SL4, SL17), così si riscrive una volta sola.

**CD4 · Una tabella delle parole**
- **Che cos'è.** Le parole del linguaggio (`uppercase`, `count`, `len`, `max_words`…) e quello che il modulo sa di ognuna: dove vale, quanti
  argomenti prende, quale codice la esegue.
- **Oggi.** Queste informazioni stanno in cinque tabelle:
  - il lessico;
  - le funzioni dell'intestazione;
  - le funzioni a una stringa;
  - le funzioni delle condizioni;
  - le misure.

  Togliere o aggiungere una parola tocca da 3 a 7 punti.
- **La proposta.** Una tabella sola, con una riga per parola.
- **Che cosa comporta.** Riscrivere il modo in cui i lettori consultano le parole. I messaggi d'errore restano gli stessi.
- **Che cosa si perde.** Niente.
- **Il codice.** Da 50 a 80 istruzioni in meno.
- **Raccomando:** sì, dopo aver deciso quali parole togliere, così la tabella si scrive una volta, con le parole che restano.

**CD5 · Gli argomenti letti una volta**
- **Che cos'è.** Gli argomenti delle funzioni dell'intestazione: `left(3)`, `text(f.txt, max = 8)`, `replace({a => 4})`.
- **Oggi.** Gli argomenti sono letti due volte:
  - il lettore della sintassi li legge e ne fa un albero, in cui ogni argomento ha già il suo tipo (un numero, un testo, una lista);
  - poi il costruttore dell'intestazione riprende il testo di ogni argomento e lo rilegge da capo con sei funzioni sue (un numero, un testo senza
    virgolette, `all`, un nome, una lista, un percorso).
- **La proposta.** Il costruttore legge direttamente l'albero.
- **Che cosa comporta.** Riscrivere la lettura degli argomenti in `mosaic_header.h`. Qualche messaggio d'errore può indicare una colonna diversa.
- **Che cosa si perde.** Niente.
- **Il codice.** Circa 150 istruzioni in meno.
- **Raccomando:** sì, insieme a CD4.

**CD6 · `left`, `right`, `repeat`, `replace` scritte due volte**
- **Che cos'è.** Queste quattro funzioni hanno due versioni:
  - quella degli insiemi, che accetta anche un intervallo (`left(1..3)` dà tre varianti);
  - quella a una stringa, per `[@renders]`.

  Oggi `left(3)` di un insieme passa per la prima, e `[@renders]` deve tradurre il passo nella seconda.
- **La proposta.** Con un numero solo, l'intestazione scrive la funzione direttamente nella versione a una stringa, come fa già per `replace`.
  La versione degli insiemi resta per gli intervalli, e la traduzione di `[@renders]` sparisce.
- **Che cosa comporta.** Un cambio piccolo nell'intestazione e in `[@renders]`. Le uscite restano identiche.
- **Che cosa si perde.** Niente.
- **Il codice.** Circa 30 istruzioni in meno.
- **Raccomando:** sì.

**CD7 · Resti mai usati**
- **Che cosa sono.** `PE_WORDCH`, `PK_COMBINE` e `PK_SEP`: nomi definiti che nessuna parte del codice usa. `CV_RPOS`, che avevo messo nella lista,
  invece serve: è la posizione contata dalla fine di `last(…)`.
- **Che cosa comporta.** Toglierli. Le uscite restano identiche.
- **Che cosa si perde.** Niente.
- **Raccomando:** toglierli.

**CD8 · Codice che le prove rapide non eseguono mai**
- **Che cos'è.** Non è codice morto: ha tutto un chiamante. Sono 16 funzioni, 138 istruzioni:
  - `--explain` con i pick;
  - l'aritmetica `* / %` sugli oggetti di un pick;
  - l'ordinamento parallelo di un testo grande;
  - l'errore «cross troppo grande»;
  - le righe `PLAN LAZY` e `TEXT` del piano salvato;
  - la traccia degli hash;
  - la pila grande per un elemento lungo;
  - `sep … at` oltre 64 pezzi.
- **Che cosa comporta.** Solo prove nuove: il codice non cambia. Un errore in queste funzioni oggi si scoprirebbe solo usandole.
- **Che cosa si perde.** Niente: le prove rapide durano qualche secondo in più.
- **Raccomando:** aggiungere le prove.

---

## 5. Un ordine di lavoro

1. **Le correzioni che non toccano il linguaggio** (i bug sono fatti):
   - EF1, EF3 ed EF7, che sono veloci;
   - CD6 e CD7 (CD2 è fatta).
2. **Il linguaggio, in una sola versione:** le voci di § 2 che approvi, con un solo `SG_MODEL` nuovo, la guida e lo strumento di conversione.
3. **I pezzi interi** di § 2.4 come li decidi, e CD3, CD4 e CD5.
4. **Il motore:** CD1 con le differenze 2, 3 e 4 di SL2 ed EF2, poi EF4, EF8, EF9, EF5 ed EF6.
