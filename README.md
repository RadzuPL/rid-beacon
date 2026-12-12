🇵🇱 [Wersja polska](#wersja-polska)

# rid-beacon

Direct Remote ID **transmitters** for testing Remote ID receivers (for example
[esphome-rid](https://github.com/RadzuPL/esphome-rid)) and for experiments.

| Firmware | Hardware | Position | Transports |
|---|---|---|---|
| [`esp32/`](esp32) | ESP32, ESP32-S3, ESP32-C3, ESP32-C6 | **fake**: a circle around a point you choose | Wi-Fi beacon, Wi-Fi NAN, BLE 4 legacy, BLE 5 Long Range (not on classic ESP32) |
| [`nrf52840/`](nrf52840) | Pro Micro nRF52840 / nice!nano + GPS ATGM336H | **real**, from the GPS; nothing when there is no fix | BLE 4 legacy, BLE 5 Long Range |
| [`nrf52840/`](nrf52840), `sim` build | Pro Micro nRF52840 / nice!nano, no GPS | **fake**: a circle around a point you set over USB, height 0 m | BLE 4 legacy, BLE 5 Long Range |

> **Not a certified Remote ID module.** It does not make a drone compliant
> where Remote ID is required. Read [docs/remote-id.md](docs/remote-id.md#legal-notes-poland--eu)
> before you transmit anything outside your desk.

## Documentation

- [docs/remote-id.md](docs/remote-id.md): what Remote ID can carry: messages, fields, transports, rates, legal notes for Poland and the EU
- [docs/nrf52840-gps.md](docs/nrf52840-gps.md): nRF52840 + ATGM336H: wiring, why Zephyr, fix rules, console, LED
- [docs/esp32.md](docs/esp32.md): ESP32 bench beacon (fake drone)

## Quick start

Download the image from [Releases](../../releases/latest):

| File | Board | How to flash |
|---|---|---|
| `rid-beacon-nrf52840-promicro-v<version>.uf2` | Pro Micro nRF52840 / nice!nano + GPS (Adafruit UF2 bootloader) | double-tap RST, copy the file to the USB drive that appears |
| `rid-beacon-nrf52840-promicro-sim-v<version>.uf2` | the same board **without GPS** (simulated circle) | as above |
| `rid-beacon-<chip>-v<version>.bin` (esp32, esp32s3, esp32c3, esp32c6) | ESP32 board | [esptool-js](https://espressif.github.io/esptool-js/) in Chrome/Edge, offset `0x0` |
| `manifest.json`, `SHA256SUMS.txt` | – | version, size and SHA-256 of every image |

## Repository layout

| Path | What |
|---|---|
| `version.txt` | one version for all images |
| `esp32/` | ESP-IDF project, fake drone (history carried over from esphome-rid) |
| `nrf52840/` | Zephyr application, GPS beacon |
| `nrf52840/test_host/` | host tests of the NMEA parser and the fix rules |
| `components/opendroneid/` | [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c) (Apache-2.0, git submodule), used by both |
| `west.yml` | pins Zephyr for the nRF52840 build |
| `tools/make_manifest.py` | release helper |

Clone with submodules: `git clone --recursive`.

## Builds and releases

GitHub Actions builds every image on every push. Releases are automatic: bump
`version.txt` in a PR and merge it into `main`. CI then creates the tag
`v<version>` and publishes a release with all images (the version is in every
file name), `manifest.json` and `SHA256SUMS.txt`. Images of unreleased commits
are under Actions → *build* → *Artifacts*.

Build locally:

```sh
# ESP32 (ESP-IDF 5.5)
cd esp32 && idf.py set-target esp32c3 && idf.py build

# nRF52840 (Zephyr SDK installed), from the folder that contains rid-beacon/
west init -l rid-beacon && west update -n -o=--depth=1
west build -b promicro_nrf52840/nrf52840/uf2 -d build rid-beacon/nrf52840
# without GPS (simulated circle):
west build -b promicro_nrf52840/nrf52840/uf2 -d build-sim rid-beacon/nrf52840 -- -DEXTRA_CONF_FILE=sim.conf
```

## License

Apache License 2.0, see [LICENSE](LICENSE) and [NOTICE](NOTICE).

---

## Wersja polska

[↑ English version](#rid-beacon)

# rid-beacon

**Nadajniki** Direct Remote ID do testowania odbiorników Remote ID (np.
[esphome-rid](https://github.com/RadzuPL/esphome-rid)) i do eksperymentów.

| Firmware | Sprzęt | Pozycja | Transporty |
|---|---|---|---|
| [`esp32/`](esp32) | ESP32, ESP32-S3, ESP32-C3, ESP32-C6 | **fałszywa**: okrąg wokół wybranego punktu | Wi-Fi beacon, Wi-Fi NAN, BLE 4 legacy, BLE 5 Long Range (bez klasycznego ESP32) |
| [`nrf52840/`](nrf52840) | Pro Micro nRF52840 / nice!nano + GPS ATGM336H | **prawdziwa**, z GPS; bez fixa żadnej | BLE 4 legacy, BLE 5 Long Range |
| [`nrf52840/`](nrf52840), build `sim` | Pro Micro nRF52840 / nice!nano, bez GPS | **fałszywa**: okrąg wokół punktu ustawionego przez USB, wysokość 0 m | BLE 4 legacy, BLE 5 Long Range |

> **To nie jest certyfikowany moduł Remote ID.** Nie sprawia, że dron spełnia
> wymagania tam, gdzie Remote ID jest obowiązkowe. Zanim nadasz cokolwiek poza
> biurkiem, przeczytaj [docs/remote-id.md](docs/remote-id.md#uwagi-prawne-polska-i-ue).

## Dokumentacja

- [docs/remote-id.md](docs/remote-id.md#wersja-polska): co można nadawać w Remote ID: wiadomości, pola, transporty, częstotliwości, uwagi prawne dla Polski i UE
- [docs/nrf52840-gps.md](docs/nrf52840-gps.md#wersja-polska): nRF52840 + ATGM336H: połączenia, dlaczego Zephyr, zasady fixa, konsola, LED
- [docs/esp32.md](docs/esp32.md#wersja-polska): beacon testowy na ESP32 (fałszywy dron)

## Szybki start

Pobierz obraz z [Releases](../../releases/latest):

| Plik | Płytka | Jak wgrać |
|---|---|---|
| `rid-beacon-nrf52840-promicro-v<wersja>.uf2` | Pro Micro nRF52840 / nice!nano + GPS (bootloader Adafruit UF2) | dwa razy szybko RST, skopiuj plik na dysk USB, który się pojawi |
| `rid-beacon-nrf52840-promicro-sim-v<wersja>.uf2` | ta sama płytka **bez GPS** (symulowany okrąg) | jak wyżej |
| `rid-beacon-<chip>-v<wersja>.bin` (esp32, esp32s3, esp32c3, esp32c6) | płytka ESP32 | [esptool-js](https://espressif.github.io/esptool-js/) w Chrome/Edge, offset `0x0` |
| `manifest.json`, `SHA256SUMS.txt` | – | wersja, rozmiar i SHA-256 każdego obrazu |

## Układ repozytorium

| Ścieżka | Co |
|---|---|
| `version.txt` | jedna wersja dla wszystkich obrazów |
| `esp32/` | projekt ESP-IDF, fałszywy dron (historia przeniesiona z esphome-rid) |
| `nrf52840/` | aplikacja Zephyr, beacon z GPS |
| `nrf52840/test_host/` | testy parsera NMEA i zasad fixa uruchamiane na hoście |
| `components/opendroneid/` | [opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c) (Apache-2.0, submoduł git), wspólne dla obu |
| `west.yml` | przypina wersję Zephyra dla buildu nRF52840 |
| `tools/make_manifest.py` | pomocnik do release'ów |

Klonuj z submodułami: `git clone --recursive`.

## Buildy i release'y

GitHub Actions buduje wszystkie obrazy przy każdym pushu. Release'y robią się
same: podbij `version.txt` w PR i scal go do `main`. CI tworzy wtedy tag
`v<wersja>` i publikuje release ze wszystkimi obrazami (wersja jest w nazwie
każdego pliku), `manifest.json` i `SHA256SUMS.txt`. Obrazy niewydanych commitów
są w Actions → *build* → *Artifacts*.

Build lokalny:

```sh
# ESP32 (ESP-IDF 5.5)
cd esp32 && idf.py set-target esp32c3 && idf.py build

# nRF52840 (zainstalowane Zephyr SDK), z katalogu, w którym leży rid-beacon/
west init -l rid-beacon && west update -n -o=--depth=1
west build -b promicro_nrf52840/nrf52840/uf2 -d build rid-beacon/nrf52840
# bez GPS (symulowany okrąg):
west build -b promicro_nrf52840/nrf52840/uf2 -d build-sim rid-beacon/nrf52840 -- -DEXTRA_CONF_FILE=sim.conf
```

## Licencja

Apache License 2.0, patrz [LICENSE](LICENSE) i [NOTICE](NOTICE).
