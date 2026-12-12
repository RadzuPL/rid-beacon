🇵🇱 [Wersja polska](#wersja-polska)

# nRF52840 + ATGM336H GPS beacon

A Remote ID transmitter with a **real position** from a GPS module. Without a
valid fix it broadcasts no position at all.

## Hardware and the pin assumption

The pins in the request were "TX 017, RX 020, PPS 022". They are read as
**P0.17, P0.20 and P0.22**. These three are header pins of the **Pro Micro
nRF52840** form factor (nice!nano and its clones, often sold as "SuperMini
nRF52840"), which ship with the Adafruit UF2 bootloader. The firmware is built
for that board (`promicro_nrf52840/nrf52840/uf2`). If your board is a
different one, say which, and it gets its own build.

| ATGM336H | nRF52840 | Notes |
|---|---|---|
| VCC | 3.3 V (`VCC` pin) | the module accepts 3.3–5 V. On a nice!nano the `VCC` pin is switched by P0.13; the firmware leaves it on |
| GND | GND | |
| **TX** | **P0.17** | GPS → nRF (UART RX), 9600 baud |
| **RX** | **P0.20** | nRF → GPS (UART TX). Not used yet, wired for future configuration commands |
| **PPS** | **P0.22** | 1 pulse per second, only while the module has a fix |

Antenna: the ceramic patch faces the sky, with the ground plane under it, and
as far from the nRF52840's own antenna as the build allows.

## Why Zephyr

| Option | BLE 5 Long Range (Coded PHY) extended advertising | Verdict |
|---|---|---|
| **Zephyr (upstream), open-source BLE controller** | yes, two advertising sets (legacy + Coded) at once | **chosen**: the board is supported with the UF2 bootloader, CI builds it with the official GitHub action, no SoftDevice licence |
| nRF Connect SDK (Nordic's Zephyr + SoftDevice Controller) | yes, best tested | heavier toolchain; the code ports with small changes if ever needed |
| Arduino + Adafruit nRF52 (Bluefruit, SoftDevice S140) | the library does not expose extended advertising on Coded PHY | would need raw SoftDevice calls; no Long Range out of the box |

Zephyr version and modules are pinned in [`west.yml`](../west.yml).

## What it does

1. Reads NMEA (GGA, RMC, GSA from any talker: GP, GN, BD...) from the GPS
   UART. Checksums are verified, bad lines counted.
2. Decides whether the fix is usable. **All** of these must hold:
   - GGA and RMC of the **same second**, RMC status `A`, GGA quality ≥ 1
   - **3D fix** (GSA fix type 3) with altitude
   - at least **5 satellites** and **HDOP ≤ 4.0**
   - the epoch arrived less than **2.5 s** ago (GPS unplugged = stale)
   - optional: a PPS pulse within the last 1.5 s (`CONFIG_RID_GPS_REQUIRE_PPS`)
3. Captures the **takeoff point** from the first fix with HDOP ≤ 2.0 and at
   least 6 satellites. It is the "operator position" in the System message,
   because the pilot carries no GPS. It is kept **in RAM only** and is
   forgotten at power-off (or with `rid takeoff`).
4. Broadcasts:
   - **BLE 4 legacy** every 100 ms, the data changes every 200 ms in the order
     Location, Basic ID, Location, System, Location, Operator ID, Location,
     Self-ID. That gives Location at 2.5 Hz and every static message about
     every 1.6 s.
   - **BLE 5 Long Range** (Coded PHY) every 300 ms, a message pack (Basic ID,
     Location, Self-ID, System, Operator ID) refreshed every second.
   - both from the same static random address, +8 dBm.

### Without a fix

No position is invented, extrapolated or kept from an old fix.

| Message | Without a usable fix |
|---|---|
| Location | latitude/longitude **0/0** (the standard's "no value"), altitude, speed and direction "unknown", status undeclared. With `CONFIG_RID_NOFIX_SEND_UNKNOWN_LOCATION=n` it is not sent at all. |
| System | operator position from the takeoff point if one was captured, otherwise not sent until there is one |
| Basic ID, Self-ID, Operator ID | sent as usual |

esphome-rid already treats 0/0 as "no position".

### Fields from the GPS

| Location field | Source |
|---|---|
| Latitude, longitude | GGA |
| Geodetic altitude | GGA altitude + geoid separation (WGS84 ellipsoid) |
| Height above takeoff | geodetic altitude − takeoff altitude |
| Ground speed, track | RMC; track only above 0.5 m/s |
| Vertical speed | difference of consecutive altitudes, low-pass filtered |
| Pressure altitude | unknown (no barometer) |
| Horizontal / vertical accuracy | **estimate**: HDOP × 4 m / VDOP × 4 m (`CONFIG_RID_GPS_UERE_M`) |
| Timestamp | UTC time of the fix (GGA), tenths of a second after the hour |
| Timestamp accuracy | 0.1 s with PPS, 1.0 s without |
| Status | heuristic: airborne above 2 m/s or more than 5 m from takeoff altitude, otherwise ground |

### What PPS is for

At 1 Hz NMEA the time of each fix is already in the sentence, so PPS is not
needed for the position. It is used as an independent sign that the receiver
has a real fix (the ATGM336H pulses only then) and to report a timestamp
accuracy of 0.1 s. Without PPS wired the beacon still works.

## Flashing

1. Download `rid-beacon-nrf52840-promicro-v<version>.uf2` from Releases.
2. Connect the board over USB and short **RST to GND twice quickly** (or
   double-press the reset button). A USB drive appears (`NICENANO` or similar).
3. Open `INFO_UF2.TXT` on that drive. It must say **`SoftDevice: S140 6.1.1`**:
   the image starts at `0x26000`, which matches only that SoftDevice. With
   S140 7.x do not copy it (a separate build is needed).
4. Copy the `.uf2` file to it. The board restarts with the new firmware.

Updating the bootloader is optional (factory 0.6.x works). To do it, copy
`update-nice_nano_bootloader-<version>_nosd.uf2` from
[Adafruit_nRF52_Bootloader releases](https://github.com/adafruit/Adafruit_nRF52_Bootloader/releases)
to the drive the same way; `_nosd` keeps the SoftDevice. A board that shows no
drive at all has no bootloader: it needs an SWD programmer (J-Link, ST-Link,
Pico debugprobe) on the SWDIO/SWCLK pads and the full
`nice_nano_bootloader-<version>_s140_6.1.1.hex`.

## Console

The board shows up as a USB serial port. Open it with any terminal, for
example the [Web Serial terminal in Chrome or Edge](https://googlechromelabs.github.io/serial-terminal/)
(baud rate does not matter). The prompt is `rid>`.

| Command | What it does |
|---|---|
| `rid show` | current identity |
| `rid set uas_id <id>` | Basic ID, up to 20 characters (e.g. your module's CTA-2063-A serial) |
| `rid set id_type <0-4>` | 1 serial, 2 CAA registration, 3 UTM, 4 session |
| `rid set ua_type <0-15>` | 2 = multirotor |
| `rid set operator <id>` | your **public** operator number (16 characters, without `-xxx`). Without a value: not sent |
| `rid set self_id <text>` | up to 23 characters. Without a value: not sent |
| `rid set category <0-3>` / `rid set class <0-7>` | EU category / class (1 = C0 … 7 = C6) |
| `rid reset` | back to defaults |
| `rid gps` | fix status, satellites, HDOP/VDOP, PPS, takeoff, broadcast counters (no coordinates) |
| `rid nmea on` / `off` | echo raw NMEA (contains your position) |
| `rid tx off` / `on` | stop or resume broadcasting until reboot |
| `rid takeoff` | forget the takeoff point |

The identity is stored in the board's flash and survives restarts and
firmware updates. Nothing personal is compiled into the image.

## LED (P0.15)

| Pattern | Meaning |
|---|---|
| short blink every second | usable fix, broadcasting with position |
| fast blinking | no usable fix: broadcasting identity, no position |
| off | broadcasting stopped (`rid tx off`) |

## Build without GPS (simulated circle)

`rid-beacon-nrf52840-promicro-sim-v<version>.uf2` is for a bare board, like
the old ESP32 bench beacon: a **fake** drone circles a point you set, at
**0 m** (geodetic altitude and height above the point), radius 50 m, one lap
per minute, status airborne. The operator/takeoff point is the circle center.
Keep it on the desk, see [remote-id.md](remote-id.md#legal-notes-poland--eu).

Until a point is set, nothing is broadcast as a position (Location "unknown")
and the LED blinks fast. Set it over the USB console:

| Command | What it does |
|---|---|
| `rid sim offset <m>` | **set this first**: how far `rid pos` moves the point, 0–5000 m, stored in flash (default 500, 0 = exactly the point) |
| `rid pos <lat> <lon>` | moves that point by the offset **in a random direction** and stores only the result in flash; the typed point is neither stored nor printed |
| `rid pos <lat> <lon> <distance_m>` | the same with a one-off distance, 0–5000 m |
| `rid pos clear` | forget the point |
| `rid sim` | show center set or not, radius, height, offset |
| `rid sim radius <m>` / `rid sim height <m>` | change and store radius (0–5000) or height (−100…1000) |
| `rid gps` | in this build: the simulation status and broadcast counters |

The identity commands (`rid set ...`) work as in the GPS build. The settings
survive restarts and UF2 updates. The Location timestamp comes from uptime
(there is no real clock without GPS).

## Limits

- **No Wi-Fi** on the nRF52840, so no Wi-Fi beacon or NAN. For those use an
  ESP32 (a GPS version of the ESP32 firmware is possible later).
- Altitude from GPS only, typically ±5–10 m. A barometer (e.g. BMP390) would
  add pressure altitude.
- The accuracy fields are estimates from DOP, not measured.
- 1 Hz GPS. The ATGM336H can do up to 10 Hz (`$PCAS02` command); not used yet.
- Not a certified add-on, see [remote-id.md](remote-id.md#legal-notes-poland--eu).

## Building

```sh
# once: Zephyr SDK 1.0 with the arm-zephyr-eabi toolchain, west
west init -l rid-beacon && west update -n -o=--depth=1
west build -b promicro_nrf52840/nrf52840/uf2 -d build rid-beacon/nrf52840
# result: build/zephyr/zephyr.uf2
```

Options are in [`nrf52840/Kconfig`](../nrf52840/Kconfig) (`west build -t menuconfig`).
Host tests of the NMEA parser and the fix rules:

```sh
cc -Wall -Wextra -Werror -Inrf52840/src nrf52840/test_host/test_nmea.c \
   nrf52840/src/nmea.c nrf52840/src/fix.c -lm -o test_nmea && ./test_nmea
```

---

## Wersja polska

[↑ English version](#nrf52840--atgm336h-gps-beacon)

# Beacon nRF52840 + GPS ATGM336H

Nadajnik Remote ID z **prawdziwą pozycją** z modułu GPS. Bez poprawnego fixa
nie nadaje żadnej pozycji.

## Sprzęt i założenie co do pinów

W prośbie piny to „TX 017, RX 020, PPS 022”. Czytam je jako **P0.17, P0.20
i P0.22**. Te trzy to piny listwy płytek w formacie **Pro Micro nRF52840**
(nice!nano i klony, często sprzedawane jako „SuperMini nRF52840”), które mają
bootloader Adafruit UF2. Firmware jest budowany na tę płytkę
(`promicro_nrf52840/nrf52840/uf2`). Jeśli masz inną płytkę, napisz jaką,
a dostanie własny build.

| ATGM336H | nRF52840 | Uwagi |
|---|---|---|
| VCC | 3,3 V (pin `VCC`) | moduł przyjmuje 3,3–5 V. Na nice!nano pin `VCC` jest przełączany przez P0.13; firmware zostawia go włączonym |
| GND | GND | |
| **TX** | **P0.17** | GPS → nRF (RX UART), 9600 bodów |
| **RX** | **P0.20** | nRF → GPS (TX UART). Na razie nieużywany, podłączony pod przyszłe komendy konfiguracyjne |
| **PPS** | **P0.22** | 1 impuls na sekundę, tylko gdy moduł ma fix |

Antena: ceramiczny patch skierowany w niebo, z masą pod spodem, możliwie
daleko od własnej anteny nRF52840.

## Dlaczego Zephyr

| Opcja | Rozszerzone rozgłaszanie BLE 5 Long Range (Coded PHY) | Ocena |
|---|---|---|
| **Zephyr (upstream), otwarty kontroler BLE** | tak, dwa zestawy rozgłoszeń (legacy + Coded) naraz | **wybrany**: płytka jest wspierana razem z bootloaderem UF2, CI buduje ją oficjalną akcją GitHuba, bez licencji SoftDevice |
| nRF Connect SDK (Zephyr Nordica + SoftDevice Controller) | tak, najlepiej przetestowany | cięższy toolchain; kod da się przenieść z drobnymi zmianami, gdyby było trzeba |
| Arduino + Adafruit nRF52 (Bluefruit, SoftDevice S140) | biblioteka nie udostępnia rozszerzonego rozgłaszania na Coded PHY | trzeba by wołać SoftDevice bezpośrednio; bez Long Range od ręki |

Wersja Zephyra i moduły są przypięte w [`west.yml`](../west.yml).

## Co robi

1. Czyta NMEA (GGA, RMC, GSA od dowolnego nadawcy: GP, GN, BD...) z UART-u GPS.
   Sumy kontrolne są sprawdzane, złe linie liczone.
2. Decyduje, czy fix nadaje się do użycia. Muszą być spełnione **wszystkie**
   warunki:
   - GGA i RMC z **tej samej sekundy**, status RMC `A`, jakość GGA ≥ 1
   - **fix 3D** (typ fixa w GSA = 3) z wysokością
   - co najmniej **5 satelitów** i **HDOP ≤ 4,0**
   - epoka przyszła mniej niż **2,5 s** temu (odłączony GPS = nieaktualny fix)
   - opcjonalnie: impuls PPS w ciągu ostatnich 1,5 s (`CONFIG_RID_GPS_REQUIRE_PPS`)
3. Zapamiętuje **miejsce startu** z pierwszego fixa z HDOP ≤ 2,0 i co najmniej
   6 satelitami. To „pozycja operatora” w wiadomości System, bo pilot nie ma
   GPS. Jest trzymane **tylko w RAM** i znika po wyłączeniu (albo po
   `rid takeoff`).
4. Nadaje:
   - **BLE 4 legacy** co 100 ms, dane zmieniają się co 200 ms w kolejności
     Location, Basic ID, Location, System, Location, Operator ID, Location,
     Self-ID. Daje to Location z częstotliwością 2,5 Hz i każdą wiadomość stałą
     mniej więcej co 1,6 s.
   - **BLE 5 Long Range** (Coded PHY) co 300 ms, paczkę wiadomości (Basic ID,
     Location, Self-ID, System, Operator ID) odświeżaną co sekundę.
   - oba z tego samego statycznego adresu losowego, +8 dBm.

### Bez fixa

Żadna pozycja nie jest wymyślana, ekstrapolowana ani trzymana ze starego fixa.

| Wiadomość | Bez użytecznego fixa |
|---|---|
| Location | szerokość/długość **0/0** („brak wartości” według normy), wysokość, prędkość i kierunek „nieznane”, status nieokreślony. Z `CONFIG_RID_NOFIX_SEND_UNKNOWN_LOCATION=n` w ogóle nie jest wysyłana. |
| System | pozycja operatora z miejsca startu, jeśli zostało zapamiętane, inaczej wiadomość nie idzie, dopóki go nie ma |
| Basic ID, Self-ID, Operator ID | wysyłane normalnie |

esphome-rid już traktuje 0/0 jako „brak pozycji”.

### Pola z GPS

| Pole Location | Źródło |
|---|---|
| Szerokość, długość | GGA |
| Wysokość geodezyjna | wysokość z GGA + separacja geoidy (elipsoida WGS84) |
| Wysokość nad startem | wysokość geodezyjna − wysokość startu |
| Prędkość nad ziemią, kurs | RMC; kurs dopiero powyżej 0,5 m/s |
| Prędkość pionowa | różnica kolejnych wysokości, wygładzona filtrem |
| Wysokość ciśnieniowa | nieznana (brak barometru) |
| Dokładność pozioma / pionowa | **szacunek**: HDOP × 4 m / VDOP × 4 m (`CONFIG_RID_GPS_UERE_M`) |
| Znacznik czasu | czas UTC fixa (GGA), dziesiąte części sekundy od pełnej godziny |
| Dokładność znacznika czasu | 0,1 s z PPS, 1,0 s bez |
| Status | heurystyka: w powietrzu powyżej 2 m/s albo ponad 5 m od wysokości startu, inaczej na ziemi |

### Do czego jest PPS

Przy NMEA 1 Hz czas każdego fixa jest już w zdaniu, więc PPS nie jest
potrzebny do pozycji. Służy jako niezależny znak, że odbiornik ma prawdziwy fix
(ATGM336H daje impulsy tylko wtedy), i pozwala podać dokładność znacznika
czasu 0,1 s. Bez podłączonego PPS beacon też działa.

## Wgrywanie

1. Pobierz `rid-beacon-nrf52840-promicro-v<wersja>.uf2` z Releases.
2. Podłącz płytkę przez USB i **dwa razy szybko zewrzyj RST z GND** (albo
   dwa razy naciśnij reset). Pojawi się dysk USB (`NICENANO` lub podobny).
3. Otwórz `INFO_UF2.TXT` na tym dysku. Musi tam być **`SoftDevice: S140 6.1.1`**:
   obraz zaczyna się od `0x26000`, co pasuje tylko do tego SoftDevice'a. Przy
   S140 7.x nie kopiuj go (potrzebny osobny build).
4. Skopiuj na niego plik `.uf2`. Płytka sama się zrestartuje z nowym
   firmware'em.

Aktualizacja bootloadera jest opcjonalna (fabryczny 0.6.x działa). Żeby ją
zrobić, skopiuj w ten sam sposób plik `update-nice_nano_bootloader-<wersja>_nosd.uf2`
z [releases Adafruit_nRF52_Bootloader](https://github.com/adafruit/Adafruit_nRF52_Bootloader/releases);
`_nosd` zostawia SoftDevice. Płytka, która w ogóle nie pokazuje dysku, nie ma
bootloadera: potrzebny programator SWD (J-Link, ST-Link, Pico debugprobe) na
padach SWDIO/SWCLK i pełny `nice_nano_bootloader-<wersja>_s140_6.1.1.hex`.

## Konsola

Płytka widoczna jest jako port szeregowy USB. Otwórz go dowolnym terminalem,
np. [terminalem Web Serial w Chrome lub Edge](https://googlechromelabs.github.io/serial-terminal/)
(prędkość nie ma znaczenia). Znak zachęty to `rid>`.

| Komenda | Co robi |
|---|---|
| `rid show` | aktualna tożsamość |
| `rid set uas_id <id>` | Basic ID, do 20 znaków (np. numer seryjny CTA-2063-A modułu) |
| `rid set id_type <0-4>` | 1 numer seryjny, 2 rejestracja w urzędzie, 3 UTM, 4 sesja |
| `rid set ua_type <0-15>` | 2 = wielowirnikowiec |
| `rid set operator <id>` | Twój **jawny** numer operatora (16 znaków, bez `-xxx`). Bez wartości: nie jest nadawany |
| `rid set self_id <tekst>` | do 23 znaków. Bez wartości: nie jest nadawany |
| `rid set category <0-3>` / `rid set class <0-7>` | kategoria / klasa UE (1 = C0 … 7 = C6) |
| `rid reset` | powrót do ustawień domyślnych |
| `rid gps` | stan fixa, satelity, HDOP/VDOP, PPS, start, liczniki nadawania (bez współrzędnych) |
| `rid nmea on` / `off` | podgląd surowego NMEA (zawiera Twoją pozycję) |
| `rid tx off` / `on` | zatrzymanie lub wznowienie nadawania do restartu |
| `rid takeoff` | zapomnij miejsce startu |

Tożsamość jest zapisana we flashu płytki i przetrwa restart oraz aktualizację
firmware'u. Do obrazu nie jest wkompilowane nic osobistego.

## Dioda LED (P0.15)

| Wzór | Znaczenie |
|---|---|
| krótki błysk co sekundę | jest użyteczny fix, nadaje z pozycją |
| szybkie miganie | brak użytecznego fixa: nadaje tożsamość, bez pozycji |
| zgaszona | nadawanie zatrzymane (`rid tx off`) |

## Build bez GPS (symulowany okrąg)

`rid-beacon-nrf52840-promicro-sim-v<wersja>.uf2` jest na gołą płytkę, jak
dawny beacon testowy na ESP32: **fałszywy** dron krąży wokół ustawionego
punktu na wysokości **0 m** (geodezyjnej i nad punktem), promień 50 m, jedno
okrążenie na minutę, status w powietrzu. Punkt operatora/startu to środek
okręgu. Trzymaj go na biurku, patrz [remote-id.md](remote-id.md#uwagi-prawne-polska-i-ue).

Dopóki punkt nie jest ustawiony, żadna pozycja nie jest nadawana (Location
„nieznane”), a dioda szybko miga. Ustawiasz go przez konsolę USB:

| Komenda | Co robi |
|---|---|
| `rid sim offset <m>` | **ustaw najpierw**: o ile `rid pos` odsuwa punkt, 0–5000 m, zapisywane we flashu (domyślnie 500, 0 = dokładnie ten punkt) |
| `rid pos <lat> <lon>` | przesuwa ten punkt o to odsunięcie **w losowym kierunku** i zapisuje we flashu tylko wynik; wpisany punkt nie jest ani zapisywany, ani wypisywany |
| `rid pos <lat> <lon> <odległość_m>` | to samo z jednorazową odległością, 0–5000 m |
| `rid pos clear` | zapomnij punkt |
| `rid sim` | czy punkt jest ustawiony, promień, wysokość, odsunięcie |
| `rid sim radius <m>` / `rid sim height <m>` | zmiana i zapis promienia (0–5000) albo wysokości (−100…1000) |
| `rid gps` | w tym buildzie: stan symulacji i liczniki nadawania |

Komendy tożsamości (`rid set ...`) działają jak w buildzie z GPS. Ustawienia
przetrwają restart i aktualizację przez UF2. Znacznik czasu w Location bierze
się z czasu pracy płytki (bez GPS nie ma prawdziwego zegara).

## Ograniczenia

- nRF52840 **nie ma Wi-Fi**, więc nie ma Wi-Fi beacon ani NAN. Do tego służy
  ESP32 (wersja ESP32 z GPS jest możliwa później).
- Wysokość tylko z GPS, zwykle ±5–10 m. Barometr (np. BMP390) dodałby
  wysokość ciśnieniową.
- Pola dokładności to szacunek z DOP, nie pomiar.
- GPS 1 Hz. ATGM336H potrafi do 10 Hz (komenda `$PCAS02`); na razie nieużywane.
- To nie jest certyfikowany add-on, patrz [remote-id.md](remote-id.md#uwagi-prawne-polska-i-ue).

## Budowanie

```sh
# raz: Zephyr SDK 1.0 z toolchainem arm-zephyr-eabi, west
west init -l rid-beacon && west update -n -o=--depth=1
west build -b promicro_nrf52840/nrf52840/uf2 -d build rid-beacon/nrf52840
# wynik: build/zephyr/zephyr.uf2
```

Opcje są w [`nrf52840/Kconfig`](../nrf52840/Kconfig) (`west build -t menuconfig`).
Testy parsera NMEA i zasad fixa na hoście:

```sh
cc -Wall -Wextra -Werror -Inrf52840/src nrf52840/test_host/test_nmea.c \
   nrf52840/src/nmea.c nrf52840/src/fix.c -lm -o test_nmea && ./test_nmea
```
