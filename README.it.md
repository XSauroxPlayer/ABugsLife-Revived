# A Bug's Life Revived

*[Read in English](README.md)*

[![Support me on Ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/xsauroxplayer)

![Il livello di addestramento a 1920x1440](docs/screenshot.png)

**A Bug's Life - Megaminimondo** di Disney/Pixar (Traveller's Tales, 1998), in inglese o in italiano, su Windows 10
e 11. Il gioco era fatto per DirectDraw e Direct3D 5 su Windows 95/98. Questo progetto gli dà un nuovo `ddraw.dll`:
DirectDraw e Direct3D 5 riscritti da zero, che disegnano il 3D del gioco con Direct3D 11 alla risoluzione del
monitor.

Gli eseguibili originali non vengono modificati. La correzione è una DLL accanto a loro, un piccolo launcher e un
file di impostazioni.

## Giocare

1. Scarica `ABugsLife-Revived.zip` dalla pagina [Releases](../../releases) ed estrailo.
2. Avvia `A Bug's Life\BugsLife.exe` e scegli inglese o italiano.

Non serve installare niente, montare immagini o avere il CD. Il gioco va a schermo intero in una finestra senza
bordi, scalato al monitor con le proporzioni 4:3 originali. I comandi da tastiera e gamepad si impostano nel menu
opzioni del gioco. I salvataggi vanno in `save\en\` e `save\it\` dentro la cartella del gioco.

## Cosa corregge

- **Grafica.** Il nuovo `ddraw.dll` implementa tutto ciò che il gioco usa di DirectDraw e Direct3D 5. Il 3D viene
  disegnato dalla scheda video alla grandezza che ha sullo schermo; resta un renderer software di riserva.
- **Difetti ad alta risoluzione.** I poligoni del gioco combaciano solo sui centri dei pixel a 640x480: le sottili
  fessure che lasciano ad alta risoluzione vengono riempite, e i bordi delle texture non sbordano più nell'immagine
  accanto.
- **Distanza di visuale.** Il paesaggio viene disegnato fino a 2,25 volte più lontano dell'originale, con molti meno
  oggetti che compaiono all'improvviso.
- **Il CD.** Il gioco legge i dati dalla sua cartella; le due lingue condividono i file che hanno in comune.
- **Chiusura.** Il processo del gioco restava attivo dopo la chiusura della finestra.

## Impostazioni

`bugslife.ini`, accanto al gioco:

| Sezione | Chiave | Valori (predefinito per primo) | Effetto |
| --- | --- | --- | --- |
| `[game]` | `draw_distance` | `225`, `100`, `125`, `200` | distanza di visuale 3D in percentuale dell'originale (gli altri valori arrotondano per difetto; 100 se la chiave manca) |
| `[game]` | `driver` | `hardware`, `ask` | `hardware` salta la schermata "software / hardware" del gioco |
| `[display]` | `mode` | `fullscreen`, `window` | schermo intero (finestra senza bordi scalata al monitor) o finestra |
| `[display]` | `topmost` | `1`, `0` | tiene la finestra del gioco sopra le altre |
| `[display]` | `filter` | `sharp`, `smooth` | ridimensionamento dell'immagine 2D |
| `[display]` | `integer_scale` | `1`, `0` | ingrandisce l'immagine 2D solo per numeri interi |
| `[display]` | `render_scale` | `0`, `1`..`4` | risoluzione 3D: 0 = la più alta che lo schermo consente, 1 = 640x480, n = n volte |
| `[display]` | `renderer` | `gpu`, `cpu` | Direct3D 11, o il renderer software se la scheda video dà problemi |
| `[display]` | `fill_cracks` | `1`, `0` | chiude le sottili fessure tra i poligoni |
| `[mouse]` | `capture` | `auto`, `on`, `off` | tiene il cursore nel gioco (auto = solo a schermo intero) |
| `[debug]` | `log` | `1`, `0`, `2` | `ddraw_log.txt`: 0 niente, 1 problemi, 2 tutto |
| `[launcher]` | `language` | `ask`, `en`, `it` | avvia sempre quella lingua (la casella "ricorda" del launcher la imposta) |
| `[keys]` | *TastoGioco* | *TuoTasto*`, `*TuoTasto*... | rimappa i tasti, es. `Space = LCtrl, Enter`; nomi come in `wrapper\src\input.c` |

`BugsLife.exe [--lang en|it] [--ask] [argomenti del gioco...]`: `--lang` avvia una lingua senza la finestra di
scelta, `--ask` la mostra anche se una lingua è memorizzata. Gli altri argomenti vanno al gioco: `-log` scrive
`bugs.log`, `-mpeg` salta i filmati.

## Compilare

Servono Python 3, 7-Zip e Visual Studio 2022 con C++. Le immagini dei dischi non sono in questo repository:
l'inglese `A_Bugs_Life.iso` e l'italiana `BUGS_PC.iso` vanno in `abugslife\` (oppure passa i loro percorsi).

```
powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1 [-EnIso A_Bugs_Life.iso] [-ItIso BUGS_PC.iso]
```

Esegue `build.bat` (la DLL e il launcher) e `tools\build.py` (la cartella del gioco, letta direttamente dalle ISO:
gli eseguibili originali, `data\common` per i file uguali sui due dischi, `data\en` e `data\it` per il resto), poi
scrive `dist\A Bug's Life\` e `dist\ABugsLife-Revived.zip`.

Struttura, strumenti di test e variabili d'ambiente sono descritti nel [README inglese](README.md#building);
il funzionamento del gioco e del port in `NOTES.md`.

## Licenza

Il codice di questo repository è sotto [licenza MIT](LICENSE). A Bug's Life e i suoi dati appartengono ai rispettivi
titolari dei diritti.

## Supporto

Questo progetto è gratuito. Se ti è utile, puoi [offrirmi un caffè su Ko-fi](https://ko-fi.com/xsauroxplayer).
