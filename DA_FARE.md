# Revisione del linguaggio: che cosa decidere e che cosa cambiare

Aggiornato al 2026-12-18 · StringMosaic 0.17.1 · ramo `language-review`.

Questo file esiste solo su questo ramo. Raccoglie quello che la revisione ha trovato: i bug (§ 1), le decisioni sul linguaggio (§ 2), le leve di
efficienza (§ 3), le riduzioni del codice che non toccano il linguaggio (§ 4) e un ordine di lavoro (§ 5). I bug BG1–BG8 sono corretti (§ 1); tutto il resto è
da decidere.

**Le decisioni.** 2026-12-18: BG1–BG8 (BG4 come raccomandato).

**Come leggere le voci.**
- Ogni voce ha un codice (`BG` bug, `SL` semplificazione del linguaggio, `EF` efficienza, `CD` codice) e una raccomandazione. Le decisioni sono tue:
  basta rispondere con i codici.
- **Verificato** vuol dire riprodotto con lo strumento 0.17.1. Negli esempi le dichiarazioni di un file sono scritte una dopo l'altra, e `a | b` sono le
  righe che lo strumento scrive.
- **istr.** = istruzioni del codice (un `;`). Le righe ingannano, perché sono lunghe e dense: il modulo ha 12 846 righe ma 16 204 istruzioni. Le basi
  sono contate, i risparmi sono stime.
- Ogni cambio del linguaggio chiede la guida, il tour e le prove aggiornati, un nuovo modello della firma (`SG_MODEL`: una ripresa salvata riparte da
  capo) e un modo di riscrivere i file già scritti.

**Dove sta il codice** (istruzioni contate):

| zona | istr. | | zona | istr. |
|---|---:|---|---|---:|
| lettura del file (lessico, albero, intestazione, righe) | 3 194 | | condizioni (valutazione, taglio in anticipo, regex) | 1 037 |
| pick | 2 777 | | funzioni degli insiemi | 980 |
| composizione (cross come insieme, candidata, conteggi, dispositivo) | 1 840 | | strumenti delle prove dentro la libreria | 793 |
| API e contesto | 1 600 | | supporto (sistema, UTF-8, hash) | 635 |
| legatura dei nomi | 1 548 | | strumento a riga di comando | 305 |
| sorgenti, flusso, piano di memoria | 1 398 | | file generati (tabelle Unicode, OpenCL) | 97 |

Il linguaggio ha 108 parole. I messaggi d'errore sono 420 punti del codice: ognuno è una regola o un'eccezione.

---

## 1. I bug

**Corretti il 2026-12-18.** Ognuno ha una prova in `tests/t_robust.py`, che fallisce con la 0.17.1.
- **BG1:** un pezzo della candidata citato dalle sue righe (`sep s`, `tail s`, `in s`) resta un pezzo.
- **BG2:** `distinct()` senza l'insieme, o con due, è un errore chiaro invece di un crash.
- **BG3:** dopo una stima grossolana (errore sopra il 5%), se le condizioni tagliano parti intere, il modulo prova il conto esatto con il lavoro di 16
  campioni: `729` invece di «about 9». Dove non ci riesce, il messaggio dice che l'errore non si può misurare invece di dichiarare il 102%. Senza taglio
  il tentativo non si fa, perché non potrebbe essere economico: nessun `--count` diventa più lento.
- **BG4** (come raccomandato): la concatenazione vuota c'è sempre, anche in un `cross` usato da un altro insieme.
- **BG5:** un insieme spento è letto e controllato, poi è come se le sue righe non ci fossero. Un file con tutti gli insiemi spenti è un errore, come un
  file senza insiemi: un avviso con zero candidate avrebbe chiesto un caso apposta nel motore. Un segno scritto due volte (`[a]??`) è un errore.
- **BG6:** oltre 2^64 i numeri sono scritti `1e25`, senza cifre false; su stdout `candidates: about N` per una stima e `candidates: fewer than N` per un
  limite superiore (chi legge quella riga va aggiornato).
- **BG7:** un byte NUL è un errore con la sua riga, in un file letto come flusso, in uno letto in memoria e nel file degli insiemi (che ora è letto intero:
  un solo modo di leggerne le righe).
- **BG8:** `\u{…}` funziona anche senza virgolette.
- **`lowercase` di `İ`** (era tra i sospetti): la tabella è generata da Python, che non dà la mappatura semplice di Unicode. Ora `İ` → `i`, e anche 27
  lettere greche hanno la loro maiuscola (`ᾀ` → `ᾈ`).

Sul corpus (7805 file) cambiano 51 file, tutti per queste correzioni. Il modello della firma passa a 9: una ripresa salvata con la 0.17.1 riparte da capo.

### BG9 · Testi accettati in silenzio con un significato che probabilmente non è quello voluto

Qui il codice fa quello che la regola dice. Il problema è la regola: trasforma un errore di battitura in un risultato plausibile, senza avvisare.

