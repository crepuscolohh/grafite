# Grafite

[English](README.md) | [Italiano](README.it.md) | **Español** | [Français](README.fr.md) | [Deutsch](README.de.md) | [Português (Brasil)](README.pt-BR.md)

Todos tus juegos en un solo lugar: los de Steam, los que tienes en Epic Games, GOG y Amazon Games, los del menú de
aplicaciones y los descargados en otros sitios. Está escrito en C++ con Qt 6, para distribuciones basadas en Debian.

## Instalar

Lo más rápido es el [paquete ya preparado](https://github.com/crepuscolohh/grafite/releases/latest), para PC de 64 bits
(amd64). Se creó en una distribución basada en Ubuntu 24.04 y contiene también Grafite Pro, que permanece desactivado
hasta que introduces una clave. Descarga `grafite_0.5.0_amd64.deb` y luego, desde la carpeta donde lo has guardado:

```bash
sudo apt install ./grafite_0.5.0_amd64.deb
```

También puedes crearlo tú. Este repositorio contiene la parte gratuita de Grafite. Crea su paquete con
`packaging/build-deb.sh`, después de instalar lo que se indica en [Compilar](#compilar): lo encontrarás en la carpeta
`dist`. Luego:

```bash
sudo apt install ./dist/grafite_0.5.0_amd64.deb
```

Hace falta Qt 6.4 o posterior, es decir, Ubuntu 24.04, Debian 12 o una distribución derivada de ellas. Un paquete sirve para
la distribución en la que se creó: si `apt` lo rechaza en otra, vuelve a crearlo allí.

Para quitarlo: `sudo apt remove grafite`. La biblioteca se queda en `~/.local/share/grafite`, junto con los accesos a las
tiendas: para quitarlos usa antes «Cerrar sesión» en los ajustes.

## Usar

- **Añadir un juego:** arrastra a la ventana un archivo o una carpeta, o pulsa «Añadir un juego». Sirven programas de Linux,
  AppImage, `.exe`, instaladores de Windows, ROM y carpetas enteras.
- **Conectar una tienda:** pulsa «Conectar una tienda» en la barra lateral y sigue los tres pasos. Inicias sesión en la página
  de la tienda, en tu navegador; luego copias la dirección o el texto final y Grafite lo reconoce.
- **Instalar y actualizar:** abre un juego de la tienda y pulsa «Instalar». La página «Descargas» (`Ctrl+J`) muestra la cola y
  las actualizaciones; una descarga en pausa, o interrumpida al cerrar Grafite, sigue desde donde estaba.
- **Desinstalar:** desde el menú del juego. Antes de borrar nada, Grafite muestra la carpeta que se va a eliminar.
- **Ajustes de un juego:** abre su página, pestaña «Inicio». Allí eliges Proton o Wine, el prefix, las variables y las
  opciones, con la misma sintaxis que Steam (`VARIABLE=1 programa %command% -argumento`).
- **Temas:** en los ajustes. Cada tema se puede copiar, editar, exportar e importar.
- **¿A qué juego?:** dices cuánto tiempo tienes y Grafite propone un juego ya listo, y explica por qué.
- **Venir de otro launcher:** «Añadir un juego», «De otro launcher…» encuentra los juegos de Lutris, Heroic y Bottles y los que
  añadiste a mano a Steam. Conservan su prefix, sus argumentos y sus horas; el otro launcher sigue funcionando como antes.
- **Encontrar un juego:** el botón de los filtros combina estado, nota, género, tienda y más. Con `Ctrl` y clic eliges varios,
  para cambiarlos a la vez. Un juego que tienes en varias tiendas se puede mostrar una sola vez.
- **La página de un juego:** marca por dónde vas y cuánto te gusta. Si lo pides, Grafite busca la descripción, las noticias y lo que dice
  ProtonDB sobre cómo funciona en Linux. En los juegos de Steam muestra los logros.
- **Juegos gratis:** los que Epic regala estos días y los próximos. Si quieres, te avisa cuando cambian.
- **Juegos de Windows:** «Versiones de Proton…» en los ajustes descarga GE-Proton. En la pestaña «Inicio» de un juego añades con un
  clic los componentes que le faltan (hace falta winetricks), un límite de fotogramas, la tarjeta gráfica y órdenes para antes y después.
- **Espacio en disco:** los juegos más grandes y los archivos de Windows que dejaron juegos que ya no tienes.
- **Siempre a mano:** en los ajustes puedes dejar Grafite en la bandeja del sistema, elegir un tema para la noche y pedir que te avise
  cuando salga una versión nueva.
- **¿Un juego no se inicia?** En su página, «¿Por qué no se inicia?» revisa el juego y lee los errores del último inicio.
  Cuando puede, propone la solución y la aplica con un clic.
- **Juegos recién descargados:** cuando llega a la carpeta de descargas algo que parece un juego, Grafite propone añadirlo. Se
  desactiva en los ajustes, donde también está el recordatorio de las pausas.
- **Teclado:** `Ctrl+K` abre los comandos rápidos (juegos, páginas, ajustes), `Ctrl+F` busca, las flechas e `Intro` abren un
  juego, `Esc` vuelve atrás.
- **Desde la terminal:** `grafite run <id>` inicia un juego de la biblioteca.

## Grafite Pro

Catorce funciones más, que se activan con una clave. Todo lo demás es gratis y lo seguirá siendo.

El código de Pro no se publica aquí: solo está en el [paquete ya
preparado](https://github.com/crepuscolohh/grafite/releases/latest). Una copia compilada desde este repositorio tiene
todo lo demás y usa la misma biblioteca: al pasar de una a otra no se pierde nada.

- **Copias de las partidas:** cuando dejas de jugar, Grafite copia las partidas guardadas si han cambiado. En la pestaña
  «Partidas» del juego eliges a qué copia volver; antes se copian las actuales. Se conservan las últimas 20 copias automáticas,
  más las que marques. Cada copia es una carpeta normal de archivos, que se puede leer también sin Grafite.
- **Modo mando** (`F11`): tus juegos a pantalla completa, para elegir con el mando o con el teclado.
- **Control desde el teléfono:** escaneas un código QR e inicias y detienes juegos desde el teléfono, sin instalar nada.
- **Estadísticas y tu año:** cuándo juegas, cuánto y a qué, con una imagen de resumen para guardar.
- **Metas:** por ejemplo, terminar doce juegos este año, o no jugar más de diez horas a la semana.
- **Lista de deseos:** los juegos que te gustaría tener, con su precio en Steam y el más bajo visto; si quieres, un aviso cuando baja.
- **Álbum:** las capturas que haces mientras juegas, ordenadas por juego. Las originales se quedan donde están.
- **Diario:** cuando paras, dos palabras sobre dónde lo dejaste; la próxima vez Grafite te lo recuerda.
- **Perfiles de inicio:** el mismo juego con argumentos y opciones distintos, para elegir junto a «Jugar».
- **Colecciones inteligentes:** se llenan solas según las reglas que elijas.
- **Concentración:** mientras juegas detiene las notificaciones y mantiene la pantalla encendida; luego lo deja todo como estaba.
- **Descargas a la hora adecuada:** solo en ciertas horas, con suspensión o apagado al final si quieres.
- **Mudanza:** la biblioteca en un solo archivo, para abrirla en otro ordenador. Abrirlo no requiere Pro.
- **Colores del juego:** un toque del color de la portada mientras estás en su página.

Para activarlo: Ajustes, «Ver Grafite Pro», pega la clave. La red solo hace falta en ese momento, después funciona también sin
ella. Si cambias de ordenador usa «Desconectar este ordenador», así su lugar queda libre. Si la clave caduca, lo que has creado
sigue siendo tuyo: las copias se pueden restaurar, el diario se puede leer y las colecciones se quedan.

Grafite encuentra las partidas guardadas por el nombre del juego y por los archivos que cambian mientras juegas. Para los
emuladores, y para los juegos que guardan en sitios poco comunes, añade la carpeta a mano en la misma pestaña.

## Idiomas

Grafite empieza en inglés. El idioma se elige en la primera pantalla y se cambia cuando quieras en los ajustes: inglés,
italiano, español, francés, alemán y portugués (Brasil). Las traducciones que no son inglés ni italiano aún no las ha revisado
nadie que hable esos idiomas: las correcciones son bienvenidas.

Para añadir uno, copia `i18n/it.json`, llama al archivo con el código del idioma y traduce los valores.
`tools/check_translations.py` dice qué falta. Para probarlo sin compilar, pon el archivo en `~/.local/share/grafite/i18n/` y
vuelve a abrir Grafite.

## Qué hace falta para jugar

| Juegos | Hace falta |
|---|---|
| Steam | Steam instalado: Grafite lo inicia oculto, solo cuando hace falta |
| Windows | Proton (también el de Steam) o Wine |
| Epic Games y GOG | Python 3.10 o posterior, más Proton o Wine para los juegos de Windows |
| Amazon Games | Proton o Wine |
| ROM | El emulador de esa consola |
| Opcionales | GameMode, MangoHud, Gamescope, winetricks |

## Qué no hace

- No sustituye al programa de Steam: sus juegos lo necesitan para iniciarse. Compras, amigos y Workshop se quedan allí.
- No compra juegos ni muestra los escaparates de Epic, GOG y Amazon: para eso están sus sitios.
- No instala por su cuenta los componentes adicionales de Windows (por ejemplo, Visual C++) que piden algunos juegos de Epic y
  GOG: si un juego no se inicia por eso, los añades tú desde su pestaña «Inicio».
- No instala los juegos que Epic confía a otro programa, como la aplicación de EA o Ubisoft Connect: lo avisa antes.
- No sincroniza las partidas con la nube de las tiendas. Con Pro puedes poner las copias en una carpeta que se sincronice sola.

## Datos y red

Todo está en `~/.local/share/grafite`; los juegos de las tiendas van a la carpeta que elijas. Los archivos de Steam y de los
otros launchers solo se leen. Grafite usa la red únicamente en estos casos:

- **Portadas:** las busca en el catálogo público de Steam, si lo pides o si activas la opción. Envía los títulos de los juegos.
- **Tiendas:** solo las que conectes. Al abrirse, y cuando lo pides, lee la lista de juegos y sus versiones.
- **Programas de las tiendas:** [legendary](https://github.com/legendary-gl/legendary) para Epic,
  [gogdl](https://github.com/Heroic-Games-Launcher/heroic-gogdl) para GOG y
  [nile](https://github.com/imLinguin/nile) para Amazon. Son libres, no oficiales, y se descargan de GitHub solo después de
  que aceptes; Grafite comprueba que cada archivo sea exactamente el previsto.
- **Información de los juegos:** si la pides o si activas la opción. El nombre del juego va al catálogo público de Steam, y su número de
  Steam a ProtonDB.
- **Juegos gratis:** al abrir la página, o unas veces al día si activas el aviso, pide la lista a Epic. Solo envía tu país.
- **Versiones de Proton y de Grafite:** las pregunta a GitHub cuando pulsas el botón; las de Grafite también una vez al día, si activas el
  aviso. GE-Proton solo se descarga si lo eliges, y Grafite comprueba que el archivo es el publicado.
- **Componentes de Windows:** winetricks los descarga de sus fabricantes, solo cuando añades uno.
- **Lista de deseos (Pro):** las palabras que buscas y los números de los juegos de la lista van al catálogo de Steam, con tu país.
- **Grafite Pro:** solo si lo activas. Al servidor de licencias llegan la clave y un código anónimo de este ordenador, nunca
  los juegos. Al abrirse, como mucho una vez cada dos semanas, pregunta si la licencia sigue siendo válida.
- **Control desde el teléfono:** apagado hasta que lo actives. Solo responde a los teléfonos que vincules, en tu red de casa,
  por el puerto 47815. Si usas un cortafuegos tienes que abrirlo: Grafite te muestra la orden. La conexión no está cifrada, así
  que no lo uses en redes Wi-Fi públicas.

Las contraseñas nunca pasan por Grafite. Los accesos se quedan en `stores/`, que solo puede leer tu usuario: quien copie esa
carpeta puede usar tus cuentas, así que no la compartas.

## Cómo está hecho

| Carpeta | Contiene |
|---|---|
| `src/core` | Biblioteca, inicio de los juegos, tiendas: todo lo que no necesita una ventana |
| `src/ui` | La conexión entre el programa y la interfaz |
| `qml` | La interfaz |
| `themes`, `i18n` | Temas e idiomas, en JSON |
| `tests` | Las pruebas, incluidas las que abren la interfaz real en cada idioma |
| `packaging` | El paquete `.deb` |

Grafite Pro y su servidor de licencias están en otro sitio. Aquí no hay claves privadas ni contraseñas: no las añadas.
Los comentarios del código están en italiano.

## Compilar

```bash
sudo apt install build-essential cmake ninja-build dpkg-dev qt6-base-dev qt6-declarative-dev qt6-svg-dev liblzma-dev libqt6sql6-sqlite qml6-module-qtquick qml6-module-qtquick-controls qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript
cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j8
packaging/build-deb.sh
```

En Debian 12 `qt6-svg-dev` se llama `libqt6svg6-dev`.

Las decisiones de diseño están en [docs/design.md](docs/design.md), en inglés.

## Licencia

Grafite es gratis, pero no es software libre: puedes leer el código y compilarlo para ti, no redistribuirlo sin permiso. Los
detalles están en [LICENSE](LICENSE), en inglés e italiano.
