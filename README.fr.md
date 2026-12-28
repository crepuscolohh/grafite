# Grafite

[English](README.md) | [Italiano](README.it.md) | [Español](README.es.md) | **Français** | [Deutsch](README.de.md) | [Português (Brasil)](README.pt-BR.md)

Tous vos jeux au même endroit : ceux de Steam, ceux que vous possédez sur Epic Games, GOG et Amazon Games, ceux du menu des
applications et ceux téléchargés ailleurs. Il est écrit en C++ avec Qt 6, pour les distributions basées sur Debian.

## Installer

Le plus rapide est le [paquet déjà prêt](https://github.com/crepuscolohh/grafite/releases/latest), pour les PC 64 bits
(amd64). Il a été créé sur une distribution basée sur Ubuntu 24.04 et contient aussi Grafite Pro, qui reste désactivé
tant que vous n'entrez pas de clé. Téléchargez `grafite_0.5.0_amd64.deb`, puis, depuis le dossier où vous l'avez
enregistré :

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

Vous pouvez aussi le créer vous-même. Ce dépôt contient la partie gratuite de Grafite. Créez son paquet avec
`packaging/build-deb.sh`, après avoir installé ce qui est indiqué dans [Compiler](#compiler) : il se trouve ensuite dans
le dossier `dist`. Puis :

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

Il faut au moins Qt 6.4, donc Ubuntu 24.04, Debian 12 ou une distribution qui en dérive. Un paquet convient à la distribution
sur laquelle il a été créé : si `apt` le refuse sur une autre, recréez-le là-bas.

Pour le retirer : `sudo apt remove grafite`. La bibliothèque reste dans `~/.local/share/grafite`, avec les connexions aux
boutiques : pour les retirer, utilisez d'abord « Se déconnecter » dans les réglages.

## Utiliser

- **Ajouter un jeu :** faites glisser un fichier ou un dossier dans la fenêtre, ou appuyez sur « Ajouter un jeu ». Les
  programmes Linux, AppImage, `.exe`, installateurs Windows, ROM et dossiers entiers conviennent.
- **Connecter une boutique :** appuyez sur « Connecter une boutique » dans la barre latérale et suivez les trois étapes. Vous
  vous connectez sur la page de la boutique, dans votre navigateur ; puis vous copiez l'adresse ou le texte final et Grafite
  le reconnaît.
- **Installer et mettre à jour :** ouvrez un jeu de la boutique et appuyez sur « Installer ». La page « Téléchargements »
  (`Ctrl+J`) montre la file et les mises à jour ; un téléchargement en pause, ou interrompu en fermant Grafite, reprend où il
  en était.
- **Désinstaller :** depuis le menu du jeu. Avant de supprimer quoi que ce soit, Grafite montre le dossier concerné.
- **Réglages d'un jeu :** ouvrez sa page, onglet « Lancement ». Vous y choisissez Proton ou Wine, le prefix, les variables et
  les options, avec la même syntaxe que Steam (`VARIABLE=1 programme %command% -argument`).
- **Thèmes :** dans les réglages. Chaque thème peut être copié, modifié, exporté et importé.
- **À quoi jouer ? :** vous dites combien de temps vous avez et Grafite propose un jeu déjà prêt, en expliquant pourquoi.
- **Venir d'un autre lanceur :** « Ajouter un jeu », « Depuis un autre lanceur… » trouve les jeux de Lutris, Heroic et Bottles et ceux
  que vous avez ajoutés à Steam à la main. Ils gardent leur prefix, leurs arguments et leurs heures ; l'autre lanceur continue de
  marcher comme avant.
- **Trouver un jeu :** le bouton des filtres combine statut, note, genre, boutique et plus. Avec `Ctrl` et un clic, vous en
  sélectionnez plusieurs, à modifier ensemble. Un jeu que vous avez dans plusieurs boutiques peut n'être affiché qu'une fois.
- **La page d'un jeu :** notez où vous en êtes et à quel point il vous plaît. Si vous le demandez, Grafite cherche la description, les
  actualités et ce que dit ProtonDB de son fonctionnement sous Linux. Pour les jeux Steam, il montre les succès.
- **Jeux gratuits :** ceux qu'Epic offre ces jours-ci et les prochains. Si vous voulez, il vous prévient quand ils changent.
- **Jeux Windows :** « Versions de Proton… » dans les réglages télécharge GE-Proton. Dans l'onglet « Lancement » d'un jeu, vous ajoutez en
  un clic les composants qui lui manquent (il faut winetricks), une limite d'images par seconde, la carte graphique, des commandes
  avant et après.
- **Espace disque :** les plus gros jeux, et les fichiers Windows laissés par des jeux que vous n'avez plus.
- **Toujours à portée :** dans les réglages, vous pouvez garder Grafite dans la zone de notification, choisir un thème pour la nuit et
  être prévenu quand une nouvelle version sort.
- **Un jeu ne démarre pas ?** Sur sa page, « Pourquoi ne démarre-t-il pas ? » vérifie le jeu et lit les erreurs du dernier
  lancement. Quand c'est possible, Grafite propose la correction et l'applique en un clic.
- **Jeux tout juste téléchargés :** quand quelque chose qui ressemble à un jeu arrive dans le dossier Téléchargements, Grafite
  propose de l'ajouter. Cela se désactive dans les réglages, où se trouve aussi le rappel des pauses.
- **Clavier :** `Ctrl+K` ouvre les commandes rapides (jeux, pages, réglages), `Ctrl+F` cherche, les flèches et `Entrée` ouvrent
  un jeu, `Échap` revient en arrière.
- **Depuis un terminal :** `grafite run <id>` lance un jeu de la bibliothèque.

## Grafite Pro

Quatorze fonctions de plus, qui s'activent avec une clé. Tout le reste est gratuit et le restera.

Le code de Pro n'est pas publié ici : il se trouve seulement dans le [paquet déjà
prêt](https://github.com/crepuscolohh/grafite/releases/latest). Une copie compilée depuis ce dépôt a tout le reste et
utilise la même bibliothèque : passer de l'une à l'autre ne fait rien perdre.

- **Copies des sauvegardes :** quand vous arrêtez de jouer, Grafite copie les sauvegardes si elles ont changé. Dans l'onglet
  « Sauvegardes » du jeu, vous choisissez à quelle copie revenir ; les actuelles sont copiées avant. Les 20 dernières copies
  automatiques sont gardées, plus celles que vous marquez. Chaque copie est un simple dossier de fichiers, lisible aussi sans
  Grafite.
- **Mode manette** (`F11`) : vos jeux en plein écran, à choisir à la manette ou au clavier.
- **Télécommande sur téléphone :** scannez un code QR, puis lancez et arrêtez les jeux depuis le téléphone, sans rien installer.
- **Statistiques et votre année :** quand vous jouez, combien et à quoi, avec une image récapitulative à enregistrer.
- **Objectifs personnels :** par exemple finir douze jeux cette année, ou ne pas jouer plus de dix heures par semaine.
- **Liste de souhaits :** les jeux qui vous font envie, avec leur prix sur Steam et le plus bas constaté ; si vous voulez, un avis quand il baisse.
- **Album :** les captures faites en jouant, triées par jeu. Les originales restent où elles sont.
- **Journal :** quand vous arrêtez, deux mots sur l'endroit où vous en êtes ; la fois suivante, Grafite vous le rappelle.
- **Profils de lancement :** le même jeu avec d'autres arguments et options, à choisir à côté de « Jouer ».
- **Collections intelligentes :** elles se remplissent toutes seules selon les règles que vous choisissez.
- **Concentration :** pendant que vous jouez, elle retient les notifications et garde l'écran allumé ; puis elle remet tout en place.
- **Téléchargements au bon moment :** seulement à certaines heures, avec mise en veille ou extinction à la fin si vous voulez.
- **Déménagement :** la bibliothèque en un seul fichier, à ouvrir sur un autre ordinateur. L'ouvrir ne demande pas Pro.
- **Couleurs du jeu :** une touche de la couleur de la jaquette pendant que vous êtes sur sa page.

Pour l'activer : Réglages, « Découvrir Grafite Pro », collez la clé. Le réseau n'est nécessaire qu'à ce moment-là ; ensuite,
tout marche aussi hors ligne. Si vous changez d'ordinateur, utilisez « Déconnecter cet ordinateur » pour libérer sa place. Si
la clé expire, ce que vous avez créé reste à vous : les copies peuvent être restaurées, le journal se lit, les collections restent.

Grafite trouve les sauvegardes grâce au nom du jeu et aux fichiers qui changent pendant que vous jouez. Pour les émulateurs, et
pour les jeux qui enregistrent à des endroits inhabituels, ajoutez le dossier à la main dans le même onglet.

## Langues

Grafite démarre en anglais. La langue se choisit sur le premier écran et se change quand vous voulez dans les réglages :
anglais, italien, espagnol, français, allemand et portugais (Brésil). Les traductions autres que l'anglais et l'italien n'ont
pas encore été relues par des personnes qui parlent ces langues : les corrections sont les bienvenues.

Pour en ajouter une, copiez `i18n/it.json`, donnez au fichier le code de la langue et traduisez les valeurs.
`tools/check_translations.py` dit ce qui manque. Pour l'essayer sans compiler, mettez le fichier dans
`~/.local/share/grafite/i18n/` et rouvrez Grafite.

## Ce qu'il faut pour jouer

| Jeux | Il faut |
|---|---|
| Steam | Steam installé : Grafite le lance caché, seulement quand il le faut |
| Windows | Proton (celui de Steam convient aussi) ou Wine |
| Epic Games et GOG | Python 3.10 ou plus récent, plus Proton ou Wine pour les jeux Windows |
| Amazon Games | Proton ou Wine |
| ROM | L'émulateur de la console |
| Facultatifs | GameMode, MangoHud, Gamescope, winetricks |

## Ce qu'il ne fait pas

- Il ne remplace pas le programme de Steam : ses jeux en ont besoin pour démarrer. Achats, amis et Workshop restent là-bas.
- Il n'achète pas de jeux et ne montre pas les vitrines d'Epic, GOG et Amazon : leurs sites sont faits pour cela.
- Il n'installe pas de lui-même les composants Windows supplémentaires (Visual C++, par exemple) que demandent certains jeux d'Epic
  et GOG : si un jeu ne démarre pas à cause de cela, vous les ajoutez depuis son onglet « Lancement ».
- Il n'installe pas les jeux qu'Epic confie à un autre programme, comme l'application d'EA ou Ubisoft Connect : il prévient avant.
- Il ne synchronise pas les sauvegardes avec le cloud des boutiques. Avec Pro, vous pouvez mettre les copies dans un dossier qui
  se synchronise tout seul.

## Données et réseau

Tout est dans `~/.local/share/grafite` ; les jeux des boutiques vont dans le dossier que vous choisissez. Les fichiers de Steam
et des autres lanceurs sont seulement lus. Grafite n'utilise le réseau que dans ces cas :

- **Jaquettes :** il les cherche dans le catalogue public de Steam, si vous le demandez ou si vous activez l'option. Il envoie
  les titres des jeux.
- **Boutiques :** seulement celles que vous connectez. Au démarrage, et quand vous le demandez, il lit la liste des jeux et
  leurs versions.
- **Programmes des boutiques :** [legendary](https://github.com/legendary-gl/legendary) pour Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) pour GOG et
  [nile](https://github.com/imLinguin/nile) pour Amazon. Ils sont libres, non officiels, et téléchargés depuis GitHub seulement
  après votre accord ; Grafite vérifie que chaque fichier est exactement celui attendu.
- **Informations sur les jeux :** si vous le demandez ou si vous activez l'option. Le nom du jeu va au catalogue public de Steam, son
  numéro Steam à ProtonDB.
- **Jeux gratuits :** quand vous ouvrez la page, ou quelques fois par jour si vous activez l'avis, il demande la liste à Epic. Il n'envoie
  que votre pays.
- **Versions de Proton et de Grafite :** il les demande à GitHub quand vous appuyez sur le bouton ; celles de Grafite aussi une fois par
  jour, si vous activez l'avis. GE-Proton n'est téléchargé que si vous le choisissez, et Grafite vérifie que le fichier est bien celui qui a
  été publié.
- **Composants Windows :** winetricks les télécharge chez leurs éditeurs, seulement quand vous en ajoutez un.
- **Liste de souhaits (Pro) :** les mots que vous cherchez et les numéros des jeux de la liste vont au catalogue de Steam, avec votre pays.
- **Grafite Pro :** seulement si vous l'activez. Le serveur de licences reçoit la clé et un code anonyme de cet ordinateur,
  jamais vos jeux. Au démarrage, au plus une fois toutes les deux semaines, il demande si la licence est toujours valable.
- **Télécommande sur téléphone :** éteinte tant que vous ne l'activez pas. Elle ne répond qu'aux téléphones que vous associez,
  sur votre réseau domestique, sur le port 47815. Si vous utilisez un pare-feu, il faut l'ouvrir : Grafite montre la commande.
  La liaison n'est pas chiffrée : ne l'utilisez pas sur un Wi-Fi public.

Les mots de passe ne passent jamais par Grafite. Les connexions restent dans `stores/`, lisible seulement par votre
utilisateur : qui copie ce dossier peut utiliser vos comptes, donc ne le partagez pas.

## Comment c'est fait

| Dossier | Contient |
|---|---|
| `src/core` | Bibliothèque, lancement des jeux, boutiques : tout ce qui n'a pas besoin d'une fenêtre |
| `src/ui` | Le lien entre le programme et l'interface |
| `qml` | L'interface |
| `themes`, `i18n` | Thèmes et langues, en JSON |
| `tests` | Les tests, y compris ceux qui ouvrent la vraie interface dans chaque langue |
| `packaging` | Le paquet `.deb` |

Grafite Pro et son serveur de licences se trouvent ailleurs. Il n'y a ici ni clés privées ni mots de passe : n'en ajoutez pas.
Les commentaires du code sont en italien.

## Compiler

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

Sous Debian 12, `qt6-svg-dev` s'appelle `libqt6svg6-dev`.

Les choix de conception sont dans [docs/design.md](docs/design.md), en anglais.

## Licence

Grafite est gratuit, mais ce n'est pas un logiciel libre : vous pouvez lire le code et le compiler pour vous, pas le
redistribuer sans autorisation. Les détails sont dans [LICENSE](LICENSE), en anglais et en italien.