| | il testo | che cosa succede oggi | perché è un problema | proposta |
|---|---|---|---|---|
| **BG9a** | un testo tra virgolette che va a capo: `{"Mario` e sulla riga dopo `Rossi"}` | l'a capo diventa uno spazio: `Mario Rossi` | un'intestazione su più righe tratta l'a capo come uno spazio, anche dentro le virgolette (un a capo vero si scrive `\n`). Un testo che va a capo è quasi sempre una virgoletta nel posto sbagliato | errore: un testo tra virgolette finisce sulla sua riga |
| **BG9b** | un formato di `dates` senza segnaposto: `dates(2024-01-01, 2024-01-03, dd/mm)` | i segnaposto esistono solo in maiuscolo (`DD`, `MM`, `YYYY`): `dd/mm` è testo, ogni data diventa `dd/mm` e resta un solo elemento | una lista di date sparisce in silenzio. In più una `D` o una `M` letterale non si può scrivere: `Day D` dà `1ay 1` | errore se il formato non ha nessun segnaposto; la `D` letterale resta una limitazione |
| **BG9c** | una riga `sep … at` che non vale a nessun giunto: `sep {/} at pos = 5` sotto `cross(a, a)` | accettata, non fa niente | la condizione è quasi certamente sbagliata | errore quando non può valere per nessun numero di pezzi del `cross` |
| **BG9d** | un modulo o una divisione per zero: `where(len % 0 = 0)` | `x % 0` e `x / 0` valgono 0, quindi la condizione è sempre vera | in un filtro un divisore 0 scritto è sempre un errore di battitura; uno calcolato (`len % (len - 2)`) invece può capitare | divisore 0 scritto: errore; calcolato: la condizione è falsa (è una parte di SL5) |

Raccomando le quattro proposte.

### BG10 · Messaggi che indicano una causa sbagliata

Qui il file è rifiutato, oppure il risultato è giusto: cambia solo quello che il messaggio fa capire, e quindi il tempo per correggere il file.

| | il testo | il messaggio di oggi | che cosa non va | proposta |
|---|---|---|---|---|
| **BG10a** | `where(len = "2")`, `where("ab" = "ab")` | `syntax error`, con la colonna | la grammatica (§ A.2) accetta un confronto fra un numero e un testo: l'errore è di significato («un numero si confronta con un numero»). Chi legge «syntax error» cerca una parentesi o una virgola che manca | il messaggio di significato, alla stessa colonna |
| **BG10b** | un insieme che contiene sé stesso: `[a] {x} where in a`; `[a] {x} change(1, a)`; `[a] cross(b)` con `[b] cross(a)`; `[b] {y} where in c` con `[c] cross(b, a)` | quattro frasi diverse: «'a' is the set of this condition», «'a' is the set that uses it», «'b' contains 'a' which contains it again», «'c' contains a set that uses it again»; in un quinto caso «unknown name» | è un solo errore, un ciclo, detto in cinque modi | un solo messaggio con il giro: «'a' contains itself: a → b → a» |
| **BG10c** | `file(cartella)`: il percorso è una cartella | «… is empty» | una cartella non è un file vuoto | «… is a folder, not a file» |
| **BG10d** | un `file(…)` vuoto per un insieme opzionale: `[a]? file(vuoto.txt)` | errore, «is empty»; invece `[a]? {}` è solo un avviso e il file va avanti | la stessa situazione (un insieme senza elementi) trattata in due modi | lo stesso trattamento: un avviso, e l'insieme opzionale manca |
| **BG10e** | `--count --quiet` | il riepilogo è stampato lo stesso | `--quiet` dovrebbe lasciare solo il numero | con `--quiet` solo la riga `candidates:` |

Raccomando le cinque proposte. Nessuna cambia le candidate di un file accettato.

**Sospetti non verificati:** `repeat(2, 100)` scritto quattro volte non finisce in 60 secondi e non avvisa; in questa revisione non è stata fatta nessuna
prova con ThreadSanitizer.

---

## 2. Le decisioni sul linguaggio

| codice | in una riga | raccomando |
|---|---|---|
| SL1 | i doppioni: una regola, `distinct` li toglie | sì |
| SL2 | un `cross` è lo stesso ovunque | sì |
| SL3 | la riga `where` vale sempre dopo le funzioni | sì |
| SL4 | `f(K)` è sempre «esattamente K» | sì |
| SL5 | una regola per i numeri calcolati e per la divisione per zero | sì |
| SL6 | una colonna in un calcolo vale il suo numero, non il suo posto | sì, forma (a) |
| SL7 | le parole del linguaggio sono riservate ovunque | sì |
| SL8 | i nomi distinguono maiuscole e minuscole | sì (è una scelta di gusto) |
| SL9 | un insieme dopo `in` finisce subito; `where(…)` nell'intestazione; niente trattino nei nomi | sì |
| SL10 | sei piccole regole da uniformare | sì |
| SL11 | la candidata si scrive sempre | sì |
| SL12 | nell'intestazione prima la sorgente, poi le funzioni | sì |
| SL13 | via `tail` | sì |
| SL14 | via `directions both` | no: tenerla |
| SL15 | via otto funzioni che sono un'altra scrittura (`mod`, `power`, `first`, `last`…) | sì |
| SL16 | una `"` apre sempre un testo | sì |
| SL17 | via le partizioni `classes`, `units`, `extract`, `drop` | sì |
| SL18 | via `groups`, `values`, `run`, `disjoint` dai pick | sì |
| SL19 | `text(…)`: via il modo senza indice | sì |
| SL20 | via la union letta parte dopo parte | sì |
| SL21 | `matches` | tenere |
| SL22 | i numeri come calcolo sull'elemento | tenere |
| SL23 | la stima dei conteggi dei pick | tenere per ora |
| SL24 | il segno `!` | tenere e correggere |
| SL25 | `[@renders]` | tenere |
| SL26 | via `pattern(…)` dai pick | solo se non la usi |
| SL27 | via `idx` dagli insiemi (resta nei pick) | sì |
| SL28 | via i sei insiemi predefiniti `…Ext` | solo se non li usi |

