# Abstract
Obecne słowniki lepiej radzą sobie z odczytami. 
Zaprezentowane OCC-ABtree 2x szybciej w update-heavy workloads.
Elim-ABtree pozwala szeregować współbieżne opracje tak by możliwe było ich odrzucenie. 
W skewed update-heavy workloads 2.5x szybciej (uwzględniając OCC-ABtree).
Obie sktruktury zachowują liniowość.

# Introduction
Skewed tutaj oznacza zipfian.
a,b tree: drzewo typu B gdzie możliwa ilość kluczy/potomków jest z przedziału (a,b).
OCC-ABtree jest oparte na relaxed (a,b)-tree Larsena i Fagerberga. Relaxed (a,b)-trees są bardziej spółbieżne od B-trees bo wewnętrzne operacje balansowania są podzielowane na mniejsze atomowe fragmenty.
Wspóbieżne ABdrzewa były wcześniej implementowane ale słabo radzą one sobie z aktualizacjami, OCC usprawnia implementacje poprzez ograniczenie niepotrzebnego kopiowania węzłów, sortowania kluczy w liściach i inne utrudnienia powiązane z synchronizacja w stylu lock-free.
Stosy eliminacji - pozwalają pominąć wykluczające się operacje wątków współbieżnie działających na tym samym kluczu, klasycznie opiera się na spotkaniach parami wątków (rendezvous). Elim-ABtree wyklorzystuje publishing elimination czyli ostatnia modyfikacja liścia jest dostępna dla innych wątków. Bywa to szczególnie pomocne w w przypadku persistent memory bo ogranicza ilość zapisów. 

# Related work
## Rywale 
- lock-free external BST **NM14** 
- partially external balanced BST **BCCO10**
- lock-based external BST **DGT15**
- lock-free (a,b)-tree **LF-ABtree**
- lock-free B+tree **OpenBw-Tree**
- concurrent interpolation search tree **C-IST**
- splay tree-like **CBTree**
- concurrent splay skiplist **Splay-List** (dynamiczna wysokość indeksu)
- contention adapting search tree **CATree**

## Synchronizacja 
- **Pamięć transakcyjna** fizyczna wymaga specjalnego sprzętu, nie jest dostępna dla każdego, software'owa dodaje overhead. Zostały wykonane testy i synchronizacja poprzez transakcje nie sprawdza sie w tej strukturze w przypadku wysokiego contention.
- **Eliminacja** w przypadku contention pozwala wyeliminować wykluczające się operacje oczekujące na dostęp.Pierwsza wersja wspierająca liniowość została zaproponowana przez Hendlera, wykorzystuje tablicę deskrytporów oczekujących operacji. 
- **Combining** współbieżne operacje są zawsze wykonywane przez jeden wątek. Flat combining - wspólna lista operacji i zajecie zamka umożliwia przejrzenie listy opeartcji i wykoannie ich w odppowiedniej kolejności, pozwala to wprowadzić podobne optymalizacje jak w eliminacji. Flat combining wprowadza dużę opóźnienie w wykonywaniu operacji. Wprowadzono metodę flat comning na poziomie jednego liścia, okazało się działać wolniej niż publishing elimination ponieważ trzeba czekać na combiner.

# OCC-ABtree
## Semantyka
- **find(k)** zwraca wartość lub ⊥
- **insert(k, v)** zwraca wartość lub wstawia wartość i zwraca ⊥
- **delete(k)** usuwa i zwraca wartość lub zwraca ⊥
Możliwe jest dodanie scanów. 

## Struktury danych
3 rodzaje węzłów: liście, wewnętrzne i oznaczone wewnętrzne. 
Liście skłądują klucze i wartości w tablicach. KLucze w liściach są nieposortowane co przyśpiesza operacji zapisu. 
Wewnętrzne węzły przechowują k wskaźników na potomków i k-1 posortowanych kluczych routingu (k w implementacji miedzy 2 a 11). KLuczew routingu są stałe, zmienić mogą się odpowiadające im wskaźniki. Zmiana kluczy moze nastąpić poprzez podmianę węzła.
*Tagged* wewnetrzne węzły reprezentują tymczasowe niezrównoważenie drzewa. Oznaczony węzeł jest tworzony w przypadku przepełnienia węzła, w takim momencie węzeł jest dzielony na dwa i obie połówki są łączone oznaczonym węzłem nadrzędnym. Oznaczone węzły nie mogą być modyfikowane przez inne operacje, zostaną onę ostatecznie usunięte w procedurze *fixTagged*.
Każyd wezeł ma w sobie zamek typu MCS. W zamku MCS wątek dołącza do kolejki (zamek gwarantuje fifo) i kręci się na localnym bicie. Każda modyfikacja węzła wymaga zajecia jego zamka. Liśćie maja dodatkowe pole wersji, które pozwala określić czy liść jest aktualnie modyfikowany. Pozwsala to odczytywać wartośći z liścia bez zajmowania zamka (troche jak spinlock). Węzły mają również flagę *marked* który określa czy wezeł został wypięty z drzewa, wypięte węzły nigdy nie trafiają z powrotem do drzewa. 
Struktura *PathInfo* jest zwracana przez funkcję pomocniczą *search*, struktura zawiera kontekst meijsca gdzie zakończyło się przeszukiwanie drzewa. Kontekst ten to węzeł potomek, jego rodzic i dziadek, indeks potomka w tablicy rodzica oraz indeks rodzica w tablicy dziadka.

