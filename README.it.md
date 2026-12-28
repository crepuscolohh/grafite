# Grafite

[English](README.md) | **Italiano** | [Español](README.es.md) | [Français](README.fr.md) | [Deutsch](README.de.md) | [Português (Brasil)](README.pt-BR.md)

Tutti i tuoi giochi in un posto solo: quelli di Steam, quelli che possiedi su Epic Games, GOG e Amazon Games,
quelli del menu delle applicazioni e quelli scaricati altrove. È scritto in C++ con Qt 6, per le distribuzioni basate su Debian.

[![Grafite in uso: la libreria, «Cosa gioco?» e i temi](docs/video/grafite-it.webp)](https://github.com/crepuscolohh/grafite/raw/main/docs/video/grafite-it.mp4)

**[Scarica il video intero](https://github.com/crepuscolohh/grafite/raw/main/docs/video/grafite-it.mp4)** (77 secondi, con l'audio, 10 MB). I giochi che si vedono sono inventati. Le
scene con l'etichetta «Grafite Pro» mostrano funzioni che stanno [solo nel pacchetto già pronto](#grafite-pro).

## Installare

Il modo più rapido è il [pacchetto già pronto](https://github.com/crepuscolohh/grafite/releases/latest), per PC a 64 bit
(amd64). È stato creato su una distribuzione basata su Ubuntu 24.04 e contiene anche Grafite Pro, che resta spento
finché non inserisci una chiave. Scarica `grafite_0.5.0_amd64.deb`, poi, dalla cartella in cui l'hai salvato:

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

Puoi anche crearlo da te. Questo repository contiene la parte gratuita di Grafite. Crea il suo pacchetto con
`packaging/build-deb.sh`, dopo aver installato ciò che è elencato in [Compilare](#compilare): lo trovi nella cartella
`dist`. Poi:

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

Serve almeno Qt 6.4, quindi Ubuntu 24.04, Debian 12 o una distribuzione derivata da queste. Un pacchetto va bene per la
distribuzione su cui è stato creato: se `apt` lo rifiuta su un'altra, ricrealo lì.

Per toglierlo: `sudo apt remove grafite`. La libreria resta in `~/.local/share/grafite`, insieme agli accessi ai negozi:
per toglierli usa prima «Esci» nelle impostazioni.

## Usare

- **Aggiungere un gioco:** trascina nella finestra un file o una cartella, oppure premi «Aggiungi un gioco».
  Vanno bene programmi Linux, AppImage, `.exe`, installer Windows, ROM e cartelle intere.
- **Collegare un negozio:** premi «Collega un negozio» nella barra laterale e segui i tre passi. Accedi sulla pagina
  del negozio, nel tuo browser; poi copi l'indirizzo o il testo finale e Grafite lo riconosce.
- **Installare e aggiornare:** apri un gioco del negozio e premi «Installa». La pagina «Download» (`Ctrl+J`) mostra
  la coda e gli aggiornamenti; un download in pausa, o interrotto chiudendo Grafite, riprende da dov'era.
- **Disinstallare:** dal menu del gioco. Prima di cancellare, Grafite mostra la cartella che verrà eliminata.
- **Impostazioni di un gioco:** apri la sua pagina, scheda «Avvio». Lì scegli Proton o Wine, il prefix, le variabili e
  le opzioni, con la stessa sintassi di Steam (`VARIABILE=1 programma %command% -argomento`).
- **Temi:** Impostazioni, scheda dell'aspetto. Ogni tema si può copiare, modificare, esportare e importare.
- **Cosa gioco?:** dici quanto tempo hai e Grafite propone un gioco già pronto, spiegando perché.
- **Venire da un altro launcher:** «Aggiungi un gioco», «Da un altro launcher…» trova i giochi di Lutris, Heroic e Bottles e quelli
  aggiunti a mano a Steam. Conservano prefix, argomenti e ore; l'altro launcher continua a funzionare come prima.
- **Trovare un gioco:** il pulsante dei filtri unisce stato, voto, genere, negozio e altro. Con `Ctrl` e clic ne scegli
  più di uno, da cambiare insieme. Un gioco che hai in più negozi si può mostrare una volta sola.
- **La pagina di un gioco:** segna a che punto sei e quanto ti piace. Se lo chiedi, Grafite cerca descrizione, notizie e il giudizio
  di ProtonDB su come funziona su Linux. Per i giochi di Steam mostra gli obiettivi.
- **Giochi gratis:** quelli che Epic regala in questi giorni e quelli in arrivo. Se vuoi, ti avvisa quando cambiano.
- **Giochi per Windows:** «Versioni di Proton…» nelle impostazioni scarica GE-Proton. Nella scheda «Avvio» di un gioco aggiungi con un
  clic i componenti che gli mancano (serve winetricks), un limite di fotogrammi, la scheda grafica, comandi prima e dopo.
- **Spazio su disco:** i giochi più grandi e i file di Windows rimasti da giochi che non hai più.
- **Sempre a portata:** nelle impostazioni puoi tenere Grafite nella barra di sistema, scegliere un tema per la notte e farti dire
  quando esce una versione nuova.
- **Un gioco non parte?** Nella sua pagina, «Perché non parte?» controlla il gioco e legge gli errori dell'ultimo avvio. Quando può,
  propone la correzione e la applica con un clic.
- **Giochi appena scaricati:** quando nella cartella Scaricati arriva qualcosa che sembra un gioco, Grafite propone di aggiungerlo.
  Si spegne nelle impostazioni, dove trovi anche il promemoria per le pause.
- **Tastiera:** `Ctrl+K` apre i comandi rapidi (giochi, pagine, impostazioni), `Ctrl+F` cerca, frecce e `Invio` aprono un gioco, `Esc` torna indietro.
- **Da terminale:** `grafite run <id>` avvia un gioco della libreria.

## Grafite Pro

Quattordici funzioni in più, che si attivano con una chiave. Tutto il resto è gratuito e lo resta.

Il codice di Pro non è pubblicato qui: sta solo nel [pacchetto già
pronto](https://github.com/crepuscolohh/grafite/releases/latest). Una copia compilata da questo repository ha tutto il
resto e usa la stessa libreria: passando dall'una all'altra non si perde niente.

- **Copie dei salvataggi:** quando smetti di giocare, Grafite copia i salvataggi se sono cambiati. Nella scheda «Salvataggi»
  del gioco scegli a quale copia tornare; prima di farlo copia quelli attuali. Restano le ultime 20 copie automatiche, più
  quelle che segni. Ogni copia è una normale cartella di file, leggibile anche senza Grafite.
- **Modalità controller** (`F11`): i giochi a schermo intero, da scegliere con il controller o con la tastiera.
- **Telecomando dal telefono:** inquadri un QR e dal telefono avvii e fermi i giochi, senza installare niente.
- **Statistiche e il tuo anno:** quando giochi, quanto e a cosa, con un'immagine riassuntiva da salvare.
- **Obiettivi personali:** per esempio finire dodici giochi quest'anno, o non giocare più di dieci ore a settimana.
- **Lista dei desideri:** i giochi che vorresti, con il prezzo su Steam e il più basso visto finora; se vuoi, un avviso quando calano.
- **Album:** le schermate scattate giocando, divise per gioco. Le originali restano dove sono.
- **Diario:** quando smetti, due parole sul punto in cui sei; la volta dopo Grafite te le ricorda.
- **Profili di avvio:** lo stesso gioco con argomenti e opzioni diverse, da scegliere accanto a «Gioca».
- **Collezioni intelligenti:** si riempiono da sole secondo le regole che scegli.
- **Concentrazione:** mentre giochi ferma le notifiche e tiene acceso lo schermo; poi rimette tutto com'era.
- **Download all'ora giusta:** solo in una fascia oraria, con sospensione o spegnimento alla fine se lo vuoi.
- **Trasloco:** la libreria in un solo file, da aprire su un altro computer. Aprirlo non richiede Pro.
- **Colori presi dal gioco:** un accenno della tinta della copertina mentre sei nella sua pagina.

Per attivarlo: Impostazioni, «Scopri Grafite Pro», incolla la chiave. Serve la rete solo in quel momento, poi funziona anche
senza. Se cambi computer usa «Scollega questo computer», così il posto si libera. Se la chiave scade, ciò che hai creato
resta tuo: le copie si possono ripristinare, il diario si legge, le collezioni restano.

Grafite trova i salvataggi dal nome del gioco e dai file che cambiano mentre giochi. Per gli emulatori, e per i giochi che
salvano in posti insoliti, aggiungi la cartella a mano nella stessa scheda.

## Lingue

Grafite parte in inglese. La lingua si sceglie nella prima schermata e si cambia quando vuoi nelle impostazioni: inglese,
italiano, spagnolo, francese, tedesco e portoghese (Brasile). Le traduzioni diverse da inglese e italiano non sono ancora state
rilette da chi parla quelle lingue: le correzioni sono benvenute.

Per aggiungerne una copia `i18n/it.json`, chiama il file con il codice della lingua e traduci i valori.
`tools/check_translations.py` dice che cosa manca. Per provarla senza ricompilare, metti il file in
`~/.local/share/grafite/i18n/` e riapri Grafite.

## Cosa serve per giocare

| Giochi | Serve |
|---|---|
| Steam | Steam installato: Grafite lo avvia nascosto, solo quando occorre |
| Windows | Proton (anche quello di Steam) oppure Wine |
| Epic Games e GOG | Python 3.10 o successivo, più Proton o Wine per i giochi Windows |
| Amazon Games | Proton o Wine |
| ROM | L'emulatore della console |
| Opzionali | GameMode, MangoHud, Gamescope, winetricks |

## Cosa non fa

- Non sostituisce il programma di Steam: i suoi giochi ne hanno bisogno per partire. Acquisti, amici e Workshop restano lì.
- Non compra giochi e non mostra le vetrine di Epic, GOG e Amazon: per quello c'è il loro sito.
- Non installa di sua iniziativa i componenti extra di Windows (per esempio Visual C++) che alcuni giochi di Epic e GOG
  chiedono: se un gioco non parte per questo, li aggiungi tu dalla sua scheda «Avvio».
- Non installa i giochi che Epic affida a un altro programma, come l'app di EA o Ubisoft Connect: lo dice prima.
- Non sincronizza i salvataggi con il cloud dei negozi. Con Pro puoi mettere le copie in una cartella che si sincronizza da sola.

## Dati e rete

Tutto sta in `~/.local/share/grafite`; i giochi dei negozi vanno nella cartella che scegli tu. I file di Steam e degli altri
launcher vengono solo letti. Grafite usa la rete soltanto in questi casi:

- **Copertine:** le cerca nel catalogo pubblico di Steam, se lo chiedi o se attivi l'opzione. Invia i titoli dei giochi.
- **Negozi:** solo quelli che colleghi. All'avvio, e quando lo chiedi, legge l'elenco dei giochi e le versioni.
- **Programmi dei negozi:** [legendary](https://github.com/legendary-gl/legendary) per Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) per GOG e
  [nile](https://github.com/imLinguin/nile) per Amazon. Sono liberi, non ufficiali, e si scaricano da GitHub solo
  dopo il tuo sì; Grafite controlla che ogni file sia esattamente quello previsto.
- **Informazioni sui giochi:** se le chiedi, o se attivi l'opzione. Il nome del gioco va al catalogo pubblico di Steam, il suo numero di
  Steam a ProtonDB.
- **Giochi gratis:** quando apri la pagina, o qualche volta al giorno se attivi l'avviso, chiede l'elenco a Epic. Invia solo il tuo Paese.
- **Versioni di Proton e di Grafite:** le chiede a GitHub quando premi il pulsante; quelle di Grafite anche una volta al giorno, se attivi
  l'avviso. GE-Proton si scarica solo se lo scegli, e Grafite controlla che il file sia quello pubblicato.
- **Componenti di Windows:** li scarica winetricks da chi li produce, solo quando ne aggiungi uno.
- **Lista dei desideri (Pro):** le parole che cerchi e i numeri dei giochi in lista vanno al catalogo di Steam, con il tuo Paese.
- **Grafite Pro:** solo se lo attivi. Al server delle licenze arrivano la chiave e un codice anonimo di questo computer, mai i
  giochi. All'avvio, non più di una volta ogni due settimane, chiede se la licenza vale ancora.
- **Telecomando:** spento finché non lo accendi. Risponde solo ai telefoni che abbini, nella rete di casa, sulla porta 47815. Se usi un
  firewall devi aprirla: Grafite ti mostra il comando. Il collegamento non è cifrato, quindi non usarlo su reti Wi-Fi pubbliche.

Le password non passano mai da Grafite. Gli accessi restano in `stores/`, leggibile solo dal tuo utente: chi copia
quella cartella può usare i tuoi account, quindi non condividerla.

## Com'è fatto

| Cartella | Contiene |
|---|---|
| `src/core` | Libreria, avvio dei giochi, negozi: tutto ciò che non ha bisogno di una finestra |
| `src/ui` | Il collegamento fra il programma e l'interfaccia |
| `qml` | L'interfaccia |
| `themes`, `i18n` | Temi e lingue, in JSON |
| `tests` | Le prove, comprese quelle che aprono l'interfaccia vera in ogni lingua |
| `packaging` | Il pacchetto `.deb` |

Grafite Pro e il suo server delle licenze stanno altrove. Qui non ci sono chiavi private né password: non aggiungerne.
I commenti nel codice sono in italiano.

## Compilare

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

Su Debian 12 `qt6-svg-dev` si chiama `libqt6svg6-dev`.

Le scelte di progetto sono in [docs/design.it.md](docs/design.it.md).

## Licenza

Grafite è gratuito da usare, ma non è software libero: puoi leggere il codice e compilarlo per te, non ridistribuirlo senza
permesso. I dettagli sono in [LICENSE](LICENSE).