### 2.1 Dove lo stesso testo ha due significati

**SL1 · I doppioni: insiemi o liste**
- *Oggi.* Un insieme in memoria ha ogni stringa una volta; generato al volo o letto come flusso no. Decide la memoria libera, o la dimensione dei file.
  Verificato: 20 000 parole con `uppercase lowercase` danno 1 024 candidate con `--ram-budget 100k` e 3 008 (1 024 diverse) con `10k`. La stessa doppia
  regola in altri posti: la candidata tiene i doppioni e lo stesso `cross` usato da un altro insieme no (`[a] {x, xx}` `[c] cross(a, a)` dà `xxx` due
  volte; con `[d] c` una); `{a, b, a}` ha 2 elementi come insieme e 3 come pool; un `file` ha le righe uguali una volta se va in memoria, tutte se è il flusso.
- *Proposta.* Una regola: niente è fuso da solo, tranne le varianti uguali di uno stesso elemento. `distinct` lo chiede, anche come passo
  (`… leet distinct`), e vuole l'insieme in memoria. Il risultato non dipende più dalla macchina, il conteggio in memoria resta esatto, spariscono le
  «copie» dei pool (circa 40 istr.) e la costruzione in memoria non paga più la tabella dei doppioni (EF2).
- *Si perde.* La fusione automatica: chi ha liste con voci quasi uguali riceve più candidate finché non scrive `distinct`.
- *Raccomando:* sì.

**SL2 · Un `cross` è lo stesso ovunque**
- *Oggi.* La guida dice che il `cross` della candidata è «lo stesso insieme di ovunque». Le differenze erano sette, e BG1 e BG4 ne hanno tolte due.
  Restano: i doppioni (SL1); la colonna di un componente `floating` (lecita nella candidata, errore altrove); una condizione che nomina una colonna e
  il testo intero, con funzioni nell'intestazione (lecita nella candidata, errore altrove); le parole `sep` e `tail` nelle condizioni (SL13); il motore
  che lo monta (`cross(a, b, a?)` è composto come candidata, `cross(a, b, a?, a?)` è costruito in memoria come insieme).
- *Proposta.* Una semantica sola, scritta in una tabella della guida. È la premessa di CD1 (un solo montatore).
- *Raccomando:* sì.

**SL3 · Il momento della riga `where`**
- *Oggi.* Sotto un insieme e sotto un `cross` la riga vale dopo le funzioni; sotto un pick vale prima. Verificato: `[w] pick 1 from p uppercase` con
  `where like "A%"` non dà niente; `[w] p uppercase` con la stessa riga dà `AB | AC`.
- *Proposta.* Sempre dopo le funzioni, come `where(…)` scritto in fondo all'intestazione. Le condizioni sugli oggetti (`count`, `sum`…) restano sul
  pick. Il «prima» si scrive `where(…)` nell'intestazione. Da 100 a 150 istr.
- *Si perde.* Niente; cambiano le candidate dei file con un pick, funzioni e una riga `where` sul testo.
- *Raccomando:* sì.

**SL4 · Un numero solo nelle funzioni**
- *Oggi.* `remove(2)` vuol dire «da 0 a 2 modifiche» (così `remove`, `swap`, `change`, `insert`, `leet`, `swapcase`, `replace`); `substring(2)`,
  `repeat(2)`, `rotate(2)`, `left(2)`, `pick 2` vogliono dire «esattamente 2». `remove(1, 1)` senza `only` è uguale a `remove(1)`.
- *Proposta.* `f(K)` è sempre esattamente K, `f(min, max)` è l'intervallo. La stringa di partenza resta comunque, finché non scrivi `only`. Cadono le
  eccezioni per funzione (`insert` al più 8 e senza `all`, i tre campi di `swap`): circa 80 istr.
- *Si perde.* La forma corta per «fino a 2», che diventa `remove(1, 2)`. Attenzione: un file vecchio con `remove(2)` darebbe meno candidate senza
  nessun errore, quindi va riscritto dallo strumento di conversione.
- *Raccomando:* sì.

**SL5 · I numeri calcolati e la divisione per zero**
- *Oggi.* Uno 0 scritto è un errore (`left(0)`); uno 0 calcolato dà il testo vuoto; un valore calcolato fuori campo lascia la stringa com'è per
  `rotate`, `pad`, `interleave` e non dà niente per le altre. `x / 0` e `x % 0` valgono 0. Oltre ±1e15 il risultato satura, ma con soli numeri è un
  errore, e un numero scritto oltre 1e12 è un errore. `where true` è lecito, `where 1` no.
