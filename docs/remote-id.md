🇵🇱 [Wersja polska](#wersja-polska)

# What Remote ID can broadcast

A reference for building and testing Direct Remote ID transmitters. It covers
the message set shared by **ASTM F3411** (used in the US) and **ASD-STAN
EN 4709-002** (the EU means of compliance), the four broadcast transports and
what the law says about transmitting in Poland and the EU.

The authoritative texts are the standards themselves (paid) and the EU
regulations linked at the end. Field encodings below follow the open-source
reference implementation [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c)
(protocol version 2, F3411-22a), which this repository uses.

- [Message structure](#message-structure)
- [Message types and fields](#message-types-and-fields)
- [Transports](#transports)
- [Update rates](#update-rates)
- [What the EU and the US require](#what-the-eu-and-the-us-require)
- [What this repository transmits](#what-this-repository-transmits)
- [Legal notes (Poland / EU)](#legal-notes-poland--eu)
- [Sources](#sources)

## Message structure

Every message is exactly **25 bytes**:

| Byte | Content |
|---|---|
| 0 | high nibble: message type, low nibble: protocol version (2 = F3411-22a) |
| 1–24 | payload of that type |

Several messages can be wrapped in a **Message Pack** (type `0xF`): a 3-byte
header (type/version, single message size = 25, number of messages) followed by
up to 9 messages. Packs are used where a frame can hold more than 31 bytes: Wi-Fi
and BLE 5 extended advertising.

## Message types and fields

### 0x0 Basic ID: who the aircraft is

| Field | Values |
|---|---|
| ID type | 0 none, 1 **serial number** (ANSI/CTA-2063-A), 2 CAA registration ID, 3 UTM-assigned UUID, 4 specific session ID |
| UA type | 0 none, 1 aeroplane, 2 helicopter or multirotor, 3 gyroplane, 4 hybrid lift (VTOL), 5 ornithopter, 6 glider, 7 kite, 8 free balloon, 9 captive balloon, 10 airship, 11 free fall / parachute, 12 rocket, 13 tethered powered aircraft, 14 ground obstacle, 15 other |
| UAS ID | up to 20 ASCII characters |

A transmitter may send two Basic ID messages, for example a serial number and
a session ID. The CTA-2063-A serial number is a 4-character manufacturer code
(assigned by ICAO), one character for the length, then up to 15 characters.

### 0x1 Location/Vector: where it is and how it moves

| Field | Encoding | Unknown |
|---|---|---|
| Status | 0 undeclared, 1 ground, 2 airborne, 3 emergency, 4 Remote ID system failure | 0 |
| Direction | track over ground, 0–359°, clockwise from true north | 361 |
| Horizontal speed | 0.25 m/s steps up to 63.75 m/s, then 0.75 m/s steps up to 254.25 m/s | 255 |
| Vertical speed | 0.5 m/s steps, ±62 m/s, up positive | 63 |
| Latitude, longitude | int32, 1e-7 degree (about 1 cm) | **0 / 0** |
| Pressure altitude | 0.5 m steps, −1000 to 31767.5 m, standard atmosphere | −1000 |
| Geodetic altitude | same encoding, height above the **WGS84 ellipsoid** (not sea level) | −1000 |
| Height | same encoding, above takeoff or above ground (flag) | −1000 |
| Horizontal accuracy | enum: <18.52 km … <10 m, <3 m, <1 m | 0 |
| Vertical accuracy | enum: <150 m … <10 m, <3 m, <1 m | 0 |
| Barometric altitude accuracy | same as vertical | 0 |
| Speed accuracy | enum: <10, <3, <1, <0.3 m/s | 0 |
| Timestamp | tenths of a second since the start of the current UTC hour | 0xFFFF |
| Timestamp accuracy | 0.1 s steps, 0.1–1.5 s | 0 |

Latitude and longitude 0/0 mean "no position". A receiver must not draw a
point there. GPS receivers give height above mean sea level plus the geoid
separation (NMEA GGA). Geodetic altitude is their sum.

### 0x2 Authentication: optional signature

| Field | Values |
|---|---|
| Auth type | 0 none, 1 UAS ID signature, 2 operator ID signature, 3 message set signature, 4 authentication provided by Network Remote ID, 5 specific authentication method, 0xA–0xF private use |
| Page | 0–15; page 0 carries the page count, length and a timestamp (seconds since 2019-01-01 00:00 UTC) |
| Data | 17 bytes on page 0, 23 bytes on the other pages, at most 255 bytes in total |

Neither the EU nor the US requires it today. A signature is useful only if
receivers know the public key, so this repository does not send it.

### 0x3 Self-ID: free text

| Field | Values |
|---|---|
| Description type | 0 text, 1 emergency description, 2 extended status, 201–255 private |
| Description | up to 23 ASCII characters, for example a flight purpose |

### 0x4 System: operator and flight area

| Field | Values |
|---|---|
| Operator location type | 0 takeoff point, 1 live GNSS (the pilot's own position), 2 fixed location |
| Classification type | 0 undeclared, 1 **EU** (enables the next two fields) |
| Category (EU) | 0 undeclared, 1 open, 2 specific, 3 certified |
| Class (EU) | 0 undeclared, 1–7 = C0–C6 |
| Operator latitude, longitude | int32, 1e-7 degree, 0/0 = unknown |
| Operator altitude | geodetic, 0.5 m steps |
| Area count, radius, ceiling, floor | for swarms or an area of operation; count 1 and radius 0 for a single aircraft |
| Timestamp | seconds since 2019-01-01 00:00 UTC |

### 0x5 Operator ID: who flies

| Field | Values |
|---|---|
| Operator ID type | 0 = operator ID (the CAA registration), 201–255 private |
| Operator ID | up to 20 ASCII characters |

**EU format.** The registration number has 16 public characters (country code
`POL`, 12 characters, 1 checksum character) and a 3-character secret part,
shown as `POLxxxxxxxxxxxxx-xxx`. The checksum is calculated over the public
part and the secret, so a receiver can be checked against the full number.
Only the **16 public characters** are broadcast, never the secret part.

## Transports

All four transports carry the same 25-byte messages.

| Transport | Frame | Payload | Typical range |
|---|---|---|---|
| **BLE 4 legacy** | non-connectable advertisement `ADV_NONCONN_IND` on channels 37/38/39 | AD type `0x16` (Service Data), UUID `0xFFFA` (ASTM), app code `0x0D`, 1-byte counter, **one message** (31 bytes in total). The transmitter rotates through the message types. | 100–300 m |
| **BLE 5 Long Range** | extended advertising on **Coded PHY** (S=8), primary and secondary channel | the same header, then a **message pack** in the auxiliary packet | 500 m – 1 km+ |
| **Wi-Fi NAN** | NAN service discovery frame (action frame), service ID = hash of `org.opendroneid.remoteid` | message pack | 300 m – 1 km |
| **Wi-Fi beacon** | 802.11 beacon, vendor-specific element with OUI `FA:0B:BC`, type `0x0D` | message pack | 300 m – 1 km |

Notes:

- **BLE 4 and BLE 5 use the same Bluetooth address** for one aircraft, so
  receivers merge them. F3411 asks for a random static address that may change
  between flights.
- Wi-Fi NAN runs on channel 6 (2.4 GHz) or 149 (5 GHz). Wi-Fi beacon may use
  any channel, so a receiver has to hop. Neither needs a connection or an
  access point.
- Phones: iOS receives only Bluetooth. Android receives Wi-Fi NAN and BLE Long
  Range only if the chipset supports them (OpenDroneID OSM shows this).
- The ranges are rough field values for small antennas and line of sight.
  Receiver sensitivity and antennas matter more than the transport.
- **Network Remote ID** (over the internet, U-space) is a different system.
  It is not broadcast and not covered here.

## Update rates

| What | F3411 / EN 4709-002 |
|---|---|
| Location/Vector | at least **1 per second** (BLE legacy: the Location message itself at ≥ 1 Hz) |
| Position latency | the reported position is at most about 1 s old |
| Static messages (Basic ID, System, Operator ID, Self-ID) | at least every **3 s** |
| Message pack (BLE 5 / Wi-Fi) | at least 1 per second |

## What the EU and the US require

| Data | EU, class C1–C3, C5, C6 and the add-on (Reg. 2019/945) | US, FAA Part 89 |
|---|---|---|
| Operator registration number | **yes** (public part) | no |
| UAS serial number (CTA-2063-A) | yes | yes (or session ID) |
| UA position and height | yes, height above takeoff or ground | yes, geometric altitude |
| Track and ground speed | yes | yes (velocity) |
| Operator position | yes, or the takeoff point if not available | yes, control station position and altitude |
| Time | yes | yes |
| Emergency status | yes, for class-marked drones | yes |
| Self-ID, Authentication | optional | optional |

## What this repository transmits

The nRF52840 `sim` build (no GPS) sends the same as the GPS build, but its
Location is a 50 m circle at 0 m around a point set over USB.

| Message | ESP32 bench beacon (fake) | nRF52840 + GPS |
|---|---|---|
| Basic ID | `TEST-RID-BEACON-01`, serial number, multirotor | configurable over USB, default `RIDB-<chip ID>` |
| Location | circle of 50 m at 30 m height | GPS fix only; without a fix every field "unknown" |
| Self-ID | `rid-beacon bench test` | configurable, default `rid-beacon test` |
| System | operator at the circle center, EU open C1 | takeoff point (first good fix), EU class/category configurable |
| Operator ID | `TEST-OPERATOR` | your public operator number if you set it, otherwise not sent |
| Authentication | no | no |
| Transports | Wi-Fi beacon, Wi-Fi NAN, BLE 4, BLE 5 LR | BLE 4, BLE 5 LR (the nRF52840 has no Wi-Fi) |

## Legal notes (Poland / EU)

This is a summary for orientation, **not legal advice**. Check the current
rules on the [ULC drone pages](https://ulc.gov.pl) before you fly or transmit.

**Who has to broadcast.** Since 1 January 2024 Direct Remote ID is required
for drones with class marks **C1, C2, C3, C5, C6** and for operations in the
specific category below 120 m. Exempt are, among others, **C0** and C4 drones,
privately built drones flown in subcategories A1/A3, and drones without class
mark placed on the market before 2024 and flown in A1/A3. A DJI Neo (C0) does
not have to broadcast and most likely does not.

**An add-on is a product, not a DIY board.** Regulation 2019/945, Part 6
describes the "direct remote identification add-on". It needs a CTA-2063-A
serial number, must take the operator registration number and check its
integrity, must broadcast in real time for the whole flight over an open
protocol, must resist tampering, and is placed on the market with the
EU conformity procedure. **rid-beacon meets none of the product
requirements.** Where your flight requires Remote ID, rid-beacon does not
make it legal.

**Do not broadcast false identities or positions.** Remote ID is read by the
police, the border guard and airport counter-drone systems. A fake drone or
someone else's operator number in the air can trigger a response and can be
treated as misleading them. The ESP32 beacon broadcasts a fake position: keep
it on the desk, at low power, and switch it off after the test. Use only your
own operator number.

**Radio.** All transports use the 2.4 GHz ISM band. The harmonised limit
(ETSI EN 300 328) is 100 mW (20 dBm) EIRP. The nRF52840 at +8 dBm with a small
antenna is well below that. An ESP32 can reach the limit, which is why the
bench beacon defaults to 2 dBm. In Poland licence-free use of the band is
allowed for equipment that meets these conditions. A self-built transmitter is
your responsibility.

**Privacy.** Remote ID is public by design. Anyone with a phone sees the
aircraft position, the takeoff or pilot position and the operator number. The
nRF52840 beacon broadcasts its real position, so do not leave it running at
home if that matters to you.

## Sources

- [Commission Delegated Regulation (EU) 2019/945](https://eur-lex.europa.eu/eli/reg_del/2019/945/2025-05-01/eng/pdf): class requirements, Part 6 add-on
- [Commission Implementing Regulation (EU) 2019/947](https://eur-lex.europa.eu/eli/reg_impl/2019/947/2025-05-01/eng): operations, registration
- [UK CAA text of Part 6 (same content as the EU original)](https://regulatorylibrary.caa.co.uk/2019-945/Content/Regs/PART%206%20-%20Requirements%20for%20a%20direct%20remote%20identification%20add-on.htm)
- [EASA: Remote identification will become mandatory](https://www.easa.europa.eu/en/document-library/general-publications/remote-identification-will-become-mandatory-drones-across)
- [dlapilota.pl: zdalna identyfikacja dronów](https://dlapilota.pl/wiadomosci/polska/drony-zdalna-identyfikacja)
- [ASD-STAN EN 4709-002](https://knowledge.bsigroup.com/products/aerospace-series-unmanned-aircraft-systems-direct-remote-identification), ASTM F3411-22a (paid)
- [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c): reference encoder and decoder

---

## Wersja polska

[↑ English version](#what-remote-id-can-broadcast)

# Co można nadawać w Remote ID

Ściągawka do budowy i testowania nadajników Direct Remote ID. Obejmuje zestaw
wiadomości wspólny dla **ASTM F3411** (USA) i **ASD-STAN EN 4709-002**
(środek spełnienia wymagań w UE), cztery transporty rozgłoszeniowe oraz to, co
mówią przepisy o nadawaniu w Polsce i UE.

Wiążące są same normy (płatne) i rozporządzenia UE podlinkowane na końcu.
Kodowanie pól poniżej odpowiada otwartej implementacji referencyjnej
[opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c)
(wersja protokołu 2, F3411-22a), której używa to repozytorium.

- [Budowa wiadomości](#budowa-wiadomości)
- [Typy wiadomości i pola](#typy-wiadomości-i-pola)
- [Transporty](#transporty)
- [Częstotliwość nadawania](#częstotliwość-nadawania)
- [Co wymagają UE i USA](#co-wymagają-ue-i-usa)
- [Co nadaje to repozytorium](#co-nadaje-to-repozytorium)
- [Uwagi prawne (Polska i UE)](#uwagi-prawne-polska-i-ue)
- [Źródła](#źródła)

## Budowa wiadomości

Każda wiadomość ma dokładnie **25 bajtów**:

| Bajt | Zawartość |
|---|---|
| 0 | starsza połówka: typ wiadomości, młodsza: wersja protokołu (2 = F3411-22a) |
| 1–24 | treść danego typu |

Kilka wiadomości można zapakować w **Message Pack** (typ `0xF`): 3 bajty
nagłówka (typ/wersja, rozmiar pojedynczej wiadomości = 25, liczba wiadomości)
i do 9 wiadomości. Paczek używa się tam, gdzie ramka mieści więcej niż 31
bajtów: w Wi-Fi i w rozszerzonym rozgłaszaniu BLE 5.

## Typy wiadomości i pola

### 0x0 Basic ID: co to za statek

| Pole | Wartości |
|---|---|
| Typ ID | 0 brak, 1 **numer seryjny** (ANSI/CTA-2063-A), 2 rejestracja nadana przez urząd lotnictwa, 3 UUID nadany przez UTM, 4 identyfikator sesji |
| Typ statku | 0 brak, 1 samolot, 2 śmigłowiec lub wielowirnikowiec, 3 wiatrakowiec, 4 hybryda VTOL, 5 ornitopter, 6 szybowiec, 7 latawiec, 8 balon wolny, 9 balon na uwięzi, 10 sterowiec, 11 swobodny spadek / spadochron, 12 rakieta, 13 statek na uwięzi z napędem, 14 przeszkoda naziemna, 15 inny |
| UAS ID | do 20 znaków ASCII |

Nadajnik może wysyłać dwie wiadomości Basic ID, np. numer seryjny i ID sesji.
Numer seryjny CTA-2063-A to 4-znakowy kod producenta (nadawany przez ICAO),
jeden znak długości, potem do 15 znaków.

### 0x1 Location/Vector: gdzie jest i jak się porusza

| Pole | Kodowanie | Nieznane |
|---|---|---|
| Status | 0 nieokreślony, 1 na ziemi, 2 w powietrzu, 3 sytuacja awaryjna, 4 awaria systemu Remote ID | 0 |
| Kierunek | kurs nad ziemią, 0–359°, zgodnie z ruchem wskazówek od północy geograficznej | 361 |
| Prędkość pozioma | kroki 0,25 m/s do 63,75 m/s, dalej kroki 0,75 m/s do 254,25 m/s | 255 |
| Prędkość pionowa | kroki 0,5 m/s, ±62 m/s, w górę dodatnia | 63 |
| Szerokość, długość | int32, 1e-7 stopnia (ok. 1 cm) | **0 / 0** |
| Wysokość ciśnieniowa | kroki 0,5 m, −1000 do 31767,5 m, atmosfera wzorcowa | −1000 |
| Wysokość geodezyjna | to samo kodowanie, wysokość nad **elipsoidą WGS84** (nie nad poziomem morza) | −1000 |
| Wysokość względna | to samo kodowanie, nad miejscem startu albo nad terenem (flaga) | −1000 |
| Dokładność pozioma | enum: <18,52 km … <10 m, <3 m, <1 m | 0 |
| Dokładność pionowa | enum: <150 m … <10 m, <3 m, <1 m | 0 |
| Dokładność wysokości barometrycznej | jak pionowa | 0 |
| Dokładność prędkości | enum: <10, <3, <1, <0,3 m/s | 0 |
| Znacznik czasu | dziesiąte części sekundy od początku bieżącej godziny UTC | 0xFFFF |
| Dokładność znacznika czasu | kroki 0,1 s, 0,1–1,5 s | 0 |

Szerokość i długość 0/0 znaczą „brak pozycji”. Odbiornik nie może rysować tam
punktu. Odbiorniki GPS podają wysokość nad poziomem morza i separację geoidy
(NMEA GGA). Wysokość geodezyjna to ich suma.

### 0x2 Authentication: opcjonalny podpis

| Pole | Wartości |
|---|---|
| Typ uwierzytelnienia | 0 brak, 1 podpis UAS ID, 2 podpis ID operatora, 3 podpis zestawu wiadomości, 4 uwierzytelnienie przez Network Remote ID, 5 metoda specyficzna, 0xA–0xF do użytku prywatnego |
| Strona | 0–15; strona 0 niesie liczbę stron, długość i znacznik czasu (sekundy od 2019-01-01 00:00 UTC) |
| Dane | 17 bajtów na stronie 0, 23 bajty na pozostałych, łącznie najwyżej 255 bajtów |

Ani UE, ani USA tego dziś nie wymagają. Podpis ma sens tylko wtedy, gdy
odbiorniki znają klucz publiczny, więc to repozytorium go nie wysyła.

### 0x3 Self-ID: dowolny tekst

| Pole | Wartości |
|---|---|
| Typ opisu | 0 tekst, 1 opis sytuacji awaryjnej, 2 rozszerzony status, 201–255 prywatne |
| Opis | do 23 znaków ASCII, np. cel lotu |

### 0x4 System: operator i obszar lotu

| Pole | Wartości |
|---|---|
| Typ lokalizacji operatora | 0 miejsce startu, 1 bieżący GNSS (pozycja pilota), 2 stała lokalizacja |
| Typ klasyfikacji | 0 nieokreślony, 1 **UE** (włącza dwa następne pola) |
| Kategoria (UE) | 0 nieokreślona, 1 otwarta, 2 szczególna, 3 certyfikowana |
| Klasa (UE) | 0 nieokreślona, 1–7 = C0–C6 |
| Szerokość, długość operatora | int32, 1e-7 stopnia, 0/0 = nieznane |
| Wysokość operatora | geodezyjna, kroki 0,5 m |
| Liczba, promień, pułap, dolna granica obszaru | dla roju lub obszaru operacji; dla jednego statku liczba 1 i promień 0 |
| Znacznik czasu | sekundy od 2019-01-01 00:00 UTC |

### 0x5 Operator ID: kto leci

| Pole | Wartości |
|---|---|
| Typ ID operatora | 0 = ID operatora (rejestracja w urzędzie), 201–255 prywatne |
| ID operatora | do 20 znaków ASCII |

**Format UE.** Numer rejestracyjny ma 16 znaków jawnych (kod kraju `POL`,
12 znaków, 1 znak kontrolny) i 3-znakową część tajną, zapisywaną jako
`POLxxxxxxxxxxxxx-xxx`. Znak kontrolny liczy się z części jawnej i tajnej, więc
pełny numer da się sprawdzić przy wpisywaniu. Nadaje się tylko **16 znaków
jawnych**, nigdy części tajnej.

## Transporty

Wszystkie cztery transporty niosą te same 25-bajtowe wiadomości.

| Transport | Ramka | Zawartość | Typowy zasięg |
|---|---|---|---|
| **BLE 4 legacy** | rozgłoszenie bez połączenia `ADV_NONCONN_IND` na kanałach 37/38/39 | typ AD `0x16` (Service Data), UUID `0xFFFA` (ASTM), kod aplikacji `0x0D`, 1 bajt licznika, **jedna wiadomość** (razem 31 bajtów). Nadajnik nadaje typy wiadomości na zmianę. | 100–300 m |
| **BLE 5 Long Range** | rozszerzone rozgłaszanie na **Coded PHY** (S=8), kanał główny i pomocniczy | ten sam nagłówek, potem **paczka wiadomości** w pakiecie pomocniczym | 500 m – 1 km i więcej |
| **Wi-Fi NAN** | ramka NAN service discovery (ramka akcji), service ID = skrót `org.opendroneid.remoteid` | paczka wiadomości | 300 m – 1 km |
| **Wi-Fi beacon** | beacon 802.11, element producenta z OUI `FA:0B:BC`, typ `0x0D` | paczka wiadomości | 300 m – 1 km |

Uwagi:

- **BLE 4 i BLE 5 używają tego samego adresu Bluetooth** dla jednego statku,
  więc odbiorniki je łączą. F3411 zaleca losowy adres statyczny, który może się
  zmieniać między lotami.
- Wi-Fi NAN działa na kanale 6 (2,4 GHz) albo 149 (5 GHz). Wi-Fi beacon może
  być na dowolnym kanale, więc odbiornik musi skakać po kanałach. Żaden z nich
  nie potrzebuje połączenia ani punktu dostępowego.
- Telefony: iOS odbiera tylko Bluetooth. Android odbiera Wi-Fi NAN i BLE Long
  Range tylko wtedy, gdy wspiera je chipset (OpenDroneID OSM to pokazuje).
- Zasięgi to przybliżone wartości z terenu dla małych anten i widoczności
  bezpośredniej. Czułość odbiornika i anteny znaczą więcej niż sam transport.
- **Network Remote ID** (przez internet, U-space) to osobny system. Nie jest
  rozgłaszany i nie jest tu opisany.

## Częstotliwość nadawania

| Co | F3411 / EN 4709-002 |
|---|---|
| Location/Vector | co najmniej **1 na sekundę** (BLE legacy: sama wiadomość Location ≥ 1 Hz) |
| Opóźnienie pozycji | podana pozycja ma najwyżej ok. 1 s |
| Wiadomości stałe (Basic ID, System, Operator ID, Self-ID) | co najmniej co **3 s** |
| Paczka wiadomości (BLE 5 / Wi-Fi) | co najmniej 1 na sekundę |

## Co wymagają UE i USA

| Dane | UE, klasy C1–C3, C5, C6 i moduł add-on (rozp. 2019/945) | USA, FAA Part 89 |
|---|---|---|
| Numer rejestracyjny operatora | **tak** (część jawna) | nie |
| Numer seryjny UAS (CTA-2063-A) | tak | tak (albo ID sesji) |
| Pozycja i wysokość statku | tak, wysokość nad startem lub terenem | tak, wysokość geometryczna |
| Kurs i prędkość nad ziemią | tak | tak (prędkość) |
| Pozycja operatora | tak, a gdy niedostępna, miejsce startu | tak, pozycja i wysokość stacji sterowania |
| Czas | tak | tak |
| Status awaryjny | tak, dla dronów z klasą | tak |
| Self-ID, Authentication | opcjonalnie | opcjonalnie |

## Co nadaje to repozytorium

Build `sim` na nRF52840 (bez GPS) nadaje to samo co build z GPS, ale jego
Location to okrąg 50 m na wysokości 0 m wokół punktu ustawionego przez USB.

| Wiadomość | Beacon testowy ESP32 (fałszywy) | nRF52840 + GPS |
|---|---|---|
| Basic ID | `TEST-RID-BEACON-01`, numer seryjny, wielowirnikowiec | ustawiane przez USB, domyślnie `RIDB-<ID układu>` |
| Location | okrąg 50 m na wysokości 30 m | tylko z fixa GPS; bez fixa wszystkie pola „nieznane” |
| Self-ID | `rid-beacon bench test` | ustawiane, domyślnie `rid-beacon test` |
| System | operator w środku okręgu, UE otwarta C1 | miejsce startu (pierwszy dobry fix), klasa i kategoria UE ustawiane |
| Operator ID | `TEST-OPERATOR` | Twój jawny numer operatora, jeśli go ustawisz, inaczej nie jest nadawany |
| Authentication | nie | nie |
| Transporty | Wi-Fi beacon, Wi-Fi NAN, BLE 4, BLE 5 LR | BLE 4, BLE 5 LR (nRF52840 nie ma Wi-Fi) |

## Uwagi prawne (Polska i UE)

To skrót do orientacji, **nie porada prawna**. Zanim polecisz albo coś
nadasz, sprawdź aktualne przepisy na [stronach ULC o dronach](https://ulc.gov.pl).

**Kto musi nadawać.** Od 1 stycznia 2024 Direct Remote ID jest wymagane dla
dronów z oznaczeniem klasy **C1, C2, C3, C5, C6** oraz w operacjach kategorii
szczególnej poniżej 120 m. Zwolnione są m.in. drony **C0** i C4, drony
zbudowane prywatnie latające w podkategoriach A1/A3 oraz drony bez klasy
wprowadzone na rynek przed 2024 i latające w A1/A3. DJI Neo (C0) nie musi
nadawać i najpewniej nie nadaje.

**Add-on to produkt, nie płytka DIY.** Rozporządzenie 2019/945, część 6,
opisuje „moduł dodatkowy do bezpośredniej zdalnej identyfikacji”. Musi mieć
numer seryjny CTA-2063-A, przyjmować numer rejestracyjny operatora i sprawdzać
jego spójność, nadawać w czasie rzeczywistym przez cały lot otwartym
protokołem, utrudniać manipulację i być wprowadzony na rynek z unijną
procedurą zgodności. **rid-beacon nie spełnia żadnego z wymagań
produktowych.** Jeśli Twój lot wymaga Remote ID, rid-beacon nie czyni go
legalnym.

**Nie nadawaj fałszywej tożsamości ani pozycji.** Remote ID czytają policja,
Straż Graniczna i systemy antydronowe lotnisk. Fałszywy dron albo cudzy numer
operatora w eterze może wywołać reakcję i może zostać uznany za wprowadzanie
ich w błąd. Beacon ESP32 nadaje fałszywą pozycję: trzymaj go na biurku, przy
małej mocy, i wyłącz po teście. Używaj wyłącznie własnego numeru operatora.

**Radio.** Wszystkie transporty działają w paśmie ISM 2,4 GHz.
Zharmonizowany limit (ETSI EN 300 328) to 100 mW (20 dBm) EIRP. nRF52840 przy
+8 dBm z małą anteną jest daleko poniżej. ESP32 potrafi dojść do limitu,
dlatego beacon testowy domyślnie nadaje z mocą 2 dBm. W Polsce pasmo można
używać bez pozwolenia urządzeniami spełniającymi te warunki. Za samodzielnie
zbudowany nadajnik odpowiadasz sam.

**Prywatność.** Remote ID jest z założenia publiczne. Każdy z telefonem widzi
pozycję statku, miejsce startu lub pilota i numer operatora. Beacon nRF52840
nadaje swoją prawdziwą pozycję, więc nie zostawiaj go włączonego w domu, jeśli
to dla Ciebie ważne.

## Źródła

- [Rozporządzenie delegowane Komisji (UE) 2019/945](https://eur-lex.europa.eu/eli/reg_del/2019/945/2025-05-01/eng/pdf): wymagania dla klas, część 6 o module add-on
- [Rozporządzenie wykonawcze Komisji (UE) 2019/947](https://eur-lex.europa.eu/eli/reg_impl/2019/947/2025-05-01/eng): operacje, rejestracja
- [Tekst części 6 w bibliotece UK CAA (treść jak w oryginale UE)](https://regulatorylibrary.caa.co.uk/2019-945/Content/Regs/PART%206%20-%20Requirements%20for%20a%20direct%20remote%20identification%20add-on.htm)
- [EASA: Remote identification will become mandatory](https://www.easa.europa.eu/en/document-library/general-publications/remote-identification-will-become-mandatory-drones-across)
- [dlapilota.pl: zdalna identyfikacja dronów](https://dlapilota.pl/wiadomosci/polska/drony-zdalna-identyfikacja)
- [ASD-STAN EN 4709-002](https://knowledge.bsigroup.com/products/aerospace-series-unmanned-aircraft-systems-direct-remote-identification), ASTM F3411-22a (płatne)
- [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c): referencyjny koder i dekoder
