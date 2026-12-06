🇵🇱 [Wersja polska](#wersja-polska)

# ESP32 bench beacon (fake drone)

[`esp32/`](../esp32) transmits a **fake** drone over all four Direct Remote ID
transports. It is meant for testing receivers on the desk, for example the
[esphome-rid](https://github.com/RadzuPL/esphome-rid) sniffer.

> **Keep it on the desk.** The beacon transmits at 2 dBm by default, uses the
> obviously fake ID `TEST-RID-BEACON-01` and broadcasts a made-up position.
> Do not raise the power, do not take it outdoors and switch it off after the
> test: fake Remote ID broadcasts can confuse other receivers, including those
> of the authorities. See [remote-id.md](remote-id.md#legal-notes-poland--eu).

## Boards

| Board | Image | Transports |
|---|---|---|
| ESP32-S3, ESP32-C3, ESP32-C6 | `rid-beacon-esp32s3/esp32c3/esp32c6-v<version>.bin` | Wi-Fi beacon, Wi-Fi NAN, BLE 4 legacy, BLE 5 Long Range |
| classic ESP32 | `rid-beacon-esp32-v<version>.bin` | the same without BLE Long Range (no BLE 5) |

## Flashing in the browser

Chrome or Edge, <https://espressif.github.io/esptool-js/>:

1. Baud rate 921600 (115200 if flashing fails), **Connect**, pick the port.
2. **Erase Flash** on a board that ran other firmware.
3. *Flash Address* `0x0`, choose the `.bin`, **Program**.
4. Press **RST**.

If the flasher cannot connect, hold **BOOT**, press and release **RST**, release
**BOOT**, and try again.

## Moving the circle near you

The release images fly around 0/0 (Gulf of Guinea). To fly near you without
putting your coordinates in any file or image, send one line over the board's
USB port, for example from the [Web Serial terminal](https://googlechromelabs.github.io/serial-terminal/)
at 115200 baud:

```
pos 52.2297 21.0122
```

The beacon moves that point 500 m in a **random direction**, stores only the
result in NVS and keeps it across restarts. The point you typed is not stored.
`pos <lat> <lon> <distance_m>` (0–5000 m) sets another distance, `pos clear`
returns to 0/0, and sending `pos` again picks a new direction. Flashing a
release image at 0x0 erases the stored center.

## What it transmits

| Transport | Content | Rate |
|---|---|---|
| Wi-Fi beacon | message pack (Basic ID, Location, Self-ID, System, Operator ID), channel 6 | every 500 ms |
| Wi-Fi NAN | the same pack as a NAN action frame | every 500 ms |
| BLE 4 legacy | one message per advertisement, rotating | every 250 ms |
| BLE 5 Long Range | the message pack on Coded PHY | about once a second (S3/C3/C6) |

The drone flies a 50 m circle at 30 m height, one lap per minute, operator
`TEST-OPERATOR` at the center.

## Checking it with a phone

Open OpenDroneID OSM or Drone Scanner next to the beacon. Within a few seconds
`TEST-RID-BEACON-01` should appear, moving in a circle. If the phone sees
nothing, check power, the board and the app's Bluetooth permission. iOS sees
only Bluetooth; Android sees NAN and Long Range only with a supporting chipset.

## Building and options

```sh
cd esp32
idf.py set-target esp32c3        # or esp32, esp32s3, esp32c6
idf.py menuconfig                # "rid-beacon": circle center, radius, channel, TX power
idf.py build flash monitor
```

To test one transport at a time, comment out `wifi_task` or `ble_task` in
`esp32/main/main.c` and rebuild.

---

## Wersja polska

[↑ English version](#esp32-bench-beacon-fake-drone)

# Beacon testowy ESP32 (fałszywy dron)

[`esp32/`](../esp32) nadaje **fałszywego** drona wszystkimi czterema
transportami Direct Remote ID. Służy do testowania odbiorników na biurku, np.
sniffera [esphome-rid](https://github.com/RadzuPL/esphome-rid).

> **Tylko na biurku.** Beacon domyślnie nadaje z mocą 2 dBm, używa jawnie
> fałszywego ID `TEST-RID-BEACON-01` i nadaje zmyśloną pozycję. Nie zwiększaj
> mocy, nie wynoś go na zewnątrz i wyłącz po teście: fałszywe rozgłoszenia
> Remote ID mogą mylić inne odbiorniki, także te należące do służb. Patrz
> [remote-id.md](remote-id.md#uwagi-prawne-polska-i-ue).

## Płytki

| Płytka | Obraz | Transporty |
|---|---|---|
| ESP32-S3, ESP32-C3, ESP32-C6 | `rid-beacon-esp32s3/esp32c3/esp32c6-v<wersja>.bin` | Wi-Fi beacon, Wi-Fi NAN, BLE 4 legacy, BLE 5 Long Range |
| klasyczne ESP32 | `rid-beacon-esp32-v<wersja>.bin` | to samo bez BLE Long Range (brak BLE 5) |

## Wgrywanie w przeglądarce

Chrome albo Edge, <https://espressif.github.io/esptool-js/>:

1. Baud rate 921600 (115200, jeśli wgrywanie się sypie), **Connect**, wybór portu.
2. **Erase Flash** na płytce, która miała inny firmware.
3. *Flash Address* `0x0`, wybór pliku `.bin`, **Program**.
4. **RST**.

Jeśli nie łączy, trzymaj **BOOT**, naciśnij i puść **RST**, puść **BOOT**
i spróbuj jeszcze raz.

## Przeniesienie okręgu w swoją okolicę

Obrazy z release'ów latają wokół 0/0 (Zatoka Gwinejska). Żeby latały w pobliżu
bez wpisywania współrzędnych do jakiegokolwiek pliku czy obrazu, wyślij jedną
linię przez port USB płytki, np. z [terminala Web Serial](https://googlechromelabs.github.io/serial-terminal/),
115200 bodów:

```
pos 52.2297 21.0122
```

Beacon przesuwa ten punkt o 500 m w **losowym kierunku**, zapisuje w NVS tylko
wynik i pamięta go po restarcie. Wpisany punkt nie jest nigdzie zapisywany.
`pos <lat> <lon> <odległość_m>` (0–5000 m) ustawia inną odległość, `pos clear`
wraca do 0/0, a ponowne `pos` losuje nowy kierunek. Wgranie obrazu z release'u
pod 0x0 kasuje zapisany środek.

## Co nadaje

| Transport | Zawartość | Częstotliwość |
|---|---|---|
| Wi-Fi beacon | paczka wiadomości (Basic ID, Location, Self-ID, System, Operator ID), kanał 6 | co 500 ms |
| Wi-Fi NAN | ta sama paczka jako ramka akcji NAN | co 500 ms |
| BLE 4 legacy | jedna wiadomość na rozgłoszenie, na zmianę | co 250 ms |
| BLE 5 Long Range | paczka wiadomości na Coded PHY | ok. raz na sekundę (S3/C3/C6) |

Dron lata po okręgu 50 m na wysokości 30 m, jedno okrążenie na minutę,
operator `TEST-OPERATOR` w środku.

## Sprawdzenie telefonem

Otwórz OpenDroneID OSM albo Drone Scanner obok beacona. W ciągu kilku sekund
powinien pojawić się `TEST-RID-BEACON-01` krążący po okręgu. Jeśli telefon nic
nie widzi, sprawdź zasilanie, płytkę i uprawnienia Bluetooth aplikacji. iOS
widzi tylko Bluetooth; Android widzi NAN i Long Range tylko z obsługującym je
chipsetem.

## Budowanie i opcje

```sh
cd esp32
idf.py set-target esp32c3        # albo esp32, esp32s3, esp32c6
idf.py menuconfig                # "rid-beacon": środek okręgu, promień, kanał, moc
idf.py build flash monitor
```

Żeby testować jeden transport naraz, zakomentuj `wifi_task` albo `ble_task`
w `esp32/main/main.c` i przebuduj.