- *Proposta.* Un valore calcolato fuori campo non dà nessun risultato per quell'elemento, sempre. Un divisore 0 scritto è un errore; calcolato, la
  condizione è falsa. Un solo limite numerico, con un errore.
- *Raccomando:* sì.

**SL6 · Una colonna di numeri**
- *Oggi.* Sotto un `cross` una colonna vale il suo numero (`year >= 1990`). In un pick vale il suo posto nell'insieme. Verificato con
  `[v] {10, 9, 11, 2}`: `sum(v) = 3` sceglie `11`, che è il terzo; `v >= 10` li prende tutti. Quindi `sum(value) <= 21` su un mazzo con valori numerici
  somma i posti, senza avviso.
- *Proposta (a).* In un calcolo una colonna vale il suo numero, ed è un errore se un valore non è un numero; il posto si scrive `idx(value)`. I
  confronti d'ordine nei pick restano quelli dell'insieme (`value >= "J"`), come dice la guida.
- *Proposta (b).* Una regola sola anche per i confronti: con un numero il confronto è numerico, con un testo tra virgolette segue l'ordine
  dell'insieme. Cambia in silenzio i file che scrivono `value >= 10` per «10 o una carta più alta».
- *Raccomando:* (a).

**SL7 · Le parole del linguaggio e i tuoi nomi**
- *Oggi.* Sedici parole sono riservate; le altre 92 sono parole solo in certi posti, e nelle condizioni «i tuoi nomi vincono». Verificato: con un
  componente chiamato `n`, `where n = 2` è la colonna (`2 | x2`) e non il numero dei pezzi (`x2 | x3`); lo stesso per `len`, `pos`, `idx`, `count`.
  Nell'intestazione vale la regola opposta: una parola è sempre la parola.
- *Proposta.* Una regola: le parole del linguaggio sono riservate ovunque. Un insieme che si chiama come una di loro si dichiara e si cita tra
  parentesi quadre (`[len]`). Circa 40 istr.
- *Si perde.* Niente: i nomi restano possibili.
- *Raccomando:* sì.

**SL8 · Maiuscole e minuscole nei nomi**
- *Oggi.* I nomi e le parole non le distinguono (`[Names]` si cita `NAMES`; `LEN > 3 AND …`), gli elementi sì. Ne vengono tre eccezioni: `[a]` e `[A]`
  nello stesso file sono un errore; i nomi di una coppia (`count(a, b, …)`) si scontrano con gli oggetti `A` e `B`, e c'è un errore apposta; dopo `in`
  un oggetto `N` è l'oggetto e non la parola `n`.
- *Proposta.* I nomi distinguono maiuscole e minuscole, come gli elementi; le parole del linguaggio si scrivono minuscole. Chi cita `names` per
  `[Names]` riceve un errore chiaro.
- *Si perde.* La scrittura in maiuscolo alla SQL.
- *Raccomando:* sì, ma è una scelta di gusto.

**SL9 · Dove finisce un insieme**
- *Oggi.* Dopo `in` l'insieme prende quello che segue: `where in a where len > 1 or len = 1` è letto `in (a where(len > 1 or len = 1))`. `in a-b` è
  l'insieme `a-b`, `in a - b` è una sottrazione. `[w] a where in c union b` è `where in (c union b)`: la guida la chiama «la trappola». `where` ha due
  forme nell'intestazione, con e senza parentesi.
- *Proposta.* (1) Dopo `in` va un solo operando, come già dopo `from`: un nome, una lista, una chiamata o un insieme tra parentesi. (2)
  Nell'intestazione solo `where(…)`; la forma senza parentesi resta alle righe. (3) Niente trattino nei nomi nudi: `[bad-words]`.
- *Si perde.* Qualche scrittura senza parentesi.
- *Raccomando:* sì.

**SL10 · Sei piccole regole da uniformare**
1. `sep {}` lascia le concatenazioni di un solo componente, `tail {}` non lascia niente: un insieme vuoto è un errore in tutti e due i posti.
2. `range` va dentro una lista e `dates` no; `range` ha un tetto di 1e6 elementi in una lista e di 5e7 nell'intestazione: una regola e un tetto.
3. `trim` toglie solo lo spazio, mentre l'insieme `spaces` è spazio e tab: `trim` toglie ciò che sta in `spaces`.
4. `count(*)` esiste solo con `per` (`where count(*) = 2` è un errore): vale `n` ovunque.
5. `where n = 2 and len > 2` è lecito, `where n = 2 or len = 1` è un errore: `n` è un numero come gli altri.
6. `pick 2 from a union b` è `(pick 2 from a) union b`: resta così, ma con SL9 si scrive con le parentesi.
- *Raccomando:* sì a tutte.

### 2.2 Due scritture per la stessa cosa

**SL11 · La candidata**
- *Oggi.* Due modi: senza dirlo (un elemento di ogni insieme che nessuno usa, nell'ordine del file, con `?` sulla dichiarazione) oppure scritta (il
  `cross` che nessuno usa). Dal primo vengono il segno `?` sulla dichiarazione, l'errore «un ingrediente non può essere opzionale», il consiglio «per
  avere la lista anche come pezzo scrivi una copia» e l'ordine del file, che conta solo lì.
