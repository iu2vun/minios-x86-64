# MiniOS x86-64 — avvio su Windows con QEMU

Questo pacchetto contiene un kernel minimale x86-64 Multiboot1.
Non è un programma Windows `.exe`: va **compilato** e poi avviato dentro QEMU.

## 1) Installa questi programmi Windows

Installa e aggiungi al `PATH`:

- LLVM: deve funzionare il comando `clang`
- NASM: deve funzionare il comando `nasm`
- QEMU: deve funzionare il comando `qemu-system-x86_64`

Per controllare, apri `cmd` e fai:

```bat
where clang
where ld.lld
where llvm-objcopy
where nasm
where qemu-system-x86_64
```

Se uno di questi dice "INFO: impossibile trovare...", quel programma non è nel PATH.

## 2) Compila e avvia

Estrai la cartella, apri `cmd` dentro la cartella dove c'è `build.bat`, poi:

```bat
build.bat run
```

Se vuoi solo compilare:

```bat
build.bat
```

Poi puoi avviare a mano con:

```bat
qemu-system-x86_64 -kernel build\kernel32 -serial stdio -m 256M
```

## 3) Cosa dovresti vedere

Nella finestra QEMU deve comparire una schermata testuale con:

```text
MiniOS x86-64
Long mode OK
VGA text console OK
Serial COM1 OK
Kernel fermo in halt loop.
```

Lo stesso log viene stampato anche sul terminale grazie a `-serial stdio`.

## Note importanti

- Non doppio-cliccare `build.bat`: meglio lanciarlo da `cmd`, così vedi gli errori.
- Questo non è un sistema operativo completo: è il primo kernel che boota.
- Il file finale che QEMU avvia è `build\kernel32`.

---

## Terminale real-time (novità)

All'avvio il kernel inizializza IDT, PIC (rimappato a 0x20-0x2F), timer PIT a
100 Hz e tastiera PS/2, poi abilita gli interrupt e avvia una shell interattiva.

- **Orologio live** in alto a destra (`up HH:MM:SS`), aggiornato dall'IRQ0 del
  timer in modo indipendente da ciò che stai scrivendo.
- **Input da tastiera** gestito via IRQ1 (niente polling): scancode set 1,
  ring buffer, gestione di Shift e Backspace.
- **Prompt** `MiniOS>` con echo dei caratteri e cursore hardware.

### Comandi

| Comando        | Descrizione                          |
|----------------|--------------------------------------|
| `help`         | elenco comandi                       |
| `clear`        | pulisce lo schermo                   |
| `echo <testo>` | stampa il testo                      |
| `uptime`       | tempo dall'avvio                     |
| `ticks`        | tick del timer (PIT)                 |
| `color <0-15>` | colore del testo                     |
| `about`        | informazioni                         |
| `reboot`       | riavvia (reset via controller 8042)  |

> Layout tastiera: la mappa è US (scancode set 1). Su QEMU i tasti seguono la
> posizione fisica US; per una mappa IT si rimappano i tasti dei simboli in
> `src/keyboard.c`.

### Moduli aggiunti

```
src/
├── idt.c/.h       IDT + dispatcher eccezioni/IRQ
├── isr.asm        48 stub (32 eccezioni + 16 IRQ) + salvataggio frame
├── pic.c/.h       8259 PIC: remap, EOI, mask
├── timer.c/.h     PIT @ 100 Hz + orologio live
├── keyboard.c/.h  PS/2 IRQ1, scancode->ASCII, ring buffer
├── kprintf.c/.h   printf freestanding (seriale + VGA)
└── shell.c/.h     terminale: line editor + comandi
```

Nota: `build.bat` ora assembla **tutti** i file `src/*.asm`, non solo `boot.asm`.

---

## Terminale seriale COM2 — configurazione firmware live (novità)

Dalla shell il comando **`term`** apre un terminale seriale a tutto schermo
sulla **COM2 (0x2F8, IRQ3)**, pensato per collegarsi a un dispositivo e
visualizzarne/configurarne il firmware in tempo reale. È la versione "dentro
l'OS" del Tornado Terminal, compatibile con lo stesso protocollo.

Layout: in alto la **console** (tutto il testo del dispositivo che non è dentro
un frame), in basso il pannello **LIVE CONFIG** generato dai frame del
dispositivo. Tasti: frecce su/giù per selezionare un parametro, INVIO per
modificarlo (digiti il valore, INVIO conferma → invia `SET <name> <value>\r`),
**F5** per richiedere lo schema (`GETCFG`), **ESC** per uscire. I caratteri
stampabili digitati fuori dalla modifica vanno grezzi al dispositivo.

### Protocollo (identico al Tornado Terminal)

```
Frame:  STX(0x02) TYPE json ETX(0x03)
  CFG -> schema completo + valori (ricostruisce il pannello)
  VAL -> aggiornamento di un singolo valore live
PC -> device:  SET <name> <value>\r     GETCFG\r
```

Esempio CFG:
```
\x02CFG{"params":[
 {"name":"freq","label":"Frequenza","type":"int","value":1420,"unit":"MHz"},
 {"name":"gain","type":"float","value":12.5,"unit":"dB"},
 {"name":"rssi","type":"float","value":-72.0,"readonly":true,"unit":"dBm"}
]}\x03
```
Tipi: `int float bool enum string readonly`. Tutto fuori dai frame passa alla
console (così la telemetria/ANSI del dispositivo resta visibile).

### Collegare il dispositivo

MiniOS usa la UART 16550 standard a **0x2F8 / IRQ3** (COM2). In QEMU la mappi
come **seconda** `-serial`:

```bat
:: device su una COM fisica del PC host (es. COM3 -> guest COM2)
qemu-system-x86_64 -kernel build\kernel32 -serial stdio -serial COM3 -m 256M

:: oppure un simulatore via TCP (QEMU fa da server sulla 5555)
qemu-system-x86_64 -kernel build\kernel32 -serial stdio ^
    -serial tcp:127.0.0.1:5555,server,nowait -m 256M
```

La prima `-serial` resta il log del kernel (COM1), la seconda è il canale
dispositivo (COM2). Per provare senza hardware c'è `tools/test_term.py`
(simulatore + harness QEMU usato per validare il terminale).

### Moduli aggiunti

```
src/serial2.c/.h     COM2 con RX a interrupt (IRQ3)
src/liveconfig.c/.h  deframer STX/ETX + parser JSON dei frame CFG/VAL + SET
src/term.c/.h        TUI: console + pannello LIVE CONFIG + editing
```
