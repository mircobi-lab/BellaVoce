# MBStudio91 BellaVoce

Effetto per la voce in stile MBStudio91, per Mac, Windows e Linux (VST3, AU su Mac, app autonoma).

BellaVoce cambia il carattere di una voce solista in sei blocchi, ognuno con un interruttore, uno stile e una quantità. L'idea dei sei blocchi viene dai processori di modellazione vocale degli anni 2000. Il motore, gli stili, i preset e il pannello sono scritti da zero e non usano codice, suoni o grafica di altri.

## Scaricare

Le versioni compilate le prepara GitHub a ogni aggiornamento, nella pagina [Releases](../../releases/latest).

| File | Cosa contiene |
|---|---|
| BellaVoce-VST3-mac.zip | plugin VST3 per Mac (Apple Silicon e Intel) |
| BellaVoce-AU-mac.zip | plugin Audio Unit per Mac |
| BellaVoce-App-mac.zip | versione autonoma per Mac |
| BellaVoce-VST3-win.zip | plugin VST3 per Windows 64 bit |
| BellaVoce-App-win.zip | versione autonoma per Windows |
| BellaVoce-VST3-linux.zip / BellaVoce-App-linux.zip | Linux 64 bit |

Su Mac il plugin non è firmato da Apple. Dopo averlo copiato, nel Terminale:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/BellaVoce.vst3 ~/Library/Audio/Plug-Ins/Components/BellaVoce.component /Applications/BellaVoce.app
```

## I sei blocchi

| Blocco | Stili | Cosa fa |
|---|---|---|
| RISONANZA | PETTO, TESTA, GOLA, GIGANTE, BAMBINO, PIU' MASCHILE, PIU' FEMMINILE | sposta le formanti senza cambiare la nota |
| SPETTRO | CALDO, PRESENZA, ARIA, NASALE, RADIO, SCURO, VICINO, SQUILLO | curve di equalizzazione pensate per la voce |
| RESPIRO | SUSSURRO, SOFFIO, ROCO, RASPA | aggiunge fiato con lo stesso colore della voce |
| GROWL | GRANA, RUGGITO, GHIAIA, FRY | ruvidità, sottoarmonica, vocal fry; segue il volume del canto |
| INFLESSIONE | SCOOP, SCOOP PROFONDO, CADUTA, PORTAMENTO, UMANO, OTTAVA GIU', OTTAVA SU | attacchi da sotto, cadute a fine nota, glissati tra le note, piccole oscillazioni umane |
| VIBRATO | CLASSICO, LIRICO, POP, JAZZ, LENTO, TREMOLO | vibrato che parte dopo l'attacco e si allarga quando si canta più forte |

RISONANZA e SPETTRO si possono muovere con la MODULAZIONE (seno, triangolo o valori casuali, libera o a tempo col brano).

Rispetto ai processori di una volta ci sono in più:

- INTONAZIONE: sposta la voce di ±12 semitoni tenendo ferme le formanti, utile insieme a RISONANZA per cambiare il genere della voce;
- MIX tra voce asciutta ed elaborata (con OTTAVA GIU' al 50% diventa un raddoppio all'ottava);
- vibrato agganciabile al tempo della DAW;
- confronto A/B e preset salvabili come file `.bvoce` in Documenti/MBStudio91/BellaVoce;
- nell'app autonoma un lettore: si apre (o si trascina sulla finestra) un file MP3, WAV, FLAC, AIFF o OGG, che entra nell'effetto al posto del microfono, con PLAY, STOP, LOOP e la forma d'onda per spostarsi; ESPORTA WAV salva il file elaborato a 24 bit, già allineato senza latenza;
- misuratori a LED di ingresso e uscita con le zone verde, ambra da -6 dB e rossa da 0 dB, e loudness in LUFS (momentanea, a breve termine e integrata, con RESET) secondo la norma ITU-R BS.1770;
- le forme d'onda di ingresso e uscita che scorrono, con gli stessi colori dei picchi;
- monitor con la nota cantata, i centesimi, le formanti e l'attività di ogni blocco.

## Come funziona

Un rilevatore d'intonazione (YIN) segue la voce. Intonazione e formanti si spostano con un PSOLA: il segnale viene tagliato in grani lunghi due periodi, centrati sui picchi glottali. Cambiare la distanza tra i grani cambia la nota, stringere o allargare ogni grano sposta le formanti. Il respiro è rumore filtrato con l'inviluppo LPC della voce, ricalcolato ogni 5 ms.

La latenza è di circa 61 ms a 48 kHz e la DAW la compensa da sola. Per cantare dal vivo dentro il plugin conviene ascoltarsi asciutti.

BellaVoce lavora su una voce sola: con cori o strumenti polifonici l'intonazione non viene riconosciuta e i blocchi che ne hanno bisogno (inflessione, vibrato, ruggito) restano fermi.

## Fonti

Dati controllati l'1 dicembre 2026:

- manuale ufficiale di TC Electronic VoiceModeler, la versione software della scheda VoiceCraft: elenco dei sei blocchi e delle loro funzioni ([PDF](https://service-tcgroup.tcelectronic.com/media/VoiceModelerE.pdf)).

TC Electronic, VoiceCraft e VoiceModeler sono marchi dei rispettivi proprietari. BellaVoce non è collegato a loro.

## Compilare in locale

Serve CMake 3.22 o successivo; JUCE 9.0.5 viene scaricato da solo.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target BellaVoce_VST3 BellaVoce_Standalone
```

`bellavoce_render` prova il motore senza JUCE: crea una voce cantata sintetica, la passa in ogni stile e scrive i WAV.

L'icona delle app la genera `Assets/brand/make_icon.py` (Python con Pillow).

## Licenza

GPL v3. Font del kit MBStudioUI con le rispettive licenze libere nella cartella `MBStudioUI`.