- *Proposta.* La candidata è l'unico insieme che nessuno usa; se sono più d'uno è un errore che dice di scrivere il `cross`. `?` resta dove c'è già:
  dopo un componente (`cross(a, b?)`). Circa 60 istr. e quattro regole.
- *Si perde.* I file di due o tre insiemi senza la riga del `cross`.
- *Alternativa.* La candidata è l'ultimo insieme del file: più semplice ancora, ma allora l'ordine delle dichiarazioni conta.
- *Raccomando:* sì, la proposta.

**SL12 · L'ordine dell'intestazione**
- *Oggi.* La sorgente va ovunque fra le funzioni: `[w] lowercase uppercase {ab}` è `[w] {ab} lowercase uppercase`. Per questo una parola
  dell'intestazione non è mai il nome nudo di un insieme.
- *Proposta.* Prima la sorgente, poi i passi.
- *Si perde.* Niente.
- *Raccomando:* sì.

**SL13 · `tail`**
- *Oggi.* `tail {!}` mette un testo dopo l'ultimo componente. Si scrive già in un altro modo: un componente in più e `sep {""} at pos = n - 1`
  (verificato: stesse candidate nello stesso ordine). Le parole `sep` e `tail` nelle condizioni della candidata (`where tail = "" or sep = "-"`) sono
  un'eccezione alla regola dei nomi.
- *Proposta.* Via `tail` e via le due parole nelle condizioni: il componente in più è una colonna con il suo nome. Circa 85 + 35 istr., anche nel
  percorso del dispositivo: un programma che compone su una GPU va aggiornato.
- *Si perde.* Una riga comoda.
- *Raccomando:* sì.

**SL14 · `directions both`**
- *Oggi.* Prova anche l'ordine inverso dei componenti che non sono `floating`. Ha due eccezioni: non vale se al più un componente non è `floating`, e
  in due casi dà apposta la stessa candidata due volte (guida § 9.2). Circa 35 istr.
- *Si potrebbe scrivere* `cross(a, b) union cross(b, a)`, ma una union è costruita in memoria: per una candidata grande non è la stessa cosa.
- *Raccomando:* tenerla.

**SL15 · Funzioni che sono un'altra scrittura**
- `mod(x, y)` è `x % y`; `power(x, y)` è `x ^ y`; `greatest(x, y)` è `case when x > y then x else y end`; `first(P)` è `count(pos = 1 and P) >= 1`;
  `last(P)` è `count(pos = n and P) >= 1` (verificati). `sign` e `sqrt` non hanno un uso in un generatore di stringhe.
- `adjacent(P, Q)` è `count(x, y, pos(y) = pos(x) + 1 and …) >= 1` (verificato), che però è lungo da scrivere.
- *Proposta.* Via `mod`, `power`, `sign`, `sqrt`, `greatest`, `least`, `first`, `last`; restano `abs` e `adjacent`. Circa 40 istr. e otto parole in meno.
- *Raccomando:* sì.

**SL16 · Una `"` attaccata a una lettera**
- *Oggi.* Una `"` subito dopo una lettera o una cifra è un carattere e non apre un testo (`5"`).
- *Proposta.* Una `"` apre sempre un testo; il carattere si scrive `5\"`.
- *Raccomando:* sì.

