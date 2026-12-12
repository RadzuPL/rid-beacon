🇵🇱 [Wersja polska poniżej](#wersja-polska)

## rid-beacon __VERSION__

Remote ID test transmitters. **Not certified Remote ID modules**: read the
[legal notes](__TREE__/docs/remote-id.md#legal-notes-poland--eu) first.

| File | Board | How to flash |
|---|---|---|
| `rid-beacon-nrf52840-promicro-__VERSION__.uf2` | Pro Micro nRF52840 / nice!nano + GPS ATGM336H (TX→P0.17, RX←P0.20, PPS→P0.22) | double-tap RST, copy the file to the USB drive |
| `rid-beacon-nrf52840-promicro-sim-__VERSION__.uf2` | the same board **without GPS** | as above. **Fake drone, desk only**: circle around a point set with `rid pos` over USB |
| `rid-beacon-esp32s3-__VERSION__.bin`, `-esp32c3-`, `-esp32c6-` | ESP32-S3 / C3 / C6 | [esptool-js](https://espressif.github.io/esptool-js/), offset `0x0`. **Fake drone, desk only**, all four transports |
| `rid-beacon-esp32-__VERSION__.bin` | classic ESP32 | as above, without BLE Long Range |
| `manifest.json`, `SHA256SUMS.txt` | – | version, size, SHA-256 |

Docs: [nRF52840 + GPS](__TREE__/docs/nrf52840-gps.md) ·
[ESP32 bench beacon](__TREE__/docs/esp32.md) ·
[what Remote ID can broadcast](__TREE__/docs/remote-id.md)

---

## Wersja polska

Testowe nadajniki Remote ID. **To nie są certyfikowane moduły Remote ID**:
najpierw przeczytaj [uwagi prawne](__TREE__/docs/remote-id.md#uwagi-prawne-polska-i-ue).

| Plik | Płytka | Jak wgrać |
|---|---|---|
| `rid-beacon-nrf52840-promicro-__VERSION__.uf2` | Pro Micro nRF52840 / nice!nano + GPS ATGM336H (TX→P0.17, RX←P0.20, PPS→P0.22) | dwa razy szybko RST, skopiuj plik na dysk USB |
| `rid-beacon-nrf52840-promicro-sim-__VERSION__.uf2` | ta sama płytka **bez GPS** | jak wyżej. **Fałszywy dron, tylko na biurko**: okrąg wokół punktu ustawionego przez USB komendą `rid pos` |
| `rid-beacon-esp32s3-__VERSION__.bin`, `-esp32c3-`, `-esp32c6-` | ESP32-S3 / C3 / C6 | [esptool-js](https://espressif.github.io/esptool-js/), offset `0x0`. **Fałszywy dron, tylko na biurko**, wszystkie cztery transporty |
| `rid-beacon-esp32-__VERSION__.bin` | klasyczne ESP32 | jak wyżej, bez BLE Long Range |
| `manifest.json`, `SHA256SUMS.txt` | – | wersja, rozmiar, SHA-256 |

Dokumentacja: [nRF52840 + GPS](__TREE__/docs/nrf52840-gps.md#wersja-polska) ·
[beacon testowy ESP32](__TREE__/docs/esp32.md#wersja-polska) ·
[co można nadawać w Remote ID](__TREE__/docs/remote-id.md#wersja-polska)

### Changes / Zmiany
