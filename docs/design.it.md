# Grafite: scelte di progetto

[English](design.md) | **Italiano**

**Perché.** Un solo posto per tutti i giochi, invece di passare da un launcher all'altro. È pensato per
chiunque usi una distro basata su Debian, non per un PC specifico.

## Obiettivi (tappa 1)
- Libreria unica: griglia ed elenco, copertine, ricerca, filtri, ordinamento, preferiti, collezioni, giochi nascosti, ore giocate.
- Rileva Steam (pacchetto Debian, `~/.local/share/Steam`, Flatpak, Snap) su tutti i dischi, più i giochi già nel menu.
- Aggiunge qualunque altro gioco: Linux, AppImage, `.exe`, installer Windows, ROM. Anche trascinando i file o scansionando una cartella.
- Per ogni gioco: Proton/Wine, prefix, variabili, argomenti, opzioni in stile Steam (`VAR=1 wrapper %command% -arg`), GameMode, MangoHud, Gamescope.
- Temi pronti, editor dei temi, importazione ed esportazione.
- Configurazione guidata al primo avvio. Una lingua nuova è un file JSON.
- Pacchetto `.deb`.

## Obiettivi (tappa 2)
- Epic Games, GOG e Amazon Games: accesso, elenco dei giochi, installazione, aggiornamento, controllo dei file, disinstallazione, avvio.
- Una coda di download con pausa, ripresa e annullamento, che sopravvive alla chiusura di Grafite.

## Obiettivi (0.4.0)
- «Perché non parte?», «Cosa gioco?», comandi rapidi, giochi appena scaricati, promemoria per le pause.

## Obiettivi (0.4.1)
- Sei lingue: inglese (predefinito), italiano, spagnolo, francese, tedesco, portoghese brasiliano.

## Obiettivi (0.5.0)
- Arrivare da un altro launcher: Lutris, Heroic, Bottles, scorciatoie aggiunte a mano a Steam.
- Giochi per Windows senza terminale: versioni di Proton, componenti con un clic, giudizio di ProtonDB.
- Sapere di più: descrizione, notizie, obiettivi di Steam, giochi gratis della settimana, spazio su disco.
- Tenere in ordine: stato, voto, filtri combinati, selezione multipla, lo stesso gioco in più negozi mostrato una volta.

## Grafite Pro
Le funzioni a pagamento sono un progetto a sé, che non è pubblicato qui. Ciò che era gratuito resta gratuito.
- `src/core/pro.h` è tutto ciò che Grafite ne sa. Senza Pro, al suo posto c'è `src/nopro.cpp`.
- Nell'interfaccia, `qml/ProPart.qml` mostra una parte di Pro dove c'è, altrimenti niente.
- I dati creati con Pro (diario, profili di avvio, regole delle collezioni) li conserva anche una copia senza Pro.

## Fuori da queste tappe
Discord, mod, pagamenti automatici, spostare un gioco su un altro disco.
Amici, chat, Workshop e acquisti Steam restano in Steam.

## Da evitare
- Percorsi, nomi o hardware del PC di chi sviluppa dentro il codice.
- Modificare i file di Steam o degli altri launcher: si leggono soltanto.
- Perdere dati: un disco scollegato o una nuova scansione non cancellano ore, preferiti o modifiche.
- Traffico di rete nascosto: copertine, informazioni, giochi gratis e versioni nuove si cercano solo su richiesta, aprendo la loro pagina o se l'utente attiva l'opzione.
- Accettare licenze, scaricare programmi o cancellare cartelle senza un sì esplicito.
- Mostrare come installato un gioco che non lo è: un download conta solo quando il suo esito è verificato.

## Vincoli
C++20, Qt >= 6.4 (Debian 12, Ubuntu 24.04 e derivate), CMake >= 3.22. Nessuna dipendenza obbligatoria da Steam, Wine o NVIDIA.

## Approcci valutati
| Approccio | Pro | Contro |
|---|---|---|
| **Qt 6 + QML (scelto)** | Temi modificabili dal vivo, animazioni, pronto per la modalità controller, presente in tutte le distro | Circa 50 MB di librerie condivise |
| GTK 4 / gtkmm | Integrato in GNOME | Temi liberi difficili, estraneo su KDE |
| Dear ImGui | Un solo eseguibile | Testo, accessibilità e input meno curati |