**Non conviene togliere** (costano da 4 a 13 istr. l'una): `leet` (è `replace` con una tabella fissa), `mirror`, `trim`, `double`, `interleave`,
`pad`, `rotate`, `repeat`, le quattro funzioni delle maiuscole, `permute` (è `cross` con tutti i componenti `floating`).

### 2.3 Pezzi interi: tenere, ridurre o togliere

**SL17 · Le partizioni: `classes`, `units`, `extract`, `drop`** (499 istr. + 110 che le citano; 230 righe della guida)
- *Oggi.* Scelgono i pezzi di una parola per classe. Due eccezioni: `classes` e `units` sono definizioni che valgono per tutto l'insieme ovunque
  siano scritte, mentre le altre funzioni valgono in ordine; `extract` e `drop` funzionano solo dopo `classes(…)` (verificato:
  `drop(count(in vowels) = 1)` da solo è un errore), anche se `count(in vowels)` funziona ovunque.
- *Si scrivono già in un altro modo* (verificato). Togliere una vocale: `replace(1, 1, {a => "", e => "", …}) only` dà `palac | palce | place`, come
  `drop(count(in V) = 1) only`. Toglierle tutte: `replace({a => "", …}) only`. Una finestra con certi conteggi:
  `substring(1, all) only where(count(in range(a, d)) = 2 and count(in range(e, i)) = 3)`, senza classi. Un filtro: `where(count(in SET) …)`.
- *Proposta.* Via tutte e quattro: da 400 a 450 istr., quattro parole, due eccezioni.
- *Si perde.* Le modifiche che dipendono dal posto («senza le vocali, tranne la prima lettera»), i pezzi separati da un testo (`units("-")`), le
  classi «accanto a un'altra» (`pos - 1 in B`). L'idea G1 le ridarebbe in forma generale.
- *Raccomando:* sì.

**SL18 · Le funzioni dei pick fatte per le mani di carte**
- *Costo.* Gli aggregati 607 istr. in tutto (`count`, `sum`, `min`, `max`, `groups`, `values`, `run`, `disjoint`, `first`, `last`); `pattern` 202;
  `ascending` e `descending` 86; le coppie `count(a, b, C)` 52; `per` 24. Il motore (1 022) resta comunque.
- *Si scrivono già in un altro modo* (verificato su mazzi piccoli). «Almeno una coppia», `groups(value, 2) >= 1`, è
  `count(x, y, value(x) = value(y)) >= 1` (495 mani in tutti e due i modi). «Due coppie» in una mano di quattro carte, `groups(value, 2) = 2`, è
  `count(*) in {0, 2, 4} per value` (111). `values(value, 2) = 2` è `count(*) in {0, 2} per value` (108). `run(value, 3)` è
  `count(distinct value) = 3 and max(E) - min(E) = 2`, dove `E` è un `case` che dà un numero a ogni valore. `disjoint(P, Q)` è
  `count(P) >= 1 and count(Q) >= 1 and count(P or Q) >= 2`.
- *Proposta.* Via `groups`, `values`, `run`, `disjoint`: da 150 a 250 istr. e quattro parole. Restano le generali: `count`, `sum`, `min`, `max`,
  `ascending`, `descending`, `per`, le coppie, `pattern` (SL26).
- *Si perde.* La scrittura corta delle mani di carte; `disjoint` con tre o più condizioni, che a mano diventa lungo.
- *Due eccezioni da togliere comunque.* Le colonne esistono solo se il `cross` è scritto dentro il pick (`pick 2 from deck`, con `[deck]
  cross(value, suit)`, vede solo la stringa); le condizioni sul pick e quelle sul testo intero stanno nella stessa riga solo unite da `and` in cima.
- *Raccomando:* sì.

**SL19 · `text(…)`** (491 istr. + 45)
- *Oggi.* Quando l'indice delle sottostringhe non entra in memoria, il modulo passa a un modo senza indice: le sottostringhe escono con i doppioni e
  il conteggio è un massimo. Verificato con il testo `abab abab` e `max = 3, min = 2`: 4 candidate con l'indice, 13 senza.
- *Proposta.* Un errore chiaro se l'indice non entra in memoria. Da 60 a 100 istr., con l'ordinamento parallelo che le prove rapide non eseguono mai.
- *Tutta la sorgente* (536 istr., 11 parole sue; con le partizioni è l'unico uso degli argomenti con nome) si può sostituire con un piccolo programma
  a parte, che scrive le sottostringhe in un file letto con `file(…)` (non provato). È il pezzo più «speciale» del linguaggio.
- *Raccomando:* sì per il modo senza indice; tutta la sorgente solo se non la usi.

**SL20 · La union letta parte dopo parte** (282 istr. + 84)
- *Oggi.* Un solo pezzo è letto come flusso: il `text`, altrimenti il `file` con più byte. Una union di file e testi è letta parte dopo parte, con
  regole sue: al più 8 livelli e 64 parti, niente `idx`, niente `distinct`. Con SL1 la scelta di chi è il flusso non cambia più le candidate.
- *Proposta.* Una union è sempre in memoria; i file grandi stanno fuori dalle union. Da 250 a 350 istr.
- *Si perde.* Più file grandi come alternative in un solo posto della candidata.
- *Raccomando:* sì. I file grandi si uniscono prima in un file solo, o si provano in file di insiemi separati.

**SL21 · `matches`** (344 istr., un motore di espressioni regolari scritto a mano, in tempo lineare). *Raccomando:* tenere.

**SL22 · I numeri come calcolo sull'elemento** (`left(len / 2)`, `pad(len + 2, 0)`: circa 200 istr.). *Raccomando:* tenere, con la regola unica di SL5; toglierli solo se non li usi (con loro spariscono le regole di SL5).

**SL23 · La stima dei conteggi dei pick** (451 istr.)
- *Oggi.* I conteggi hanno cinque stimatori. Il più grande è quello dei pick: non cambia le candidate, serve alla percentuale, al tempo rimasto e a
  scegliere fra memoria e generazione al volo.
- *Alternativa.* Conto esatto fino a un tetto di lavoro, oltre «più di N»; l'avanzamento si misura sulle unità di lavoro. Da 250 a 350 istr.
- *Raccomando:* tenerla per ora (l'errore è appena stato tarato nella 0.17.1). È la riduzione più grande che non tocca le candidate. BG3 ed EF7
  valgono comunque.

**SL24 · Il segno `!`** (65 punti del codice lo guardano). *Raccomando:* tenerlo e correggerlo (BG5); con SL11 serve a tenere nel file un insieme che non usi.

**SL25 · `[@renders]`** (208 istr.). È l'aggancio per un programma che prova ogni candidata in più forme. *Raccomando:* tenere.

**SL26 · `pattern(…)`** (202 istr., al più 8 elementi)
- La forma della sequenza degli oggetti. Le forme semplici si scrivono con le coppie: `pattern(B+ R*)` è
  `count(pos = 1 and in {B}) >= 1 and count(x, y, pos(y) = pos(x) + 1 and x = "R" and y = "B") = 0` (verificato). Le forme con ripetizioni contate
  (`{2}`, `{1,2}`) no.
- *Raccomando:* toglierla solo se non la usi.

**SL27 · `idx` sugli insiemi**
- `where(idx = 1)` guarda il posto dell'elemento nella sua lista. Vale solo in un `where` scritto prima delle funzioni, e non su file, testi e union
  lette a parti. Lo stesso si ottiene scrivendo due insiemi.
- *Proposta.* Via `idx` dagli insiemi; resta nei pick, dove è il posto dell'oggetto nel pool.
- *Raccomando:* sì.

**SL28 · Gli insiemi predefiniti `…Ext`** (`vowelsExt`, `consonantsExt`, `lettersExt`, `digitsExt`, `symbolsExt`, `spacesExt`)
- Sei parole. Usano le tabelle delle classi Unicode (48 KB di dati nel binario), che servono anche alle viste di `text` e al controllo «un nome
  comincia con una lettera». Chi vuole le lettere accentate le scrive in una lista.
- *Raccomando:* toglierli solo se non li usi; le tabelle escono dal binario solo se va via anche `text`.

### 2.4 In breve: che cosa si può togliere del tutto

| | che cosa | istr. in meno | che cosa si perde |
|---|---|---:|---|
| **toglierei** | le partizioni (SL17) | 400…450 | le modifiche che dipendono dal posto, `units` |
| | la union letta parte dopo parte (SL20) | 250…350 | più file grandi come alternative in un posto |
| | `groups`, `values`, `run`, `disjoint` (SL18) | 150…250 | la scrittura corta delle mani di carte |
| | `tail`, con `sep` e `tail` nelle condizioni (SL13) | 120 | una riga comoda |
| | il modo senza indice di `text` (SL19) | 60…100 | niente (un errore chiaro) |
| | otto funzioni che sono un'altra scrittura (SL15) e `idx` sugli insiemi (SL27) | 60 | niente |
| **solo se non le usi** | tutto `text(…)` (SL19) | 536 | le sottostringhe di un testo dentro il linguaggio |
| | `pattern(…)` (SL26) | 200 | le forme con ripetizioni contate |
| | i numeri come calcolo (SL22) | 200 | `left(len / 2)`, `pad(len + 2, 0)`; con loro spariscono le regole di SL5 |
| | gli insiemi `…Ext` (SL28), `directions both` (SL14), il segno `!` (SL24) | 100 | poco |
| **non toglierei** | `leet`, `mirror`, `double`, `trim`, `pad`, `interleave`, `rotate`, `repeat`, `permute` | 4…13 l'una | — |
| | `dates` (99), `case` (136), `matches` (344), `floating` (199), `sep … at`, gli hash, `[@renders]` | — | sono generali, o le usi |

La prima fascia vale circa 1 200 istruzioni (il 7,5% del codice) e 20 parole su 108; la seconda fino a 1 000 in più.

**La sintassi che toglierei:** la candidata non scritta e il `?` sulla dichiarazione (SL11); la sorgente ovunque nell'intestazione (SL12); `where`
senza parentesi nell'intestazione, i passi attaccati a un insieme dopo `in`, il trattino nei nomi nudi (SL9); la `"` attaccata a una lettera (SL16);
le maiuscole indifferenti nei nomi (SL8); la riga `tail` (SL13). Se vanno via sia le partizioni sia `text`, anche gli argomenti con nome
(`nome = valore`) escono dalla grammatica.

### 2.5 Verso funzioni più generali

Idee da valutare dopo le decisioni sopra; nessuna è stimata nel codice.
- **G1.** Le funzioni che modificano accettano una condizione sui pezzi: `remove(1, in vowels)`, `change(1, {0}, pos > 1)`, `swapcase(1, pos = 1)`.
  Una regola sola («quali pezzi») al posto di funzioni apposta; `drop` diventa `remove` con una condizione.
- **G2.** Un `cross` con un nome tiene le sue colonne anche quando è un pool (`pick 2 from deck`).
- **G3.** `distinct` come passo (SL1).

---

## 3. Le leve di efficienza

Misure su 4 core virtuali: i rapporti valgono, i tempi vanno rifatti su un PC vero.

| codice | che cosa | misura | guadagno | lavoro |
|---|---|---|---|---|
| **EF1** | Un `file` sotto 1 MB letto come flusso è una sola unità di lavoro: usa un core solo | Verificato: 12 milioni di candidate in 0,36 s con 1 thread e 0,33 s con 4; le stesse da insiemi in memoria, 0,20 e 0,055 s. Con il minimo di un'unità a 1 KB: 3,7 volte a 4 thread, stesse candidate | per il numero dei core | una riga (`src/mosaic_stream.h:139`) e la firma del piano salvato |
| **EF2** | `cross` e `permute` costruiti in memoria: una fase su un core solo e 52 byte per elemento | `cross(a, b, c)` di 3 × 200 parole: 0,68 s e 384 MB per togliere lo 0,04% di doppioni; generato al volo è 2,6 volte più veloce già a 2 thread | 2,6 volte e più | medio; dipende da SL1 |
| **EF3** | Le righe sono scritte un byte alla volta | `u8_line` è il 65% delle istruzioni di `--out`. Con due correzioni provate, a uscita identica: `--out` −23%, `--list` −44% | −23%, −44% | piccolo |
| **EF4** | Il percorso del flusso costa dieci volte quello in memoria | 76 ns per riga contro 7,7 ns per candidata: lettura con `getc`, `ftello` dopo ogni riga | 2–3 volte sui file grandi (stima) | medio |
| **EF5** | Una `malloc` per stringa e la liberazione finale | `mosaic_free` 1,3 s su un pick di 12 milioni (il 20% a 4 thread); 78 byte per una stringa di 10–14 byte | −1,3 s sui pick; memoria dimezzata (stima) | medio-grande: gli elementi di un insieme in un blocco solo |
| **EF6** | Manca un'API a blocchi binaria | Chi vuole lotti ricopia ogni candidata: da 7,7 a 10–12 ns | 30–35% dal lato del programma (stima) | medio: `mosaic_compose_batch`, un buffer contiguo e le lunghezze |
| **EF7** | La stima dei pick ha un costo fisso | 0,66 s su 1,12 s per un pick di 193 386 candidate, che sta di sicuro in memoria | fino a −60% sui pick piccoli | piccolo |
| **EF8** | Il flusso in ultima posizione riscrive il prefisso a ogni candidata | 25 ns per candidata contro 7,7 | circa 2 volte su `cross(a?, file)` (stima) | medio |
| **EF9** | Le funzioni nel flusso, riga per riga | circa 1 000 istruzioni per riga per un `capitalize` | 1,3–2 volte (stima) | medio |
| **EF10** | Le opzioni di compilazione | `-O3` e PGO: da 0 a 23% secondo il carico; `-march=native` e LTO: niente | da 0 a 23% | piccolo: un `make pgo` facoltativo |

**Altro.** `--list 3` su un pick da 2·10⁷ scelte aspetta circa 10 secondi prima della prima riga: il pick è costruito tutto prima. `tests/bench.py`
con `--data` relativo fa fallire in silenzio i casi con i file, e misura anche la decodifica dell'uscita in Python (`product_list`: 2,0 s contro 0,76 veri).

**Già ben fatto, da non toccare.** Il ciclo caldo in memoria (7,7 ns per candidata, senza `malloc` né `strlen`); i thread della composizione (4 volte
a 4 thread, 550 milioni di candidate al secondo); il conteggio esatto con le condizioni e il taglio dei prefissi; la ricerca dei pick (3,6 volte a 4 thread).

---

## 4. Meno codice senza toccare il linguaggio

| codice | che cosa | istr. | rischio |
|---|---|---:|---|
| **CD1** | Un solo montatore dei pezzi. Oggi il `cross` è realizzato come insieme in memoria (162), al volo (74), come candidata (456) e per il dispositivo (204), più la regola che sceglie (140). Viene dopo SL2 | −350…450 | alto: l'ordine degli elementi, le firme |
| **CD2** | Gli strumenti delle prove fuori dalla libreria (`mosaic_pdump.h`: il 5,5% del codice compilato) | −779 nel binario | basso |
| **CD3** | I passi delle funzioni con un codice di operazione; oggi ogni passo porta i campi di tutte le funzioni, e i passi vecchi e nuovi sono chiamati tutti | −100…150 | basso |
| **CD4** | Una tabella delle parole al posto di sei: oggi una funzione nuova tocca da 3 a 7 punti | −50…80 | basso |
| **CD5** | Gli argomenti letti una volta sola: oggi l'albero ridà il testo, che è riletto da sei funzioni | −150 | medio |
| **CD6** | `left`, `right`, `repeat`, `replace` realizzate due volte (per gli insiemi e per i renders) | −30 | basso |
| **CD7** | Resti mai usati: `PE_WORDCH`, `PK_COMBINE`, `PK_SEP`, `CV_RPOS` | poche | nullo |
| **CD8** | Codice che le prove rapide non eseguono mai (nessuna funzione morta; 16 funzioni, 138 istr.): `--explain` con i pick, l'aritmetica `* / %` sul pick, l'ordinamento parallelo di un testo, l'errore «cross troppo grande», le righe `PLAN LAZY` e `TEXT` del piano salvato, la traccia degli hash, la pila grande per un elemento lungo, `sep … at` oltre 64 pezzi | prove da aggiungere | — |

---

## 5. Un ordine di lavoro

1. **I bug** BG9 e BG10, dopo la tua decisione: passi piccoli (BG1–BG8 sono fatti).
2. **Le leve veloci**: EF1, EF3, EF7. Nessun cambio del linguaggio.
3. **Il linguaggio**, in una sola versione: le voci 2.1 e 2.2 che approvi. Un solo `SG_MODEL` nuovo, la guida, lo strumento di conversione.
4. **I pezzi interi** (2.3) come li decidi, e CD2–CD7.
5. **Il motore**: CD1 con EF2, poi EF4, EF5, EF6.