## Operacje
Funckja pomocnicza *search* przeszukuje drzewo w poszukiwaniu klucza lub węzła. W momencie kiedy trafi do liścia lub docelowego węzła zwraca ona kontekst. Funkcja *searchLeaf* odczytuje z liścia wartość powiązaną z kluczem, sprawdza przy tym czy liść nie został zmodyfikowany w trakcie odczytywania. Obie te funckje nie zajmują zamków. 

**find(k)** wywołuje *search* i *searchLeaf*, następnie zwraca wartość wywułania.
**delte(k)** wywułuje *search* i *searchLeaf*, następnie zajmuje zamek liścia, zmienia wartość klucza na ⊥ oraz zwraca poprzednią wartość. Jeśłi klucz nie istnieje lub został usunięty przed zajęciem zamka zwrócone zostaje ⊥. Jeśli usuniećie klucza zmieniajsza liczbę kluczy w węźle poniżej wartości progowej *a*, delete wywołuje funkcję *fixUnderfull*, która łączy węzeł z bliźniakiem.
**insert(k, v)** wywułuje *search* i *searchLeaf*, następnie zajmuje zamek i wstawia klucz z wartością do liścia. Jeśli klucz w liściu już się znajduje, zwraca jego wartość. Jeśli liść przepełni się w skutek wstawienia, blokowany jest rodzic liścia i podmienia się mu wskaźnik na liść adresem nowego węzłą oznaczonego (który wskazuje na rozłączony już liść), następnie wywoływana jest procedura *fixTagged* która usunie oznaczony węzeł.

## Balansowanie
**fixTagged** próbuje znaleźć oznaczony węzeł. Procedura może zakończyć się przedwcześnie jeśłi dany węzeł nie istnieje, taka sytuacja może wystąpić jeśłi węzeł został już usunięty przez inny wątek. Kiedy oznaczony węzeł zostanie znalezionych wątek podejmuje próbę zcalenia go z jego rodzicem tworząc nowy węzeł i podmienienie go za wskaźnika na rodzica rodzica u dziadka. Jeśli w wyniku zcalenia występuje przepełnienie, tworzony jest nowy oznaczony węzeł wskazujący na zawwartości rodzica i starego oznaczonego węzła.
**fixUnderfull** underfull nie dotyczy korzenia drzewa. Na podstawie ilośći wpisów w dwóch blizniakach (jeden jest undefull) podejmowana jest decyzja o scaleniu albo dystrybucji wpisów. W efekcie scalenia, węzeł wynikowy lub jego rodzic mogą stać się (pozostać) underfull, dlatego też *fixUnderfull* jest wywoływane również na tych węzłach.
 
# Elimination
Eliminacje są możliwe w przypadku współbieżnych operacji wykonywanych na tym samym kluczu. Operację nazywamy *trwającą* jeśli została ona wywołana a jeszcze się nie zakończyła. Jeśli zliniowana operacja *O* jest insertem: dla delete traktujemy go jako zliniowanego przed *O* i zwraca ⊥, zaś dla inserta zliniowany po *O* i zwraca wartość *O*. Jeśłi zliniowana operacja *O* jest deletem: dla delete traktujemy go jako zliniowanego po *O* i zwraca ⊥, dla inserta zostanie on zliniowany przed *O* i zwróci wartość usuniętą przez *O*. 

Elim-ABTree jest modyfikacją OCC-ABtree która wprowadza w każdym liściu *ElimRecord* czyli strukturę opisującą ostatnią modyfikację zawartośći liścia. Rekord składa się z klucza, wartości i wersji liścia. Rekord jest publikowany w trakcie modyfikacji liścia, tuż po pierwszym podniesieniu jego licznika wersja, więc pole wersji w rekordzie jest zawsze liczbą nieparzystą. 

## Insert
Operacja insert najpierw znajduje odpowiedni liść i optymistycznie wykonuje przeszukanie go. Jeśłi uda się odnaleźć wartość klcuza bez wykrytej modyfikacji to wartość jest zwracana, w przeciwnym wypadku podejmowana jest próba wyeliminowania operacji lub zajęcia zamka w liściu operacją *lockOrElim*. Na początku funcja pobiera początkowy numer wersji liścia, a następnie w pętli usiłuje pobrać najnowszy rekord w momencie po zakończeniu modyfikacji (aktywne czekanie). Jeśli najnowszy rekord dotyczy tego samego klucza i jego wersja jest większa lub równa początkowemu numeru wersji liścia to operacja *insert* może zostać wyeliminowana, w przeciwnym przypadku nastęþuje próba zajęcia zamka liścia, a jeśli ta się nie powiedzie to procedura pobierania najnowszego rekordu rusza na nowo. 

## Delete
Jedyna równica jest w zwracanej wartości, insert zwraca *val* z rekordu, delete zwraca ⊥.

# Linki
- [strona promotora](http://www.cs.utoronto.ca/~tabrown/)
- [repo promotora](https://bitbucket.org/trbot86/setbench/src/master/)
- [repo studenta](https://gitlab.com/SrivastavaAnubhav/srivastava_abtree)
- [praca dyplomowa](https://uwspace.uwaterloo.ca/bitstream/handle/10012/17269/Srivastava_Anubhav.pdf?sequence=1&isAllowed=y)