Per i negozi:

| Approccio | Pro | Contro |
|---|---|---|
| **Comandare legendary, gogdl e nile (scelto)** | Protocolli già provati da anni in Heroic; i pezzi fragili li mantiene chi li conosce | Tre programmi da scaricare, due chiedono Python |
| Riscrivere i protocolli in C++ | Nessun programma esterno | Mesi di lavoro su interfacce non documentate che cambiano |
| Eseguire i launcher ufficiali con Wine | Tutte le funzioni originali | Pesante, e resta un launcher per negozio |

## Decisioni
- **Steam si avvia nascosto** (`-silent`) e solo quando serve a un suo gioco.
- **Le ore dei giochi Steam sono quelle di Steam**; per gli altri le conta Grafite. Così non si contano due volte.
- **Il gioco sopravvive a Grafite.** Ogni avvio ha un marcatore nell'ambiente (`GRAFITE_SESSION`); alla riapertura Grafite ritrova la partita in corso.
- **Tre stati**: installato, non disponibile (disco scollegato), non installato.
- **Dati** in SQLite sotto `~/.local/share/grafite`; temi e lingue sono JSON.
- **I programmi dei negozi hanno versione e impronta SHA-256 fisse** in `src/core/stores.cpp`. Una versione nuova arriva con Grafite, dopo essere stata provata.
- **L'accesso avviene nel browser**, mai in una finestra di Grafite: così la password e la verifica in due passaggi restano fuori.
- **Gli esiti non si fidano del codice di uscita**, che legendary e nile sbagliano: si leggono il messaggio finale e i file sul disco.
- **Un download alla volta.** Un gioco aperto non si aggiorna finché non viene chiuso.
- **Uscire da un negozio** toglie i giochi mai toccati; restano quelli installati, giocati, preferiti o in una collezione.
- **Aprire la libreria di un altro computer aggiunge e non sostituisce.** Gli accessi ai negozi non viaggiano mai con lei.
- **La diagnosi propone e l'utente decide**: nessuna correzione parte da sola.
- **Un gioco si riconosce nel catalogo solo se il nome è identico.** Meglio nessuna informazione che quelle di un altro gioco.
- **GE-Proton non ha un'impronta fissa**, perché esce spesso: si usa quella pubblicata accanto al file, e senza impronta non si scarica.
- **Le cartelle di Windows rimaste vanno nel cestino**, mai cancellate, e subito prima si ricontrolla che nessun gioco le usi.
- **Aprire un indirizzo arrivato dalla rete** è permesso solo se è una pagina web, mai un file o un programma.
- **Grafite dice che c'è una versione nuova, ma non si aggiorna da solo.**
- **Grafite parte in inglese** e la lingua si sceglie nella prima schermata. Chi lo usava già prima della 0.4.1 senza averne scelta una tiene quella del sistema.
- **I testi sorgente sono in inglese** e fanno da chiave: se manca una traduzione si legge l'inglese, mai un codice.
- **Una prova per lingua apre tutta l'interfaccia** a 900 e 1280 punti di larghezza e fallisce se un testo è tagliato, sovrapposto o fuori dalla finestra.

## Casi da non rompere
Ognuno ha una prova.
1. Disco esterno scollegato: i giochi restano, segnati «non disponibile».
2. Nuova scansione: titolo, copertina, preferiti e note modificati a mano non cambiano; un gioco rimosso non ricompare.
3. Percorsi con spazi, virgolette, `&` e accenti.
4. File VDF troncati o corrotti: nessun crash, si salta il file.
5. Grafite chiuso durante una partita: le ore vengono recuperate.
6. Risposte della rete incomplete o diverse dal previsto: nessun crash, si dice che non è riuscito.
7. Un download diverso da quello pubblicato: viene buttato, e non resta niente a metà.

## Aggiornare un programma dei negozi
Cambia versione, indirizzo, dimensione e impronta in `storeTool()`, poi confronta le sue risposte con `tests/fake_store.py`, che le imita nelle prove.
